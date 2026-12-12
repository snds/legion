#!/usr/bin/env python3
"""Exercise native terrain publication and real collision against uploaded buffers.

Run with exclusive ownership of PlanetCompiler's local editor tools. Results are
written to a new directory so an unsuccessful execution cannot be overwritten.
"""
import argparse
import base64
import datetime
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import time

from verify_terrain import GeometryOracle, validate_terrain

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("global_mcp", ROOT / "scripts/verify-global-mcp.py")
bridge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bridge)
COMPILER = bridge.TOOLSET
EDITOR = bridge.EDITOR
TERRAIN = "PlanetCompilerHost.PlanetTerrainTools"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def g17(value):
    return "0" if value == 0 else format(value, ".17g")


def source_from_region(history, index):
    return {"region_recipe_id": history["recipe_id"], "snapshot_index": index,
            "time_years": history["snapshots"][index]["time_years"],
            "resolution": history["recipe"]["resolution"], "width_m": history["recipe"]["width_m"],
            "ground_z_m": history["snapshots"][index]["ground_z_m"]}


def source_text(source):
    header = (f"planet-terrain-source-v1\n{source['region_recipe_id']}\n"
              f"{source['snapshot_index']} {g17(source['time_years'])} "
              f"{source['resolution']} {g17(source['width_m'])}\n")
    return header + "".join(g17(z) + "\n" for z in source["ground_z_m"])


def float32(value):
    return struct.unpack("f", struct.pack("f", value))[0]


class UploadedSurface:
    """Independent XY binning and plane reconstruction from actual CPU buffers."""
    def __init__(self, uploaded, width, resolution):
        self.uploaded = uploaded
        self.width, self.n = width, resolution
        self.vertices = [(x / 100, -y / 100, z / 100) for x, y, z in uploaded["vertices_cm"]]
        self.triangles = uploaded["triangles"]
        self.bins = {}
        for tid, tri in enumerate(self.triangles):
            points = [self.vertices[i] for i in tri]
            lo = [self.cell(min(p[k] for p in points)) for k in (0, 1)]
            hi = [self.cell(max(p[k] for p in points)) for k in (0, 1)]
            for j in range(max(0, lo[1] - 1), min(self.n, hi[1] + 1) + 1):
                for i in range(max(0, lo[0] - 1), min(self.n, hi[0] + 1) + 1):
                    self.bins.setdefault((i, j), []).append(tid)

    def cell(self, x):
        return min(self.n, max(0, math.floor((x / self.width + 0.5) * self.n)))

    def query(self, x, y):
        if not (-self.width / 2 <= x <= self.width / 2 and -self.width / 2 <= y <= self.width / 2):
            raise ValueError("Outside uploaded source domain")
        for tid in self.bins.get((self.cell(x), self.cell(y)), []):
            tri = self.triangles[tid]
            a, b, c = (self.vertices[i] for i in tri)
            det = (b[1]-c[1])*(a[0]-c[0]) + (c[0]-b[0])*(a[1]-c[1])
            if not det:
                raise ValueError("Degenerate uploaded triangle")
            wa = ((b[1]-c[1])*(x-c[0]) + (c[0]-b[0])*(y-c[1])) / det
            wb = ((c[1]-a[1])*(x-c[0]) + (a[0]-c[0])*(y-c[1])) / det
            weights = [wa, wb, 1-wa-wb]
            if min(weights) < -1e-10:
                continue
            z = math.fsum(w*p[2] for w, p in zip(weights, (a, b, c)))
            u, v = ([b[k]-a[k] for k in range(3)], [c[k]-a[k] for k in range(3)])
            cross = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]
            length = math.sqrt(sum(q*q for q in cross))
            normal = [q/length for q in cross]
            if normal[2] < 0:
                normal = [-q for q in normal]
            return {"triangle_index": tid, "node_ids": [self.uploaded["node_ids"][i] for i in tri],
                    "barycentric": weights, "source_local_m": [x, y, z], "normal_local": normal}
        raise ValueError(f"No uploaded triangle at {(x, y)}")


