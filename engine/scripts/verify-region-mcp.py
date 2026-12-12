#!/usr/bin/env python3
"""Verify actual catchment compilation, geometry and queries in local Unreal.

Uses the latest-job slot and explicitly focuses the diagnostic region for native
captures. Run with no competing compiler client. Leaves the final region visible.
"""
import argparse
import base64
import datetime
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("planet_global_probe", ROOT / "scripts/verify-global-mcp.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
TOOLSET = module.TOOLSET
EDITOR = module.EDITOR


def close_values(actual, expected, *, tolerance=1e-8):
    """Compare typed recorded metadata while allowing JSON numeric round trips."""
    if isinstance(expected, dict):
        return isinstance(actual, dict) and all(key in actual and close_values(actual[key], value,
            tolerance=tolerance) for key, value in expected.items())
    if isinstance(expected, list):
        return isinstance(actual, list) and len(actual) == len(expected) and all(
            close_values(a, b, tolerance=tolerance) for a, b in zip(actual, expected))
    if isinstance(expected, (int, float)) and not isinstance(expected, bool):
        return isinstance(actual, (int, float)) and not isinstance(actual, bool) and math.isfinite(actual) \
            and math.isclose(actual, expected, abs_tol=tolerance, rel_tol=1e-12)
    return actual == expected


def inspection_point(local_m, transform):
    """Apply the declared source-to-Unreal reflection, scale and actual actor transform."""
    point = [100*local_m[0], -100*local_m[1], 100*local_m[2]]
    point = [value*scale for value, scale in zip(point, transform["scale_xyz"])]
    qx, qy, qz, qw = transform["rotation_quat_xyzw"]
    tx, ty, tz = (2*(qy*point[2]-qz*point[1]), 2*(qz*point[0]-qx*point[2]),
                  2*(qx*point[1]-qy*point[0]))
    rotated = [point[0]+qw*tx+qy*tz-qz*ty, point[1]+qw*ty+qz*tx-qx*tz,
               point[2]+qw*tz+qx*ty-qy*tx]
    return [value+offset for value, offset in zip(rotated, transform["location_cm"])]


def fnv1a64(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return "fnv1a64-" + format(value, "016x")


def expected_mesh_signatures(history, index):
    """Rebuild the documented audit encoding from independently read compiler bytes."""
    xy = history["grid"]["positions_xy_m"]
    heights = history["snapshots"][index]["ground_z_m"]
    vertices = "".join(f"{100*float(x):.6f},{-100*float(y):.6f},{100*float(z):.6f}\n"
                       for (x, y), z in zip(xy, heights))
    triangles = "".join(str(node) + "\n" for triangle in history["grid"]["triangles"] for node in triangle)
    return {"vertex_hash": fnv1a64(vertices.encode("ascii")), "triangle_hash": fnv1a64(triangles.encode("ascii"))}


def triangle_sample(history, index, x, y):
    """Independent brute-force XY barycentrics; smallest containing triangle wins."""
    grid = history["grid"]
    xy, height = grid["positions_xy_m"], history["snapshots"][index]["ground_z_m"]
    if not (min(v[0] for v in xy) <= x <= max(v[0] for v in xy)
            and min(v[1] for v in xy) <= y <= max(v[1] for v in xy)):
        raise ValueError("Sample outside the actual grid")
    for triangle_id, ids in enumerate(grid["triangles"]):
        a, b, c = [xy[i] for i in ids]
        denominator = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        wa = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / denominator
        wb = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / denominator
        weights = [wa, wb, 1 - wa - wb]
        if min(weights) < -1e-10:
            continue
        z = sum(weight * height[node] for node, weight in zip(ids, weights))
        points = [[*xy[node], height[node]] for node in ids]
        u = [points[1][k] - points[0][k] for k in range(3)]
        v = [points[2][k] - points[0][k] for k in range(3)]
        cross = [u[1]*v[2] - u[2]*v[1], u[2]*v[0] - u[0]*v[2], u[0]*v[1] - u[1]*v[0]]
        magnitude = math.sqrt(sum(value*value for value in cross))
        normal = [value/magnitude for value in cross]
        frame = history["frame"]
        local = [x, y, z]
        planet = [frame["origin_planet_m"][k] + x*frame["east_unit"][k]
                  + y*frame["north_unit"][k] + z*frame["up_unit"][k] for k in range(3)]
        return {"triangle_id": triangle_id, "barycentric": weights, "source_local_m": local,
                "source_planet_m": planet, "normal_local": normal}
    raise ValueError("No containing triangle")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "evidence/phase-3/mcp-region.json")
    parser.add_argument("--capture", action="store_true")
    args = parser.parse_args()
    folder = args.output.parent
    folder.mkdir(parents=True, exist_ok=True)
    client = module.module.UnrealMCP()
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "checks": [], "calls": [], "cases": [], "captures": [], "queries": []}

    def check(label, condition, detail=None):
        report["checks"].append({"label": label, "passed": bool(condition), "detail": detail})
        if not condition:
            raise AssertionError(label + ": " + str(detail))

    def call(name, arguments=None, toolset=TOOLSET):
        started = time.perf_counter()
        raw = client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": toolset, "tool_name": name, "arguments": arguments or {}}})
        value = module.unpack(raw)
        row = {"tool": name, "toolset": toolset, "elapsed_ms": (time.perf_counter()-started)*1000}
        if isinstance(value, dict):
            row["result"] = {k: v for k, v in value.items() if k not in ("data", "image")}
        report["calls"].append(row)
        return value

    def completed(started):
        check("Accepted asynchronous compile", started.get("ok"), started)
        job = started["job_id"]
        deadline = time.monotonic() + 35
        status = started
        while status.get("state") == "running" and time.monotonic() < deadline:
            time.sleep(0.1)
            status = call("GetCompileStatus", {"jobId": job})
        check("External compiler completes within its bounded lifecycle", status.get("state") == "completed", status)
        return job, status

    def paged(job):
        offset, chunks = 0, []
        deadline = time.monotonic() + 240
        while True:
            check("Regional paging has a deadline and finite page budget", time.monotonic() < deadline
                  and len(chunks) < 513, {"pages": len(chunks), "offset": offset})
            page = call("GetCompileResult", {"jobId": job, "offset": offset, "maxChars": 32768})
            check("Regional page offset and size agree", page.get("ok") and page["offset"] == offset
                  and len(page["data"]) <= 32768, {"offset": offset})
            check("Regional page advances within 16 MiB", page["next_offset"] == offset + len(page["data"])
                  and (bool(page["data"]) or page["done"]) and page["next_offset"] <= 16*1024*1024)
            chunks.append(page["data"])
            offset = page["next_offset"]
            if page["done"]:
                return "".join(chunks)

    def frame_region(display, history):
        center = display["actor_location_cm"]
        width = history["recipe"]["width_m"] * 100
        eye = {"x": center["x"] + 0.8*width, "y": center["y"] - 1.1*width,
               "z": center["z"] + 1.2*width}
        target = {**center, "z": center["z"] + 100*(display["color_minimum"]+display["color_maximum"])/2}
        delta = {axis: target[axis]-eye[axis] for axis in ("x", "y", "z")}
        camera = {"location": eye, "rotation": {
            "pitch": math.degrees(math.atan2(delta["z"], math.hypot(delta["x"], delta["y"]))),
            "yaw": math.degrees(math.atan2(delta["y"], delta["x"])), "roll": 0},
            "scale": {"x": 1, "y": 1, "z": 1}}
        call("SetCameraTransform", {"transform": camera}, EDITOR)
        check("Explicit inspection camera takes effect immediately", close_values(
            call("GetCameraTransform", toolset=EDITOR), camera))
        return camera

    def capture(label, display, camera=None):
        if not args.capture:
            return
        # This permits a frame but is not a material-readiness assertion. Inspect the PNG.
        time.sleep(0.2)
        camera = camera or call("GetCameraTransform", toolset=EDITOR)
        call("SetCameraTransform", {"transform": camera}, EDITOR)
        check("The actual regional bounds intersect the capture frustum", any(
            actor.get("refPath") == display["actor_ref_path"]
            for actor in call("GetVisibleActors", toolset=EDITOR)), label)
        value = call("CaptureViewport", {"captureTransform": camera, "annotations": None, "bShowUI": False}, EDITOR)
        raw = base64.b64decode(value["image"]["data"], validate=True)
        check("Native region capture is a PNG", raw.startswith(b"\x89PNG\r\n\x1a\n"), label)
        filename = label + ".png"
        (folder / filename).write_bytes(raw)
        report["captures"].append({"file": filename, "sha256": hashlib.sha256(raw).hexdigest(),
            "display": display, "requested_camera": camera,
            "metadata": {k: v for k, v in value.items() if k != "image"}})

    def validate_display(display, history, job, index, mode):
        check("Region identity and epoch match actual compiler output", display.get("ok")
              and display.get("job_id") == job and display.get("recipe_id") == history["recipe_id"]
              and display.get("snapshot_index") == index and display.get("mode") == mode, display)
        check("Actual native terrain counts match exported topology", display.get("vertex_count") == history["grid"]["node_count"]
              and display.get("triangle_count") == len(history["grid"]["triangles"]), display)
        expected_signatures = expected_mesh_signatures(history, index)
        check("Actual native ground buffers match independent exported geometry",
              all(display.get(key) == value for key, value in expected_signatures.items()),
              {"expected": expected_signatures, "display": display})
        check("Native colors have an actual data signature", bool(display.get("color_hash")), display)
        check("Surface inspection does not masquerade as physics collision", display.get("collision_enabled") is False, display)
        if history["recipe"]["case_name"] == "mountain-coast" and index == 0:
            check("The actual initial coastal strip has visible supported water geometry",
                  display.get("coastal_water_triangle_count", 0) > 0, display)
        if history["recipe"]["case_name"] == "mountain-coast" and index == 0:
            check("The actual initial coastal strip has visible supported water geometry",
                  display.get("water_triangle_count", 0) > 0, display)
        check("Native region carries the exact source epoch and metric scale",
              display.get("parent_recipe_id") == history["global_source"]["recipe_id"]
              and display.get("parent_snapshot_index") == history["global_source"]["epoch_index"]
              and display.get("anchor_cell_id") == history["global_source"]["cell_id"]
              and display.get("time_years") == history["snapshots"][index]["time_years"]
              and display.get("display_cm_per_source_m") == 100, display)
        check("Native inspection preserves the package edit state", display.get("world_dirty_before") == display.get("world_package_dirty"), display)
        check("Native provenance and ledgers preserve the saved source data", all(
            close_values(display.get(key), history["snapshots"][index][key])
            for key in ("lake", "water_ledger", "solid_ledger", "diagnostics"))
            and close_values(display.get("source_frame"), history["frame"]), display)
        transform = display.get("inspection_transform", {})
        check("Inspection placement is finite and has no vertical exaggeration",
              close_values(transform.get("scale_xyz"), [1, 1, 1])
              and len(transform.get("location_cm", [])) == 3
              and all(math.isfinite(v) for v in transform["location_cm"])
              and len(transform.get("rotation_quat_xyzw", [])) == 4
              and math.isclose(sum(v*v for v in transform["rotation_quat_xyzw"]), 1, abs_tol=1e-10), transform)

    def queries(display, history, index):
        width = history["recipe"]["width_m"]
        # Interior, exact diagonal, shared edge, corner and final boundary points.
        points = [(0, 0), (-width/2, -width/2), (width/2, width/2), (width/2, 0),
                  (width*0.173, -width*0.219), (-width*0.317, width*0.107)]
        for x, y in points:
            expected = triangle_sample(history, index, x, y)
            actual = call("QueryRegionSurface", {"displayId": display["display_id"], "eastM": x, "northM": y})
            row = {"snapshot_index": index, "east_m": x, "north_m": y, "expected": expected, "actual": actual}
            report["queries"].append(row)
            check("Native query identifies the independent triangle", actual.get("ok")
                  and actual.get("triangle_id") == expected["triangle_id"], row)
            for key, tolerance in (("barycentric", 1e-8), ("source_local_m", 1e-5),
                                   ("source_planet_m", 1e-5), ("normal_local", 1e-7)):
                check("Native query agrees with independent " + key, len(actual.get(key, [])) == 3
                      and max(abs(a-b) for a, b in zip(actual[key], expected[key])) <= tolerance, row)
            expected_world = inspection_point(expected["source_local_m"], display["inspection_transform"])
            check("Native world query matches the declared inspection transform", close_values(
                actual.get("world_position_cm"), dict(zip(("x", "y", "z"), expected_world)), tolerance=1e-3), row)

    try:
        initialized = client.request("initialize", {"protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-region-integration", "version": "0.4.0"}})
        client.version = initialized["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        report["camera_before"] = call("GetCameraTransform", toolset=EDITOR)
        check("Missing regional result cannot be displayed", not call("ShowRegion", {
            "jobId": "missing", "snapshotIndex": 0, "mode": "elevation"}).get("ok"))
        previous_job, previous_display = None, None
        configurations = [("plane", 16, 20), ("closed-basin", 16, 20), ("lake-spill", 16, 20),
                          ("mountain-coast", 64, 8), ("mountain-coast", 32, 20)]
        for case_name, resolution, step_count in configurations:
            artifact_name = case_name + ("-resolution64" if resolution == 64 else "")
            parent, _ = completed(call("StartGlobalCompile", {"recipe": "mixed", "seed": "1847",
                "subdivisions": 1, "steps": 20, "dtMyr": 1.0}))
            if previous_job:
                check("New parent expires the previous regional result", not call("GetCompileStatus", {"jobId": previous_job}).get("ok"))
                check("New parent clears the preceding region", call("GetRegionStatus").get("visible") is False)
                check("Old region ID cannot be scrubbed", not call("ScrubRegion", {
                    "displayId": previous_display, "snapshotIndex": 0, "mode": "elevation"}).get("ok"))
            request = {"parentJobId": parent, "parentSnapshotIndex": 20, "anchorCellId": -1,
                "caseName": case_name, "resolution": resolution,
                "widthM": 32000.0, "steps": step_count, "dtYears": 250.0}
            if case_name == "plane":
                for bad in ({"parentJobId": "missing"}, {"parentSnapshotIndex": 21}, {"anchorCellId": 80},
                            {"caseName": "unknown"}, {"resolution": 17}, {"widthM": 1}, {"steps": 0},
                            {"dtYears": 0}, {"resolution": 64, "steps": 20}):
                    check("Invalid regional request is rejected", not call("StartRegionCompile", {**request, **bad}).get("ok"), bad)
                    check("Rejected request preserves parent identity", call("GetCompileStatus", {"jobId": parent}).get("ok"))
            job, status = completed(call("StartRegionCompile", request))
            check("Accepted regional compile expires parent result", not call("GetCompileStatus", {"jobId": parent}).get("ok"))
            raw = paged(job)
            command = [str(ROOT / "build/core-release/planet-core"), "compile-catchment", "--case", case_name,
                "--global-recipe", "mixed", "--seed", "1847", "--parent-subdivisions", "1", "--parent-steps", "20",
                "--parent-dt-myr", "1", "--epoch", "20", "--source-cell", "auto", "--resolution", str(request["resolution"]),
                "--width-m", "32000", "--steps", str(step_count), "--dt-years", "250"]
            direct = subprocess.run(command, capture_output=True, text=True, check=True, timeout=30).stdout
            check(case_name + ": paged region equals standalone bytes", raw == direct, {"bytes": len(raw.encode())})
            history = json.loads(raw)
            filename = "unreal-catchment-" + artifact_name + ".json"
            (folder / filename).write_text(raw)
            report["cases"].append({"case": case_name, "request": request, "job_id": job,
                "recipe_id": history["recipe_id"], "file": filename, "sha256": hashlib.sha256(raw.encode()).hexdigest(),
                "elapsed_ms": status["elapsed_ms"]})
            camera = call("GetCameraTransform", toolset=EDITOR)
            selection = call("GetSelectedActors", toolset=EDITOR)
            shown = call("ShowRegion", {"jobId": job, "snapshotIndex": 0, "mode": "elevation"})
            validate_display(shown, history, job, 0, "elevation")
            check("ShowRegion preserves camera", call("GetCameraTransform", toolset=EDITOR) == camera)
            check("ShowRegion preserves selection", call("GetSelectedActors", toolset=EDITOR) == selection)
            queries(shown, history, 0)
            frame_region(shown, history)
            if case_name in ("lake-spill", "mountain-coast") and resolution != 64:
                capture("region-" + case_name + "-initial", shown)
            previous_job, previous_display = job, shown["display_id"]
            initial_vertices = shown["vertex_hash"]
            for index in (step_count // 2, step_count):
                shown = call("ScrubRegion", {"displayId": previous_display, "snapshotIndex": index, "mode": "elevation"})
                validate_display(shown, history, job, index, "elevation")
                queries(shown, history, index)
                if case_name in ("lake-spill", "mountain-coast") and resolution != 64:
                    capture("region-" + case_name + ("-middle" if index == step_count // 2 else "-final"), shown)
            if case_name == "mountain-coast":
                check("Actual mountain/coast ground geometry evolves", shown["vertex_hash"] != initial_vertices)
            if case_name == "lake-spill":
                mask_xy = [point for point, included in zip(history["grid"]["positions_xy_m"],
                           history["grid"]["authored_lake_mask"]) if included]
                lake_center = [(min(p[k] for p in mask_xy)+max(p[k] for p in mask_xy))/2 for k in (0, 1)]
                target = inspection_point([*lake_center, history["snapshots"][-1]["lake"]["level_m"]], shown["inspection_transform"])
                diameter_cm = max(max(p[k] for p in mask_xy)-min(p[k] for p in mask_xy) for k in (0, 1))*100
                eye = [target[0]+0.6*diameter_cm, target[1]-0.8*diameter_cm, target[2]+diameter_cm]
                direction = [a-b for a, b in zip(target, eye)]
                close_camera = {"location": dict(zip(("x", "y", "z"), eye)), "rotation": {
                    "pitch": math.degrees(math.atan2(direction[2], math.hypot(direction[0], direction[1]))),
                    "yaw": math.degrees(math.atan2(direction[1], direction[0])), "roll": 0},
                    "scale": call("GetCameraTransform", toolset=EDITOR)["scale"]}
                capture("region-lake-spill-close", shown, close_camera)
                frame_region(shown, history)
            print(artifact_name + ": native data and independent surface queries match", flush=True)

        # The final mountain/coast region is used for all modes and lifecycle checks.
        last_revision = shown["revision"]
        signatures = {"elevation": shown["color_hash"]}
        for mode in ("drainage", "sediment"):
            shown = call("ScrubRegion", {"displayId": previous_display, "snapshotIndex": 20, "mode": mode})
            validate_display(shown, history, job, 20, mode)
            check("Mode change updates native revision", shown["revision"] > last_revision)
            last_revision = shown["revision"]
            signatures[mode] = shown["color_hash"]
            capture("region-mountain-coast-" + mode, shown)
        check("Diagnostic modes have distinct data signatures", len(set(signatures.values())) == 3, signatures)
        shown = call("ScrubRegion", {"displayId": previous_display, "snapshotIndex": 20, "mode": "drainage"})
        validate_display(shown, history, job, 20, "drainage")
        camera = call("GetCameraTransform", toolset=EDITOR)
        center = shown["actor_location_cm"]
        top_camera = {"location": {"x": center["x"], "y": center["y"],
            "z": center["z"] + history["recipe"]["width_m"]*120},
            "rotation": {"pitch": -90, "yaw": 0, "roll": 0}, "scale": camera["scale"]}
        capture("region-mountain-coast-top", shown, top_camera)
        opposite = {"x": 2*center["x"]-camera["location"]["x"],
                    "y": 2*center["y"]-camera["location"]["y"], "z": camera["location"]["z"]}
        direction = {axis: center[axis]-opposite[axis] for axis in ("x", "y", "z")}
        opposite_camera = {"location": opposite, "rotation": {
            "pitch": math.degrees(math.atan2(direction["z"], math.hypot(direction["x"], direction["y"]))),
            "yaw": math.degrees(math.atan2(direction["y"], direction["x"])), "roll": 0}, "scale": camera["scale"]}
        capture("region-mountain-coast-opposite", shown, opposite_camera)
        for bad in ({"snapshotIndex": -1, "mode": "elevation"}, {"snapshotIndex": 21, "mode": "elevation"},
                    {"snapshotIndex": 0, "mode": "unknown"}):
            check("Invalid region scrub is rejected", not call("ScrubRegion", {"displayId": previous_display, **bad}).get("ok"))
        check("Outside-domain height query is rejected", not call("QueryRegionSurface", {
            "displayId": previous_display, "eastM": 16000.01, "northM": 0}).get("ok"))
        check("Stale height query is rejected", not call("QueryRegionSurface", {
            "displayId": "missing", "eastM": 0, "northM": 0}).get("ok"))
        check("Wrong ID cannot clear the region", not call("ClearRegion", {"displayId": "missing"}).get("ok"))
        cleared = call("ClearRegion", {"displayId": previous_display})
        check("Correct clear removes only the owned region", cleared.get("ok") and cleared.get("visible") is False, cleared)
        shown = call("ShowRegion", {"jobId": job, "snapshotIndex": 20, "mode": "elevation"})
        validate_display(shown, history, job, 20, "elevation")
        check("Recreated region has a new display identity", shown["display_id"] != previous_display)
        frame_region(shown, history)
        call("SelectActors", {"actors": [{"refPath": shown["actor_ref_path"]}]}, EDITOR)
        report["final_display"] = call("GetRegionStatus")
        report["max_compiler_or_display_call_ms"] = max(row["elapsed_ms"] for row in report["calls"] if row["toolset"] == TOOLSET)
        check("Recorded compiler/display calls remain under two seconds", report["max_compiler_or_display_call_ms"] < 2000,
              {"max_ms": report["max_compiler_or_display_call_ms"], "scope": "These bounded calls on this Mac only"})
        report["status"] = "pass"
    except Exception as error:
        report["error"] = str(error)
    finally:
        try:
            client.close()
        except Exception as error:
            report["cleanup_warning"] = str(error)
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"status": report["status"], "checks": len(report["checks"]), "error": report.get("error"), "report": str(args.output)}))
    return 0 if report["status"] == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
