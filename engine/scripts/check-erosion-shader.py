#!/usr/bin/env python3
"""Run the erosion GPU kernels on a real shader stack and hold them to the CPU mirror.

Compiles core/shaders/ErosionKernels.hlsl with glslang (HLSL -> SPIR-V), runs it through wgpu
(Vulkan; Mesa lavapipe on a machine with no GPU) in float32, and compares each stage of one
erosion step with the double-precision stages planet-erode dumps (--dump-step S --dump-dir D).

Each stage is fed the CPU's own input for that stage, so an error points at one kernel:
  uplift, fill (warm start + Planchon-Darboux passes), receivers, lake/sediment, drainage area
  (pointer doubling, integer atomics), incision (affine pointer jumping), diffusion, slope limit.
Then one whole step runs on the GPU from the step's start, chained, and is compared as a whole.

Limits (float32 heights carry about 0.1 mm at 2 km):
  - uplift, lake/sediment, diffusion, slope limit, incision: within 5 mm of the mirror;
  - fill: within 5 mm; dispatch counts reported (tiled: 16 x 16 tiles relaxed in group
    memory, so a dispatch carries a change up to a tile across; --untiled for one-cell passes);
  - receivers: at least 99.5% identical (a near-tie in float can pick the other neighbour);
  - area: identical counts (integers);
  - chained step: median difference under 1 cm (where receivers agree the step matches;
    a flipped receiver moves water to a neighbour, which shows locally).
  - glacier (glacial-phase dumps): ice thickness within 2% of the thickest ice after the
    step's thousands of explicit iterations in float32; glacial erosion within 5 mm;
  - planted: the incision kernel run with erodibility 1% high must fail its 5 mm limit.

Needs: glslangValidator, spirv-dis, numpy, wgpu.
Usage: check-erosion-shader.py DUMP_DIR [--json OUT] [--bake STEPS [--batch 8]]
  --bake times STEPS whole steps from the dump's start (glacial if the dump is) (kernels only; flags read once
  per batch of passes), for sizing a bake on a real GPU.
"""
import argparse
import json
import math
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import wgpu

ROOT = Path(__file__).resolve().parent.parent
SHADER = ROOT / "core" / "shaders" / "ErosionKernels.hlsl"
GROUP = 64
TILE = 16
TILED = True  # Fill and slope limit by FillTileCS/LimitTileCS (False: one-cell passes).


def tile_groups(n):
    side = int(round(math.sqrt(n)))
    t = (side + TILE - 1) // TILE
    return (t, t, 1)