def probe_points(mesh, count, seed):
    """Distinct samples include edges, corners, diagonals and near-edge interiors."""
    rng = random.Random(seed)
    source = mesh["source"]
    width, n = source["width_m"], source["resolution"]
    points, seen = [], set()

    def add(x, y, kind):
        if len(points) < count and (x, y) not in seen:
            seen.add((x, y))
            points.append((x, y, kind))

    # The boundary is intentionally included: collision cracks may hide there.
    for j in range(n + 1):
        for i in range(n + 1):
            if i in (0, n) or j in (0, n):
                add((i/n-0.5)*width, (j/n-0.5)*width, "domain-boundary")
    edges = set()
    for triangle in mesh["triangles"]:
        for i, j in zip(triangle, triangle[1:] + triangle[:1]):
            edges.add(tuple(sorted((i, j))))
    ordered = sorted(edges)
    rng.shuffle(ordered)
    for edge in ordered[:max(1, count // 5)]:
        a, b = [mesh["vertices"][v]["position_m"] for v in edge]
        x, y = (a[0]+b[0])/2, (a[1]+b[1])/2
        add(x, y, "actual-triangle-edge")
        epsilon = width/n*1e-7
        if abs(x)+epsilon < width/2 and abs(y)+epsilon < width/2:
            add(x+epsilon, y-epsilon, "near-edge")
    while len(points) < count:
        add(rng.uniform(-width/2, width/2), rng.uniform(-width/2, width/2), "random-interior")
    return points


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True, help="New evidence directory")
    parser.add_argument("--capture", action="store_true")
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists; preserve it and choose a new directory")
    folder = args.output.resolve()
    folder.mkdir(parents=True)
    client = bridge.module.UnrealMCP()
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "checks": [], "calls": [], "cases": [], "captures": [],
              "probe_count": 0, "distinct_probe_count": 0, "failures": [],
              "human_acceptance": "pending", "probe_script_sha256": sha(Path(__file__).read_bytes())}
    errors, distinct = [], set()

    def check(label, condition, detail=None):
        report["checks"].append({"label": label, "passed": bool(condition), "detail": detail})
        if not condition:
            raise AssertionError(label + ": " + str(detail))

    def call(tool, arguments=None, toolset=TERRAIN):
        begin = time.perf_counter()
        value = bridge.unpack(client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": toolset, "tool_name": tool, "arguments": arguments or {}}}))
        report["calls"].append({"tool": tool, "toolset": toolset,
            "elapsed_ms": (time.perf_counter()-begin)*1000,
            "result": {k: v for k, v in value.items() if k not in ("image", "data", "probes")}
            if isinstance(value, dict) else value})
        return value

    def save(name, value):
        text = value if isinstance(value, str) else json.dumps(value, indent=2) + "\n"
        (folder / name).write_text(text)
        return {"file": name, "sha256": sha(text.encode())}

    def completed(started, terrain=False):
        check("Compilation accepted", started.get("ok"), started)
        job = started["job_id"]
        status = started
        end = time.monotonic() + 40
        while status.get("state") in ("running", "preparing") and time.monotonic() < end:
            time.sleep(0.1)
            status = call("GetTerrainBuildStatus" if terrain else "GetCompileStatus", {"jobId": job},
                          TERRAIN if terrain else COMPILER)
        check("Bounded external preparation completed", status.get("state") == "completed", status)
        return job, status

    def paged(tool, identity, toolset=TERRAIN):
        chunks, offset = [], 0
        end = time.monotonic() + 180
        cap = (8 if toolset == TERRAIN else 16)*1024*1024
        while True:
            check("Paging stays within time/page budget", time.monotonic() < end and len(chunks) < 513)
            page = call(tool, {**identity, "offset": offset, "maxChars": 32768}, toolset)
            check("Page identity, offset and size are valid", page.get("ok") and page["offset"] == offset
                  and len(page["data"]) <= 32768, {"tool": tool, "offset": offset})
            check("Page advances with bounded output", page["next_offset"] == offset + len(page["data"])
                  and (page["data"] or page["done"]) and page["next_offset"] <= cap)
            chunks.append(page["data"])
            offset = page["next_offset"]
            if page["done"]:
                return "".join(chunks)

    def ready_display(shown, expected):
        check("Terrain show accepted", shown.get("ok"), shown)
        display = shown["display_id"]
        status = shown
        end = time.monotonic() + 35
        while time.monotonic() < end:
            status = call("GetTerrainStatus", {"displayId": display})
            if status.get("revision_id") == expected and status.get("collision_revision_id") == expected:
                break
            time.sleep(0.05)
        check("Cooked collision and render revision publish together", status.get("ok")
              and status.get("revision_id") == status.get("collision_revision_id") == expected
              and status.get("collision_enabled") is True, status)
        check("Terrain publication leaves the level clean", status.get("world_package_dirty") is False, status)
        return display, status

    def capture(label, status, mesh, close=False, top=False):
        if not args.capture:
            return
        location = status["inspection_transform"]["location_cm"]
        width = mesh["source"]["width_m"]*100
        mean_z = sum(mesh["source"]["ground_z_m"])/len(mesh["source"]["ground_z_m"])*100
        target = [location[0], location[1], location[2]+mean_z]
        if close:
            # Center near the southwest refinement junction for seam inspection.
            target[0] -= width*0.25
            target[1] += width*0.25
        scale = 0.2 if close else 1.2
        eye = [target[0]+width*scale*0.8, target[1]-width*scale, target[2]+width*scale]
        if top:
            eye = [target[0], target[1], target[2]+width*1.5]
        delta = [target[k]-eye[k] for k in range(3)]
        camera = {"location": dict(zip(("x", "y", "z"), eye)), "rotation": {
            "pitch": math.degrees(math.atan2(delta[2], math.hypot(*delta[:2]))),
            "yaw": math.degrees(math.atan2(delta[1], delta[0])), "roll": 0},
            "scale": {"x": 1, "y": 1, "z": 1}}
        call("SetCameraTransform", {"transform": camera}, EDITOR)
        value = call("CaptureViewport", {"captureTransform": camera, "annotations": None, "bShowUI": False}, EDITOR)
        raw = base64.b64decode(value["image"]["data"], validate=True)
        check("Capture has original PNG bytes", raw.startswith(b"\x89PNG\r\n\x1a\n"), label)
        filename = label + ".png"
        (folder / filename).write_bytes(raw)
        report["captures"].append({"file": filename, "sha256": sha(raw), "display": status,
            "requested_camera": camera, "metadata": {k: v for k, v in value.items() if k != "image"}})

    try:
        init = client.request("initialize", {"protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-terrain-native-verifier", "version": "0.5.0"}})
        client.version = init["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        report["camera_before"] = call("GetCameraTransform", toolset=EDITOR)
        report["selection_before"] = call("GetSelectedActors", toolset=EDITOR)
        report["terrain_before"] = call("GetTerrainStatus", {"displayId": ""})
        check("Missing terrain result cannot show", not call("ShowTerrain", {"jobId": "missing", "mode": "elevation"}).get("ok"))
        check("Missing terrain display cannot query", not call("QueryTerrainSurface", {
            "displayId": "missing", "eastM": 0, "northM": 0}).get("ok"))
        current_display, current_revision = None, None
        sources = [("mountain-coast", 32, 20), ("lake-spill", 32, 20), ("mountain-coast", 64, 8)]
        case_number = 0
        for source_case, resolution, steps in sources:
            parent_job, _ = completed(call("StartGlobalCompile", {
                "recipe": "mixed", "seed": "1847", "subdivisions": 1, "steps": 20, "dtMyr": 1.0}, COMPILER))
            region_request = {"parentJobId": parent_job, "parentSnapshotIndex": 20, "anchorCellId": -1,
                "caseName": source_case, "resolution": resolution, "widthM": 32000, "steps": steps, "dtYears": 250}
            region_job, _ = completed(call("StartRegionCompile", region_request, COMPILER))
            raw_region = paged("GetCompileResult", {"jobId": region_job}, COMPILER)
            history = json.loads(raw_region)
            source_label = f"{source_case}-{resolution}"
            save(source_label + "-region.json", raw_region)
            if source_case == "mountain-coast" and resolution == 32:
                selections = [(0, "coarse", 10, 0), (0, "mixed", 10, 0), (0, "finest", 10, 0),
                              (0, "coarse", 10, 0), (10, "error", 5, 0), (20, "coarse", 10, 2000)]
            elif source_case == "lake-spill":
                selections = [(0, "mixed", 10, 0), (10, "finest", 10, 0), (20, "error", 1, 0)]
            else:
                selections = [(0, "coarse", 10, 0), (4, "mixed", 10, 0), (8, "finest", 10, 0)]
            for index, selection, budget, radius in selections:
                case_number += 1
                label = f"{case_number:02d}-{source_label}-{index}-{selection}"
                source = source_from_region(history, index)
                transfer = source_text(source)
                source_path = folder / (label + ".source")
                source_path.write_text(transfer)
                request = {"regionJobId": region_job, "snapshotIndex": index, "selection": selection,
                    "maxErrorM": budget, "pinEastM": 0, "pinNorthM": 0, "pinRadiusM": radius}
                camera_before = call("GetCameraTransform", toolset=EDITOR)
                selection_before = call("GetSelectedActors", toolset=EDITOR)
                started = call("StartTerrainBuild", request)
                if current_display:
                    pending = call("GetTerrainStatus", {"displayId": current_display})
                    check("Preparing replacement retains active render/collision identity",
                          pending.get("revision_id") == pending.get("collision_revision_id") == current_revision, pending)
                job, status = completed(started, terrain=True)
                raw = paged("GetTerrainBuildResult", {"jobId": job})
                direct = subprocess.run([str(ROOT / "build/core-release/planet-core"), "compile-terrain",
                    "--source", str(source_path), "--selection", selection, "--max-error-m", str(budget),
                    "--pin-east-m", "0", "--pin-north-m", "0", "--pin-radius-m", str(radius)],
                    capture_output=True, text=True, check=True, timeout=30).stdout
                check("Unreal terrain output equals direct portable bytes", raw == direct, label)
                mesh = json.loads(raw)
                check("Exact region snapshot is retained", mesh["source"] == source, label)
                expected_request = {"selection": selection, "max_error_m": budget, "pin_east_m": 0,
                                    "pin_north_m": 0, "pin_radius_m": radius}
                geometry_audit = validate_terrain(mesh, source, expected_request,
                                                 oracle=GeometryOracle(source), probe_count=0)
                save(label + "-independent-audit.json", geometry_audit)
                check("Independent oracle validates live hierarchy, stitches and error", True, label)
                saved_output = save(label + "-terrain.json", raw)
                shown = call("ShowTerrain", {"jobId": job, "mode": "elevation"})
                current_display, shown = ready_display(shown, mesh["revision_id"])
                current_revision = mesh["revision_id"]
                check("Showing terrain preserves camera", call("GetCameraTransform", toolset=EDITOR) == camera_before)
                check("Showing terrain preserves selection", call("GetSelectedActors", toolset=EDITOR) == selection_before)
                uploaded_text = paged("GetTerrainMesh", {"displayId": current_display})
                uploaded = json.loads(uploaded_text)
                saved_upload = save(label + "-uploaded.json", uploaded_text)
                check("Uploaded revision is the actual collision revision", uploaded["revision_id"]
                      == uploaded["collision_revision_id"] == current_revision)
                expected_positions = [[float32(x*100), float32(-y*100), float32(z*100)]
                                      for x, y, z in (v["position_m"] for v in mesh["vertices"])]
                check("Actual uploaded vertices equal expected float quantization", uploaded["vertices_cm"] == expected_positions)
                check("Actual uploaded topology equals the selected mesh", uploaded["triangles"] == mesh["triangles"]
                      and uploaded["node_ids"] == [v["node_id"] for v in mesh["vertices"]]
                      and uploaded["triangle_tiles"] == mesh["triangle_tiles"])
                transform = uploaded["inspection_transform"]
                check("Actual uploaded transform is the declared unit inspection placement",
                      transform == {"location_cm": [0, 0, 10000000],
                                    "rotation_quat_xyzw": [0, 0, 0, 1], "scale_xyz": [1, 1, 1]})
                surface = UploadedSurface(uploaded, source["width_m"], resolution)
                points = probe_points(mesh, 1100, 7319+case_number)
                records = []
                for offset in range(0, len(points), 256):
                    batch_points = points[offset:offset+256]
                    batch = call("ProbeTerrainSurfaces", {"displayId": current_display,
                        "pointsJson": json.dumps([[x, y] for x, y, _ in batch_points])})
                    check("Batch evaluates exactly the requested probes", batch.get("ok")
                          and len(batch["probes"]) == len(batch_points), {"case": label, "offset": offset})
                    check("Batch keeps render/collision revision coherent", batch.get("revision_id")
                          == batch.get("collision_revision_id") == current_revision)
                    for (x, y, kind), actual in zip(batch_points, batch["probes"]):
                        reference = surface.query(x, y)
                        query, trace = actual["query"], actual["trace"]
                        row = {"east_m": x, "north_m": y, "kind": kind, "reference": reference,
                               "query": query, "trace": trace}
                        records.append(row)
                        report["probe_count"] += 1
                        distinct.add((mesh["source_id"], mesh["revision_id"], x, y))
                        trace_error = math.dist(trace["source_local_m"], reference["source_local_m"]) if "source_local_m" in trace else None
                        query_error = math.dist(query["source_local_m"], reference["source_local_m"]) if "source_local_m" in query else None
                        p = reference["source_local_m"]
                        expected_world_cm = [100*p[0], -100*p[1], 100*p[2]+10000000]
                        world_error = math.dist(trace["world_cm"], expected_world_cm)/100 if "world_cm" in trace else None
                        query_world_error = math.dist(query["world_cm"], expected_world_cm)/100 if "world_cm" in query else None
                        row["trace_error_m"], row["query_error_m"] = trace_error, query_error
                        row["world_error_m"], row["query_world_error_m"] = world_error, query_world_error
                        if trace_error is not None:
                            errors.append(trace_error)
                        valid = query.get("ok") and trace.get("ok") and trace.get("hit") \
                            and trace.get("collision_revision_id") == current_revision \
                            and query.get("revision_id") == trace.get("revision_id") == current_revision \
                            and query.get("source_id") == trace.get("source_id") == mesh["source_id"] \
                            and query.get("inspection_transform") == trace.get("inspection_transform") == transform \
                            and query_error is not None and trace_error is not None \
                            and world_error is not None and query_world_error is not None \
                            and world_error <= .02 and query_world_error <= 1e-6 \
                            and query_error <= 1e-6 and trace_error <= 0.02
                        if not valid:
                            report["failures"].append({"case": label, "probe": row})
                    # Save every received hit before reporting a failed batch.
                    save(label + "-probes.json", records)
                    check("Actual collision and uploaded surface agree within 2 cm", not report["failures"],
                          report["failures"][:3])
                check("Query triangle identities match actual uploaded faces", all(
                    row["query"]["triangle_index"] == row["reference"]["triangle_index"]
                    and row["query"]["node_ids"] == row["reference"]["node_ids"] for row in records), label)
                check("Query barycentrics and face normals describe the actual face", all(
                    math.dist(row["query"]["barycentric"], row["reference"]["barycentric"]) <= 1e-9
                    and math.dist(row["query"]["normal_local"], row["reference"]["normal_local"]) <= 1e-8
                    for row in records), label)
                check("Outside terrain queries fail", not call("QueryTerrainSurface", {
                    "displayId": current_display, "eastM": source["width_m"], "northM": 0}).get("ok"))
                check("Invalid mode leaves active surface intact", not call("ShowTerrain", {
                    "jobId": job, "mode": "invalid"}).get("ok"))
                report["cases"].append({"label": label, "request": request, "job_id": job,
                    "revision_id": current_revision, "source_id": mesh["source_id"], "display": shown,
                    "output": saved_output, "uploaded": saved_upload, "probe_file": label + "-probes.json",
                    "probe_count": len(records), "max_collision_error_m": max(r["trace_error_m"] for r in records),
                    "build_status": status})
                if case_number in (1, 2, 3, 4, 6, 8, 11, 12):
                    capture(label, shown, mesh)
                if case_number in (2, 11):
                    detail = call("ShowTerrain", {"jobId": job, "mode": "detail"})
                    check("Detail mode keeps cooked revision", detail.get("revision_id") == current_revision
                          and detail.get("collision_revision_id") == current_revision, detail)
                    capture(label + "-detail-close", detail, mesh, close=True)
                    error_view = call("ShowTerrain", {"jobId": job, "mode": "error"})
                    capture(label + "-error-top", error_view, mesh, top=True)
                    call("ShowTerrain", {"jobId": job, "mode": "elevation"})
                print(f"{label}: {len(records)} real collision probes; max {max(r['trace_error_m'] for r in records):.8f} m", flush=True)
        report["distinct_probe_count"] = len(distinct)
        check("At least 10000 distinct actual native probes retained", len(distinct) >= 10000)
        report["final_display"] = call("GetTerrainStatus", {"displayId": current_display})
        report["status"] = "pass"
    except Exception as error:
        report["error"] = type(error).__name__ + ": " + str(error)
        print(report["error"], flush=True)
    finally:
        report["distinct_probe_count"] = len(distinct)
        if errors:
            sorted_errors = sorted(errors)
            report["collision_error_m"] = {"max": sorted_errors[-1],
                "p50": sorted_errors[int(0.5*(len(errors)-1))], "p95": sorted_errors[int(0.95*(len(errors)-1))],
                "p99": sorted_errors[int(0.99*(len(errors)-1))]}
        report["summary"] = {"checks": len(report["checks"]),
            "passed": sum(row["passed"] for row in report["checks"]), "actual_probes": report["probe_count"]}
        save("report.json", report)
        try:
            client.close()
        except Exception as error:
            print("MCP session cleanup: " + str(error), flush=True)
    return 0 if report["status"] == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
