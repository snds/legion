#!/usr/bin/env python3
"""Exercise the real global compiler and transient diagnostic globe in Unreal.

Uses the latest-job slot, changes the diagnostic view/camera, and leaves a final
mixed-recipe globe visible. Run with no other compiler client active.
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
spec = importlib.util.spec_from_file_location("planet_mcp", ROOT / "scripts/probe-mcp.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
TOOLSET = "PlanetCompilerHost.PlanetCompilerTools"
EDITOR = "EditorToolset.EditorAppToolset"


def unpack(response):
    if response.get("isError"):
        raise RuntimeError(str(response))
    for block in response.get("content", []):
        if block.get("type") == "text":
            value = json.loads(block["text"])
            if isinstance(value, dict) and "returnValue" in value:
                value = value["returnValue"]
            return json.loads(value) if isinstance(value, str) else value
    raise ValueError("No JSON tool result")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "evidence/phase-2/mcp-global.json")
    parser.add_argument("--capture", action="store_true", help="Save actual viewport PNGs and camera metadata")
    args = parser.parse_args()
    folder = args.output.parent
    folder.mkdir(parents=True, exist_ok=True)
    client = module.UnrealMCP()
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "checks": [], "calls": [], "cases": [], "captures": []}

    def check(label, condition, detail=None):
        report["checks"].append({"label": label, "passed": bool(condition), "detail": detail})
        if not condition:
            raise AssertionError(label + ": " + str(detail))

    def raw_call(name, arguments=None, toolset=TOOLSET):
        started = time.perf_counter()
        response = client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": toolset, "tool_name": name, "arguments": arguments or {}}})
        elapsed = (time.perf_counter() - started) * 1000
        report["calls"].append({"tool": name, "toolset": toolset, "elapsed_ms": elapsed})
        return response

    def call(name, arguments=None, toolset=TOOLSET):
        value = unpack(raw_call(name, arguments, toolset))
        if isinstance(value, dict):
            report["calls"][-1]["result"] = {k: v for k, v in value.items() if k not in ("data", "image")}
        return value

    def capture(label, display, camera_override=None):
        if not args.capture:
            return
        # Allow at least one editor frame after applying the cached render revision.
        time.sleep(0.2)
        # UE 5.8's reflected call path requires explicit optional parameters here.
        camera = camera_override or call("GetCameraTransform", toolset=EDITOR)
        response = raw_call("CaptureViewport", {"captureTransform": camera,
            "annotations": None, "bShowUI": False}, EDITOR)
        value = unpack(response)
        encoded = value.get("image", {}).get("data")
        if not encoded:
            encoded = next((c["data"] for c in response.get("content", []) if c.get("type") == "image"), None)
        check("Viewport capture contains PNG data", bool(encoded), label)
        raw = base64.b64decode(encoded, validate=True)
        check("Viewport capture is an actual PNG", raw.startswith(b"\x89PNG\r\n\x1a\n"), label)
        filename = label + ".png"
        (folder / filename).write_bytes(raw)
        report["captures"].append({"file": filename, "sha256": hashlib.sha256(raw).hexdigest(),
            "display": display, "requested_camera": camera,
            "metadata": {k: v for k, v in value.items() if k != "image"}})

    def compile_case(recipe):
        request = {"recipe": recipe, "seed": "1847", "subdivisions": 1, "steps": 20, "dtMyr": 1.0}
        started = call("StartGlobalCompile", request)
        check(recipe + ": global compilation starts", started.get("ok"), started)
        job = started["job_id"]
        status = started
        deadline = time.monotonic() + 35
        while status.get("state") == "running" and time.monotonic() < deadline:
            time.sleep(0.1)
            status = call("GetCompileStatus", {"jobId": job})
        check(recipe + ": standalone process completes", status.get("state") == "completed", status)
        offset, chunks = 0, []
        page_deadline = time.monotonic() + 120
        while True:
            check(recipe + ": result retrieval remains bounded", time.monotonic() < page_deadline
                  and len(chunks) < 513, {"pages": len(chunks), "offset": offset})
            page = call("GetCompileResult", {"jobId": job, "offset": offset, "maxChars": 32768})
            check(recipe + ": result page has expected offset and bound", page.get("ok")
                and page["offset"] == offset and len(page["data"]) <= 32768, {"offset": offset})
            check(recipe + ": result page advances within the output limit",
                  page["next_offset"] == offset + len(page["data"])
                  and (bool(page["data"]) or page["done"])
                  and page["next_offset"] <= 16 * 1024 * 1024, {"offset": offset, "next": page["next_offset"]})
            chunks.append(page["data"])
            offset = page["next_offset"]
            if page["done"]:
                break
        raw = "".join(chunks)
        direct = subprocess.run([str(ROOT / "build/core-release/planet-core"), "compile-global",
            "--recipe", recipe, "--seed", "1847", "--subdivisions", "1", "--steps", "20", "--dt-myr", "1"],
            capture_output=True, text=True, check=True, timeout=30).stdout
        check(recipe + ": editor result equals standalone bytes", raw == direct,
              {"bytes": len(raw.encode()), "pages": len(chunks)})
        history = json.loads(raw)
        (folder / ("unreal-" + recipe + ".json")).write_text(raw)
        report["cases"].append({"recipe": recipe, "job_id": job, "recipe_id": history["recipe_id"],
            "sha256": hashlib.sha256(raw.encode()).hexdigest(), "elapsed_ms": status["elapsed_ms"]})
        print(recipe + ": actual compiler output matches through Unreal", flush=True)
        return job, history

    def validate_display(label, display, job, history, index, mode):
        expected = history["snapshots"][index]
        check(label + ": display identity and snapshot match compiler data", display.get("ok")
              and display.get("job_id") == job and display.get("recipe_id") == history["recipe_id"]
              and display.get("snapshot_index") == index and display.get("mode") == mode
              and display.get("time_myr") == expected["time_myr"], display)
        check(label + ": native mesh and boundary counts match", display.get("cell_count") == len(history["mesh"]["faces"])
              and display.get("edge_count") == len(history["mesh"]["edges"])
              and display.get("boundary_count") == len(expected["boundaries"]), display)
        check(label + ": physical radius is explicit", display.get("source_radius_m") == history["recipe"]["radius_m"]
              and display.get("display_radius_cm", 0) > 0, display)
        check(label + ": native colors have an inspectable signature", bool(display.get("color_hash")), display)
        check(label + ": boundaries use bounded opaque geometry",
              display.get("overlay_vertex_count") == 8 * len(history["mesh"]["edges"])
              and display.get("overlay_triangle_count") == 4 * len(history["mesh"]["edges"])
              and "ordinary scene depth" in display.get("edge_rendering", ""), display)

    try:
        initialized = client.request("initialize", {"protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-global-integration", "version": "0.3.0"}})
        client.version = initialized["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        report["camera_before"] = call("GetCameraTransform", toolset=EDITOR)
        report["globe_before"] = call("GetGlobeStatus")
        for bad in [{"recipe": "unknown"}, {"seed": "bad quote\""}, {"subdivisions": 3}, {"steps": 0},
                    {"dtMyr": 0}, {"dtMyr": 2}, {"subdivisions": 2, "steps": 32}]:
            check("Invalid global request fails: " + str(bad), not call("StartGlobalCompile", bad)["ok"], bad)
        check("Missing global result cannot be shown", not call("ShowGlobe", {
            "jobId": "missing", "snapshotIndex": 0, "mode": "plate"})["ok"])
        previous_job, previous_display = None, None
        for recipe in ("static", "rigid", "mixed"):
            job, history = compile_case(recipe)
            if previous_job:
                check("New compiler job expires the previous result", not call("GetCompileStatus", {"jobId": previous_job})["ok"])
                check("New compiler job clears the previous diagnostic globe", call("GetGlobeStatus").get("visible") is False)
                check("Old display ID cannot be scrubbed", not call("ScrubGlobe", {
                    "displayId": previous_display, "snapshotIndex": 0, "mode": "plate"})["ok"])
            camera_before_show = call("GetCameraTransform", toolset=EDITOR)
            selection_before_show = call("GetSelectedActors", toolset=EDITOR)
            shown = call("ShowGlobe", {"jobId": job, "snapshotIndex": 0, "mode": "plate"})
            validate_display(recipe + " initial", shown, job, history, 0, "plate")
            check(recipe + ": showing the globe preserves the editor camera",
                  call("GetCameraTransform", toolset=EDITOR) == camera_before_show)
            check(recipe + ": showing the globe preserves actor selection",
                  call("GetSelectedActors", toolset=EDITOR) == selection_before_show)
            check(recipe + ": showing the globe preserves the package edit state",
                  shown.get("world_dirty_before") == shown.get("world_package_dirty"))
            call("FocusOnActors", {"actors": [{"refPath": shown["actor_ref_path"]}]}, EDITOR)
            previous_job, previous_display = job, shown["display_id"]
        # The mixed case is the final current result and remains visible after testing.
        dirty_before = shown.get("world_package_dirty")
        for bad in [{"snapshotIndex": -1, "mode": "plate"}, {"snapshotIndex": 21, "mode": "plate"},
                    {"snapshotIndex": 0, "mode": "unknown"}]:
            check("Invalid globe request is rejected", not call("ScrubGlobe", {"displayId": previous_display, **bad})["ok"], bad)
        capture("globe-plate-initial", shown)
        previous_revision = shown["revision"]
        signatures = {"initial_plate": shown["color_hash"]}
        for index, mode, label in [(10, "plate", "globe-plate-middle"), (20, "plate", "globe-plate-final"),
                                   (20, "age", "globe-age-final"), (20, "thickness", "globe-thickness-final")]:
            display = call("ScrubGlobe", {"displayId": previous_display, "snapshotIndex": index, "mode": mode})
            validate_display(label, display, job, history, index, mode)
            check("Scrubbing preserves the editor package dirty state", display.get("world_package_dirty") == dirty_before)
            check("Scrubbing advances the render revision", display["revision"] > previous_revision)
            previous_revision = display["revision"]
            signatures[label] = display["color_hash"]
            capture(label, display)
        check("Plate colors change over the saved history", signatures["initial_plate"] != signatures["globe-plate-final"])
        check("Age and thickness modes display distinct data", len({signatures["globe-plate-final"],
              signatures["globe-age-final"], signatures["globe-thickness-final"]}) == 3)
        camera = call("GetCameraTransform", toolset=EDITOR)
        center = display["actor_location_cm"]
        opposite_location = {axis: 2 * center[axis] - camera["location"][axis] for axis in ("x", "y", "z")}
        direction = {axis: center[axis] - opposite_location[axis] for axis in ("x", "y", "z")}
        opposite_camera = {"location": opposite_location, "rotation": {
            "pitch": math.degrees(math.atan2(direction["z"], math.hypot(direction["x"], direction["y"]))),
            "yaw": math.degrees(math.atan2(direction["y"], direction["x"])), "roll": 0}, "scale": camera["scale"]}
        capture("globe-thickness-opposite", display, opposite_camera)
        check("Wrong display ID cannot clear a visible globe", not call("ClearGlobe", {"displayId": "missing"})["ok"])
        cleared = call("ClearGlobe", {"displayId": previous_display})
        check("Clear removes the owned diagnostic globe", cleared.get("ok") and cleared.get("visible") is False, cleared)
        check("Cleared ID cannot be scrubbed", not call("ScrubGlobe", {
            "displayId": previous_display, "snapshotIndex": 0, "mode": "plate"})["ok"])
        shown = call("ShowGlobe", {"jobId": job, "snapshotIndex": 20, "mode": "plate"})
        validate_display("Recreated final globe", shown, job, history, 20, "plate")
        check("Recreation uses a fresh display identity", shown["display_id"] != previous_display)
        call("FocusOnActors", {"actors": [{"refPath": shown["actor_ref_path"]}]}, EDITOR)
        call("SelectActors", {"actors": [{"refPath": shown["actor_ref_path"]}]}, EDITOR)
        report["final_display"] = call("GetGlobeStatus")
        report["max_compiler_or_display_call_ms"] = max(c["elapsed_ms"] for c in report["calls"] if c["toolset"] == TOOLSET)
        check("Recorded compiler/display requests stay under two seconds",
              report["max_compiler_or_display_call_ms"] < 2000,
              {"max_ms": report["max_compiler_or_display_call_ms"], "scope": "This Mac and these bounded requests only"})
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