class Gpu:
    def __init__(self):
        self.adapter = wgpu.gpu.request_adapter_sync(power_preference="high-performance")
        self.device = self.adapter.request_device_sync()
        self.pipelines = {}
        self.buffers = {}

    def pipeline(self, entry):
        if entry not in self.pipelines:
            with tempfile.TemporaryDirectory() as tmp:
                out = Path(tmp) / "k.spv"
                subprocess.run(["glslangValidator", "-D", "-V", "-S", "comp", "-e", entry, "--auto-map-bindings",
                                "-o", str(out), str(SHADER)], check=True, capture_output=True)
                text = subprocess.run(["spirv-dis", str(out)], check=True, capture_output=True, text=True).stdout
                names = dict(re.findall(r'OpName (%\S+) "([^"]*)"', text))
                bindings = {names.get(v, ""): int(b) for v, b in re.findall(r"OpDecorate (%\S+) Binding (\d+)", text)}
                bindings["$Globals"] = bindings.pop("", None)
                module = self.device.create_shader_module(code=out.read_bytes())
            pipe = self.device.create_compute_pipeline(layout="auto", compute={"module": module, "entry_point": entry})
            self.pipelines[entry] = (pipe, {k: v for k, v in bindings.items() if v is not None})
        return self.pipelines[entry]

    def put(self, name, array):
        usage = wgpu.BufferUsage
        data = np.ascontiguousarray(array).tobytes()
        self.buffers[name] = self.device.create_buffer_with_data(
            data=data, usage=usage.STORAGE | usage.COPY_SRC | usage.COPY_DST)

    def get(self, name, dtype):
        return np.frombuffer(self.device.queue.read_buffer(self.buffers[name]), dtype).copy()

    def swap(self, a, b):
        self.buffers[a], self.buffers[b] = self.buffers[b], self.buffers[a]

    def _bind(self, entry, globals_buf):
        pipe, bindings = self.pipeline(entry)
        entries = []
        for name, binding in bindings.items():
            buf = globals_buf if name == "$Globals" else self.buffers[name]
            entries.append({"binding": binding, "resource": {"buffer": buf}})
        return pipe, self.device.create_bind_group(layout=pipe.get_bind_group_layout(0), entries=entries)

    def run(self, entry, cells, globals_bytes, swaps=(), repeat=1, groups=None):
        """Dispatch a kernel repeat times in one submission, swapping ping-pong pairs after each."""
        g = self.device.create_buffer_with_data(data=globals_bytes, usage=wgpu.BufferUsage.UNIFORM)
        enc = self.device.create_command_encoder()
        for _ in range(repeat):
            pipe, group = self._bind(entry, g)
            cp = enc.begin_compute_pass()
            cp.set_pipeline(pipe)
            cp.set_bind_group(0, group)
            cp.dispatch_workgroups(*(groups or ((cells + GROUP - 1) // GROUP, 1, 1)))
            cp.end()
            for a, b in swaps:
                self.swap(a, b)
        self.device.queue.submit([enc.finish()])

    def run_until_still(self, entry, cells, globals_bytes, swaps, limit=100000, batch=1, groups=None):
        """Repeat a pass until a batch of passes sets no Flag. Extra passes at the fixed point
        change nothing. Returns passes run."""
        passes = 0
        while passes < limit:
            self.device.queue.write_buffer(self.buffers["Flag"], 0, np.zeros(4, np.uint32).tobytes())
            self.run(entry, cells, globals_bytes, swaps, batch, groups)
            passes += batch
            if self.get("Flag", np.uint32)[0] == 0:
                return passes
        raise RuntimeError(f"{entry} did not settle in {limit} passes")


def load(dump):
    meta = json.loads((dump / "meta.json").read_text())
    f = {p.stem: np.fromfile(p, np.float64) for p in dump.glob("*.f64")}
    return meta, f


def globals_for(meta, kdt_scale=1.0):
    n, dx, dt = meta["size"], meta["spacing_m"], meta["dt_yr"]
    diff = meta["diffusivity"]
    sub = max(1, math.ceil(diff * dt * 4 / (dx * dx * 0.8))) if diff > 0 else 0
    diff_c = diff * dt / sub / (dx * dx) if sub else 0.0
    c = meta.get("ice_coarsen", 4)
    words = struct.pack("<4I8f2I2f", n, meta["step"], meta["seed"], 1 if meta["lakes"] else 0, dx, meta["fill_drop_m"], dt,
                        meta["erodibility"] * dt * kdt_scale, meta["area_exponent"],
                        math.tan(math.radians(meta["critical_slope_deg"])), diff_c, meta.get("trunk_ice_m", 0.0),
                        n // c, c, meta.get("ela_m", 2200.0), meta.get("glacial_erodibility", 1e-4) * dt)
    return words, sub


def setup(gpu, f, n):
    z32 = lambda: np.zeros(n, np.float32)
    zi = lambda: np.zeros(n, np.int32)
    zu = lambda: np.zeros(n, np.uint32)
    for name in ("H", "H2", "W", "W2", "RDist", "Al", "Be", "Al2", "Be2"):
        gpu.put(name, z32())
    for name in ("Anc", "Anc2", "Rcv"):
        gpu.put(name, zi())
    for name in ("Ok", "Ok2", "Lake", "Cnt", "Cnt2"):
        gpu.put(name, zu())
    gpu.put("Flag", np.zeros(4, np.uint32))
    nc = (int(round(math.sqrt(n))) // 4) ** 2
    for name in ("Bed", "Ice", "Ice2", "IceD", "IceU"):
        gpu.put(name, np.zeros(nc, np.float32))
    gpu.put("DMax", np.zeros(4, np.uint32))
    for name in ("Slide", "IceF"):
        gpu.put(name, z32())
    gpu.put("Uplift", f["uplift_rate"].astype(np.float32))
    gpu.put("Erod", f["erodibility"].astype(np.float32))
    gpu.put("Strength", f["strength"].astype(np.float32))
    gpu.put("Inflow", np.round(f["inflow"]).astype(np.uint32) if "inflow" in f else zu())


# Stage runners: each leaves its result in the named buffer and returns pass counts.
def do_fill(gpu, n, G, batch=1):
    gpu.run("FillInitCS", n, G)
    jumps = gpu.run_until_still("FillJumpCS", n, G, [("Anc", "Anc2"), ("Ok", "Ok2")], batch=min(batch, 4))
    gpu.run("FillSeedCS", n, G)
    if TILED:
        passes = gpu.run_until_still("FillTileCS", n, G, [], batch=max(1, batch // 8), groups=tile_groups(n))
    else:
        passes = gpu.run_until_still("FillPassCS", n, G, [("W", "W2")], batch=batch)
    return {"jump_rounds": jumps, "passes": passes}


def do_area(gpu, n, G):
    gpu.run("AreaInitCS", n, G)
    rounds = 0
    while True:
        gpu.run("AreaCopyCS", n, G)
        gpu.device.queue.write_buffer(gpu.buffers["Flag"], 0, np.zeros(4, np.uint32).tobytes())
        gpu.run("AreaJumpCS", n, G)
        rounds += 1
        gpu.swap("Cnt", "Cnt2")
        gpu.swap("Anc", "Anc2")
        if gpu.get("Flag", np.uint32)[0] == 0:
            # Last round's adds are in; no ancestor remains past it.
            break
    return {"rounds": rounds}


def do_incise(gpu, n, G, batch=1):
    gpu.run("IncisionInitCS", n, G)
    rounds = gpu.run_until_still("IncisionJumpCS", n, G, [("Anc", "Anc2"), ("Al", "Al2"), ("Be", "Be2")], batch=min(batch, 4))
    gpu.run("IncisionFinishCS", n, G)
    return {"rounds": rounds}


def do_diffuse(gpu, n, G, sub):
    if sub:
        gpu.run("DiffusionCS", n, G, [("H", "H2")], sub)


def do_limit(gpu, n, G, batch=1):
    if TILED:
        return {"passes": gpu.run_until_still("LimitTileCS", n, G, [], batch=max(1, batch // 8), groups=tile_groups(n))}
    return {"passes": gpu.run_until_still("LimitPassCS", n, G, [("H", "H2")], batch=batch)}


def bake(gpu, meta, f, steps, batch):
    """Time a bake: steps whole steps (river phase, or glacial with ice if the dump is glacial) from the dump's start, kernels only, flags
    read once per batch of passes. Returns seconds, per-step pass counts and final heights."""
    import time
    n = meta["size"] ** 2
    gpu.put("H", f["start"].astype(np.float32))
    gpu.get("H", np.float32)  # Upload finished before the clock starts.
    log = []
    t0 = time.perf_counter()
    glacial = meta["glacial"]
    if glacial:
        gpu.put("Ice", f["ice_start"].astype(np.float32))
    nc = (meta["size"] // meta.get("ice_coarsen", 4)) ** 2
    for k in range(steps):
        m = dict(meta, step=meta["step"] + k)
        G, sub = globals_for(m)
        gpu.run("UpliftCS", n, G)
        fc = do_fill(gpu, n, G, batch)
        gpu.run("ReceiverCS", n, G)
        gpu.run("LakeCS", n, G)
        ac = do_area(gpu, n, G)
        ic = do_incise(gpu, n, G, batch)
        if glacial:
            do_glacier(gpu, n, G, nc, meta["ice_iterations"] if k == 0 else 3000)
            gpu.run("GlacierErodeCS", n, G)
        do_diffuse(gpu, n, G, sub)
        lc = do_limit(gpu, n, G, batch)
        log.append({"fill": fc["passes"], "area": ac["rounds"], "incision": ic["rounds"], "limit": lc["passes"]})
    h = gpu.get("H", np.float32)
    return time.perf_counter() - t0, log, h


def do_glacier(gpu, n, G, nc, iterations, batch=64):
    gpu.run("GlacierBedCS", nc, G)
    done = 0
    g = gpu.device.create_buffer_with_data(data=G, usage=wgpu.BufferUsage.UNIFORM)
    while done < iterations:
        k = min(batch, iterations - done)
        enc = gpu.device.create_command_encoder()
        for _ in range(k):
            for entry, cells in (("GlacierResetCS", 1), ("GlacierDiffCS", nc), ("GlacierStepCS", nc)):
                pipe, group = gpu._bind(entry, g)
                cp = enc.begin_compute_pass()
                cp.set_pipeline(pipe)
                cp.set_bind_group(0, group)
                cp.dispatch_workgroups(cells if entry == "GlacierResetCS" else (cells + GROUP - 1) // GROUP, 1, 1)
                cp.end()
                if entry == "GlacierStepCS":
                    gpu.swap("Ice", "Ice2")
        gpu.device.queue.submit([enc.finish()])
        done += k
    gpu.run("GlacierUpsampleCS", n, G)


def maxdiff(a, b):
    return float(np.abs(a.astype(np.float64) - b).max())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dump", type=Path)
    ap.add_argument("--json", type=Path)
    ap.add_argument("--bake", type=int, default=0, help="also time this many whole river steps on the GPU")
    ap.add_argument("--batch", type=int, default=8, help="passes per flag read in the timed bake")
    ap.add_argument("--untiled", action="store_true", help="one-cell fill and limit passes instead of tiles")
    args = ap.parse_args()
    meta, f = load(args.dump)
    global TILED
    TILED = not args.untiled
    n = meta["size"] ** 2
    dx = meta["spacing_m"]
    G, sub = globals_for(meta)
    gpu = Gpu()
    setup(gpu, f, n)
    f32 = lambda name: f[name].astype(np.float32)
    rep, ok = {"device": gpu.adapter.info.get("device", "?"), "cells": n, "step": meta["step"]}, True
    tol = 5e-3

    gpu.put("H", f32("start")); gpu.run("UpliftCS", n, G)
    rep["uplift_m"] = maxdiff(gpu.get("H", np.float32), f["uplifted"])

    gpu.put("H", f32("uplifted"))
    rep["fill_counts"] = do_fill(gpu, n, G)
    rep["fill_m"] = maxdiff(gpu.get("W", np.float32), f["fill"])

    gpu.put("W", f32("fill")); gpu.run("ReceiverCS", n, G)
    rcv = gpu.get("Rcv", np.int32)
    rep["receivers_same"] = float((rcv == f["receiver"].astype(np.int32)).mean())

    gpu.put("H", f32("uplifted")); gpu.put("W", f32("fill")); gpu.run("LakeCS", n, G)
    rep["lake_same"] = bool((gpu.get("Lake", np.uint32) == f["lake"].astype(np.uint32)).all())
    rep["sediment_m"] = maxdiff(gpu.get("H", np.float32), f["filled"])

    gpu.put("Rcv", f["receiver"].astype(np.int32))
    rep["area_counts"] = do_area(gpu, n, G)
    cnt = gpu.get("Cnt", np.uint32)
    rep["area_identical"] = bool((cnt.astype(np.float64) * dx * dx == f["area"]).all())

    def incise(G_):
        gpu.put("H", f32("filled")); gpu.put("W", f32("fill")); gpu.put("Lake", f["lake"].astype(np.uint32))
        gpu.put("Rcv", f["receiver"].astype(np.int32)); gpu.put("RDist", f32("rdist"))
        gpu.put("Cnt", (f["area"] / (dx * dx)).round().astype(np.uint32))
        counts = do_incise(gpu, n, G_)
        return maxdiff(gpu.get("H", np.float32), f["incised"]), counts
    rep["incision_m"], rep["incision_counts"] = incise(G)
    planted, _ = incise(globals_for(meta, 1.01)[0])
    rep["planted_incision_m"] = planted

    if meta["glacial"]:
        nc = (meta["size"] // meta.get("ice_coarsen", 4)) ** 2
        gpu.put("H", f32("incised")); gpu.put("Ice", f32("ice_start"))
        do_glacier(gpu, n, G, nc, meta["ice_iterations"])
        ice_ref = f["ice"]
        rep["ice_m"] = maxdiff(gpu.get("IceF", np.float32), ice_ref)
        rep["ice_rel"] = rep["ice_m"] / max(1.0, float(ice_ref.max()))
        rep["slide_rel"] = maxdiff(gpu.get("Slide", np.float32), f["slide"]) / max(1.0, float(f["slide"].max()))
        # Erosion alone, from the CPU's own sliding speed.
        gpu.put("H", f32("incised")); gpu.put("W", f32("fill")); gpu.put("Slide", f32("slide"))
        gpu.run("GlacierErodeCS", n, G)
        rep["glacial_erosion_m"] = maxdiff(gpu.get("H", np.float32), f["glaciated"])
        ok &= rep["ice_rel"] < 0.02 and rep["glacial_erosion_m"] < tol
    if not meta["glacial"]:
        gpu.put("H", f32("incised")); do_diffuse(gpu, n, G, sub)
        rep["diffusion_m"] = maxdiff(gpu.get("H", np.float32), f["diffused"])
    gpu.put("H", f32("diffused"))
    rep["limit_counts"] = do_limit(gpu, n, G)
    rep["limit_m"] = maxdiff(gpu.get("H", np.float32), f["limited"])

    # Whole step, chained on the GPU (river phase).
    if not meta["glacial"]:
        gpu.put("H", f32("start"))
        gpu.run("UpliftCS", n, G)
        do_fill(gpu, n, G)
        gpu.run("ReceiverCS", n, G)
        chained_rcv = gpu.get("Rcv", np.int32)
        gpu.run("LakeCS", n, G)
        do_area(gpu, n, G)
        do_incise(gpu, n, G)
        do_diffuse(gpu, n, G, sub)
        do_limit(gpu, n, G)
        d = np.abs(gpu.get("H", np.float32).astype(np.float64) - f["limited"])
        rep["chained"] = {"median_m": float(np.median(d)), "p99_m": float(np.percentile(d, 99)), "max_m": float(d.max()),
                          "receivers_same": float((chained_rcv == f["receiver"].astype(np.int32)).mean())}
        ok &= rep["chained"]["median_m"] < 0.01

    ok &= rep["uplift_m"] < tol and rep["fill_m"] < tol and rep["receivers_same"] >= 0.995 and rep["lake_same"]
    ok &= rep["sediment_m"] < tol and rep["area_identical"] and rep["incision_m"] < tol and rep["limit_m"] < tol
    ok &= rep.get("diffusion_m", 0.0) < tol
    rep["planted_caught"] = rep["planted_incision_m"] > tol
    ok &= rep["planted_caught"]
    rep["ok"] = bool(ok)
    if args.bake:
        secs, log, h = bake(gpu, meta, f, args.bake, args.batch)
        tot = {k: sum(e[k] for e in log) for k in log[0]}
        rep["bake"] = {"steps": args.bake, "seconds": secs, "ms_per_step": 1000 * secs / args.bake,
                       "passes_per_step": {k: v / args.bake for k, v in tot.items()},
                       "relief_m": float(h.max() - h.min())}
    print(json.dumps(rep, indent=2))
    if args.json:
        args.json.write_text(json.dumps(rep, indent=2))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
