#!/usr/bin/env python3
"""Run the World Engine detail shader on a real GPU stack and hold it to the reference.

Compiles core/shaders/DetailTileCheck.hlsl with glslang (HLSL -> SPIR-V), runs it through
wgpu (Vulkan; Mesa lavapipe on a machine with no GPU), and compares its heights with the
double-precision reference and the C++ float mirror in a planet-detail-fixture file.
Unreal compiles the same HLSL with DXC; this check catches porting mistakes and float
behaviour of a real shader compiler without needing the editor.

Checks (the planted tiles are level-20 tiles forced onto the direct, unrebased path):
  - every level: height error under max(5 cm, 1e-4 x vertex spacing), slope under a 1% grade;
  - planted defect: the unrebased level-20 path shows slope error over 5x the shipped one;
  - from the rebase level (16) down, the shader agrees with the C++ float mirror to 0.1 mm
    (bit-identical on lavapipe; a planted 1% slip in one warp factor shows as 0.8 mm). Above it the shader's own tan/rsqrt for the vertex
    direction differ from the CPU's by an ulp, so there only the reference limits apply.

Needs: glslangValidator, and Python packages numpy and wgpu.
Usage: check-detail-shader.py FIXTURE [--json OUT]
"""
import argparse
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import wgpu

ROOT = Path(__file__).resolve().parent.parent
SHADER = ROOT / "core" / "shaders" / "DetailTileCheck.hlsl"
GROUP = 8
REBASE_LEVEL = 16


def compile_spirv() -> bytes:
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "detail.spv"
        subprocess.run(["glslangValidator", "-D", "-V", "-S", "comp", "-e", "DetailTileCS", "--auto-map-bindings",
                        "-o", str(out), str(SHADER)], check=True, capture_output=True)
        return out.read_bytes()


def read_fixture(path: Path):
    data = path.read_bytes()
    if data[:8] != b"LDETFX01":
        sys.exit(f"{path}: not a planet-detail-fixture file")
    tiles, verts, frame_bytes = struct.unpack_from("<3I", data, 8)
    pos = 20
    frames, levels, planted, spacing = bytearray(), [], [], []
    for _ in range(tiles):
        frames += data[pos:pos + frame_bytes]
        level, plant, sp = struct.unpack_from("<IId", data, pos + frame_bytes)
        levels.append(level); planted.append(plant); spacing.append(sp)
        pos += frame_bytes + 16
    n = tiles * verts
    inputs = np.frombuffer(data, np.float32, n * 4, pos); pos += n * 16
    reference = np.frombuffer(data, np.float64, n, pos); pos += n * 8
    cpu = np.frombuffer(data, np.float32, n, pos)
    h_ref = np.frombuffer(bytes(frames), np.float32).reshape(tiles, frame_bytes // 4)[:, 50]  # FDetailTile.HRef
    return dict(tiles=tiles, verts=verts, frames=bytes(frames), levels=np.array(levels), planted=np.array(planted, bool),
                spacing=np.array(spacing), inputs=inputs, reference=reference.reshape(tiles, verts),
                cpu=cpu.reshape(tiles, verts), h_ref=h_ref.astype(np.float64))


def run_gpu(fx, spirv: bytes):
    adapter = wgpu.gpu.request_adapter_sync(power_preference="high-performance")
    device = adapter.request_device_sync(required_features=["spirv-shader-passthrough"]
                                         if "spirv-shader-passthrough" in adapter.features else [])
    module = device.create_shader_module(code=spirv)
    usage = wgpu.BufferUsage
    tiles_buf = device.create_buffer_with_data(data=fx["frames"], usage=usage.STORAGE)
    inputs_buf = device.create_buffer_with_data(data=fx["inputs"].tobytes(), usage=usage.STORAGE)
    out_bytes = fx["tiles"] * fx["verts"] * 4
    out_buf = device.create_buffer(size=out_bytes, usage=usage.STORAGE | usage.COPY_SRC)
    globals_buf = device.create_buffer_with_data(data=struct.pack("<4I", fx["tiles"], 0, 0, 0), usage=usage.UNIFORM)
    pipeline = device.create_compute_pipeline(layout="auto", compute={"module": module, "entry_point": "DetailTileCS"})
    group = device.create_bind_group(layout=pipeline.get_bind_group_layout(0), entries=[
        {"binding": 0, "resource": {"buffer": tiles_buf}},
        {"binding": 1, "resource": {"buffer": inputs_buf}},
        {"binding": 2, "resource": {"buffer": out_buf}},
        {"binding": 3, "resource": {"buffer": globals_buf}},
    ])
    side = int(round(fx["verts"] ** 0.5))
    encoder = device.create_command_encoder()
    compute = encoder.begin_compute_pass()
    compute.set_pipeline(pipeline)
    compute.set_bind_group(0, group)
    groups = (side + GROUP - 1) // GROUP
    compute.dispatch_workgroups(groups, groups, fx["tiles"])
    compute.end()
    device.queue.submit([encoder.finish()])
    out = np.frombuffer(device.queue.read_buffer(out_buf), np.float32).reshape(fx["tiles"], fx["verts"])
    return out, adapter.info


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("fixture", type=Path)
    ap.add_argument("--json", type=Path)
    args = ap.parse_args()
    fx = read_fixture(args.fixture)
    gpu, info = run_gpu(fx, compile_spirv())
    side = int(round(fx["verts"] ** 0.5))
    absolute = fx["h_ref"][:, None] + gpu.astype(np.float64)
    err = absolute - fx["reference"]
    height = np.abs(err).max(axis=1)
    e2 = err.reshape(-1, side, side)
    slope = np.abs(np.diff(e2, axis=2)).max(axis=(1, 2)) / fx["spacing"]
    mirror = np.abs(gpu - fx["cpu"]).max(axis=1)

    report = {"adapter": f"{info.get('device', '?')} ({info.get('backend_type', '?')})", "levels": {}}
    ok = True
    for level in sorted(set(fx["levels"][~fx["planted"]])):
        sel = (fx["levels"] == level) & ~fx["planted"]
        h, s, m = height[sel].max(), slope[sel].max(), mirror[sel].max()
        limit = max(0.05, 1e-4 * fx["spacing"][sel].max())
        report["levels"][int(level)] = {"height_m": float(h), "slope": float(s), "vs_cpu_float_m": float(m)}
        ok &= bool(h < limit and s < 0.01 and (level < REBASE_LEVEL or m < 1e-4))
    shipped20 = slope[(fx["levels"] == 20) & ~fx["planted"]].max()
    planted20 = slope[fx["planted"]].max()
    report["planted_level20_slope"] = float(planted20)
    caught = bool(planted20 > 5.0 * shipped20)
    report["ok"] = bool(ok and caught)

    print(f"detail shader on {report['adapter']}")
    for level, r in report["levels"].items():
        print(f"  level {level:2d}: height {r['height_m']:.2e} m, slope {r['slope']:.2e}, vs C++ float {r['vs_cpu_float_m']:.2e} m")
    print(f"  planted unrebased level 20: slope {planted20:.2e} ({'caught' if caught else 'NOT caught'})")
    print("  PASS" if report["ok"] else "  FAIL")
    if args.json:
        args.json.write_text(json.dumps(report, indent=2))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
