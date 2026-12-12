#!/usr/bin/env python3
"""Retain real viewport submissions, replacement/collision and ordered captures.

Exclusive editor ownership is required. Every run uses a new output directory;
failures and received evidence are saved before any assertion terminates a run.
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
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("terrain_mcp", ROOT / "scripts/verify-terrain-mcp.py")
legacy = importlib.util.module_from_spec(spec)
spec.loader.exec_module(legacy)
bridge = legacy.bridge
TERRAIN, EDITOR, COMPILER = legacy.TERRAIN, legacy.EDITOR, legacy.COMPILER


def sha(data):
    return hashlib.sha256(data).hexdigest()


def calibrated_view(row):
    """Independent pinhole intrinsics/source mapping from saved engine values."""
    raw, transform = row["raw_view"], row["inspection_transform"]
    assert transform["rotation_quat_xyzw"] == [0, 0, 0, 1]
    assert transform["scale_xyz"] == [1, 1, 1]
    origin = transform["location_cm"]
    world = raw["origin_world_cm"]
    rect, m = raw["rect"], raw["projection_no_aa"]
    width, height = rect["width"], rect["height"]
    result = {"position_m": [(world[0]-origin[0])/100, -(world[1]-origin[1])/100,
                              (world[2]-origin[2])/100],
              "viewport_width": width, "viewport_height": height,
              "focal_x_px": width*m[0][0]/2, "focal_y_px": height*m[1][1]/2,
              "principal_x_px": width*(1+m[2][0])/2,
              "principal_y_px": height*(1-m[2][1])/2, "near_m": raw["near_cm"]/100}
    for key in ("right", "up", "forward"):
        v = raw[key + "_world"]
        result[key] = [v[0], -v[1], v[2]]
    return result


def close_values(a, b, absolute=1e-8, relative=1e-10):
    if isinstance(a, dict):
        return all(k in b and close_values(v, b[k], absolute, relative) for k, v in a.items())
    if isinstance(a, list):
        return len(a) == len(b) and all(close_values(x, y, absolute, relative) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and not isinstance(a, bool):
        return math.isfinite(a) and math.isfinite(b) and math.isclose(a, b, abs_tol=absolute, rel_tol=relative)
    return a == b


def unreal_rotator_basis(pitch_deg, yaw_deg, roll_deg):
    """Reconstruct UE FRotationMatrix axes from a requested FRotator."""
    pitch, yaw, roll = map(math.radians, (pitch_deg, yaw_deg, roll_deg))
    sp, cp = math.sin(pitch), math.cos(pitch)
    sy, cy = math.sin(yaw), math.cos(yaw)
    sr, cr = math.sin(roll), math.cos(roll)
    return {
        "forward_world": [cp*cy, cp*sy, sp],
        "right_world": [sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp],
        "up_world": [-(cr*sp*cy+sr*sy), cy*sr-cr*sp*sy, cr*cp],
    }


class Run:
    def __init__(self, folder, captures):
        self.folder, self.captures = folder, captures
        self.client = bridge.module.UnrealMCP()
        self.tracking = self.display = None
        self.current_camera = None
        self.source = self.source_path = None
        self.rows = {}
        self.report = {"started_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
            "status": "fail", "human_acceptance": "pending", "checks": [], "calls": [],
            "cases": [], "captures": [], "paths": [], "log_snapshots": [], "actual_probes": 0,
            "script_sha256": sha(Path(__file__).read_bytes()), "errors": []}

    def save(self, name, value):
        text = value if isinstance(value, str) else json.dumps(value, indent=2, allow_nan=False) + "\n"
        (self.folder/name).write_text(text)
        return {"file": name, "sha256": sha(text.encode())}

    def check(self, label, passed, detail=None):
        self.report["checks"].append({"label": label, "passed": bool(passed), "detail": detail})
        if not passed:
            raise AssertionError(label + ": " + str(detail))

    def call(self, tool, arguments=None, toolset=TERRAIN):
        start = time.perf_counter()
        value = bridge.unpack(self.client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": toolset, "tool_name": tool, "arguments": arguments or {}}}))
        self.report["calls"].append({"tool": tool, "toolset": toolset,
            "started_seconds": start, "elapsed_ms": (time.perf_counter()-start)*1000,
            "result": {k: v for k, v in value.items() if k not in ("image", "data", "probes", "poses_json", "steps")}
            if isinstance(value, dict) else value})
        return value

    def initialize(self):
        init = self.client.request("initialize", {"protocolVersion": self.client.version, "capabilities": {},
            "clientInfo": {"name": "planet-view-native-verifier", "version": "0.6.0"}})
        self.client.version = init["protocolVersion"]
        self.client.request("notifications/initialized", notification=True)
        self.report["camera_before"] = self.call("GetCameraTransform", toolset=EDITOR)
        self.report["selection_before"] = self.call("GetSelectedActors", toolset=EDITOR)
        self.check("PIE is inactive before the live run", self.call("IsPIERunning", toolset=EDITOR) is False)

    def completed(self, started, terrain=False):
        self.check("External compilation accepted", started.get("ok"), started)
        job, status, deadline = started["job_id"], started, time.monotonic()+40
        while status.get("state") in ("running", "preparing") and time.monotonic() < deadline:
            time.sleep(.1)
            status = self.call("GetTerrainBuildStatus" if terrain else "GetCompileStatus", {"jobId": job},
                               TERRAIN if terrain else COMPILER)
        self.check("External compilation completes within its bound", status.get("state") == "completed", status)
        return job, status

    def paged(self, tool, identity, toolset=TERRAIN, snapshot=False):
        chunks, offset, snapshot_id, total = [], 0, None, None
        deadline = time.monotonic()+180
        while True:
            self.check("Paged result remains bounded", time.monotonic()<deadline and len(chunks)<513)
            page = self.call(tool, {**identity, "offset": offset, "maxChars": 32768}, toolset)
            self.check("Page offset and content length agree", page.get("ok") and page["offset"] == offset
                and page["next_offset"] == offset+len(page["data"]) and len(page["data"])<=32768, tool)
            if snapshot:
                if snapshot_id is None:
                    snapshot_id, total = page["snapshot_id"], page["total_chars"]
                self.check("Tracking pages retain a single immutable snapshot",
                    page["snapshot_id"] == snapshot_id and page["total_chars"] == total, snapshot_id)
            chunks.append(page["data"])
            offset = page["next_offset"]
            if page["done"]:
                text = "".join(chunks)
                self.check("Nonempty paged result fits the bound", 0 < len(text) <= 16*1024*1024)
                return text
            self.check("Paging advances", bool(page["data"]))

    def setup_surface(self):
        parent, _ = self.completed(self.call("StartGlobalCompile", {
            "recipe": "mixed", "seed": "1847", "subdivisions": 1, "steps": 20, "dtMyr": 1.0}, COMPILER))
        region, _ = self.completed(self.call("StartRegionCompile", {"parentJobId": parent,
            "parentSnapshotIndex": 20, "anchorCellId": -1, "caseName": "mountain-coast",
            "resolution": 64, "widthM": 32000, "steps": 8, "dtYears": 250}, COMPILER))
        raw = self.paged("GetCompileResult", {"jobId": region}, COMPILER)
        history = json.loads(raw)
        self.save("region.json", raw)
        self.source = legacy.source_from_region(history, 8)
        self.source_path = self.folder/"source.txt"
        self.source_path.write_text(legacy.source_text(self.source))
        job, _ = self.completed(self.call("StartTerrainBuild", {"regionJobId": region, "snapshotIndex": 8,
            "selection": "coarse", "maxErrorM": 10, "pinEastM": 0, "pinNorthM": 0, "pinRadiusM": 0}), True)
        raw = self.paged("GetTerrainBuildResult", {"jobId": job})
        self.initial_mesh = json.loads(raw)
        self.save("initial-terrain.json", raw)
        shown = self.call("ShowTerrain", {"jobId": job, "mode": "elevation"})
        self.check("Initial terrain display accepted", shown.get("ok"), shown)
        self.display = shown["display_id"]
        deadline = time.monotonic()+35
        while time.monotonic()<deadline:
            status = self.call("GetTerrainStatus", {"displayId": self.display})
            if status.get("revision_id") == self.initial_mesh["revision_id"] and status.get("collision_enabled"):
                break
            time.sleep(.1)
        self.check("Initial geometry and collision publish together", status.get("revision_id") ==
            status.get("collision_revision_id") == self.initial_mesh["revision_id"], status)
        self.report["initial_display"] = status
        self.report["region_job_id"] = region

    def camera(self, distance, lateral=0):
        origin = self.report["initial_display"]["inspection_transform"]["location_cm"]
        mean_z = sum(self.source["ground_z_m"])/len(self.source["ground_z_m"])
        target = [origin[0]+lateral*100, origin[1], origin[2]+mean_z*100]
        eye = [target[0], target[1]+distance*100, origin[2]+(max(self.source["ground_z_m"])+distance*.7)*100]
        delta = [target[i]-eye[i] for i in range(3)]
        return {"location": dict(zip(("x", "y", "z"), eye)), "rotation": {
            "pitch": math.degrees(math.atan2(delta[2], math.hypot(*delta[:2]))),
            "yaw": math.degrees(math.atan2(delta[1], delta[0])), "roll": 0},
            "scale": {"x": 1, "y": 1, "z": 1}}

    def move(self, label, distance, lateral=0):
        camera = self.camera(distance, lateral)
        self.current_camera = camera
        self.call("SetCameraTransform", {"transform": camera}, EDITOR)
        # SetCameraTransform updates editor state without forcing a background
        # viewport submission. CaptureViewport asks that same bound viewport to
        # draw once; the image is intentionally discarded except at named
        # visual checkpoints. The controller still observes BeginRenderViewFamily.
        submitted = self.call("CaptureViewport", {"captureTransform": camera,
            "annotations": None, "bShowUI": False}, EDITOR)
        self.check("Evidence camera move produces an actual viewport submission",
                   isinstance(submitted, dict) and submitted.get("image", {}).get("data"), label)
        self.report["paths"].append({"label": label, "issued_seconds": time.perf_counter(),
            "camera": camera, "submission_driver": "CaptureViewport draw; image discarded"})
        return camera

    def camera_path(self, label, cameras, interval_ms=30):
        poses = [[camera["location"][axis] for axis in ("x", "y", "z")] +
                 [camera["rotation"][axis] for axis in ("pitch", "yaw", "roll")]
                 for camera in cameras]
        started = self.call("StartTerrainCameraPath", {"trackingId": self.tracking,
            "posesJson": json.dumps(poses, separators=(",", ":")), "intervalMs": interval_ms})
        self.check("Bounded camera path starts before applying a pose", started.get("ok") and
                   started["state"] == "running" and started["applied_poses"] == 0 and
                   started["submitted_poses"] == 0 and started["pose_count"] == len(cameras), started)
        path_id, status, deadline = started["path_id"], started, time.monotonic()+35
        polls = []
        while status["state"] == "running" and time.monotonic() < deadline:
            time.sleep(.05)
            status = self.call("GetTerrainCameraPathStatus", {
                "trackingId": self.tracking, "pathId": path_id})
            polls.append({k: v for k, v in status.items() if k not in ("poses_json", "steps")})
        self.check("Ordinary editor ticks complete every requested camera submission",
                   status.get("ok") and status["state"] == "completed" and
                   status["applied_poses"] == status["submitted_poses"] == len(cameras) and
                   len(status["steps"]) == len(cameras) and
                   all(step["observed"] for step in status["steps"]), status)
        record = self.save(label+"-camera-path.json", status)
        self.report["paths"].append({"label": label, "path_id": path_id, "interval_ms": interval_ms,
            "pose_count": len(cameras), "status": record, "polls": polls,
            "submission_driver": "session-owned ordinary editor ticker and bound viewport Draw"})
        self.current_camera = cameras[-1]
        return status

    def tracking_status(self):
        value = self.call("GetTerrainTrackingStatus", {"trackingId": self.tracking})
        self.check("Tracking identity remains available", value.get("ok") and value["tracking_id"] == self.tracking, value)
        queue = value["queue"]
        self.check("Only one preparation or cook and one desired view exist",
                   queue["preparation"]+queue["cook"]<=1 and queue["desired"]<=1, queue)
        self.check("Committed render and collision identities agree",
                   value["revision_id"] == value["collision_revision_id"], value)
        return value

    def settle(self, timeout=40):
        deadline, previous, stable_since = time.monotonic()+timeout, None, time.monotonic()
        while time.monotonic()<deadline:
            status = self.tracking_status()
            self.check("Tracking has not stopped unexpectedly", status["state"] not in ("failed", "stopped"), status)
            keys = status["committed_leaf_keys"]
            idle = status["queue"]["preparation"] == status["queue"]["cook"] == 0
            if not idle or keys != previous:
                previous, stable_since = keys, time.monotonic()
            raw = status.get("raw_view", {})
            requested = list(self.current_camera["location"].values()) if self.current_camera else []
            observed = raw.get("origin_world_cm", [])
            current = requested and len(observed)==3 and math.dist(observed, requested)<1e-4
            planned = status.get("desired_plan_sequence") == status["desired_sequence"]
            if idle and current and planned and keys == status["desired_leaf_keys"] and time.monotonic()-stable_since >= .7:
                return status
            time.sleep(.1)
        raise AssertionError("Tracking did not settle: " + str(status))

    def log(self, label):
        raw = self.paged("GetTerrainTrackingLog", {"trackingId": self.tracking}, snapshot=True)
        doc = json.loads(raw)
        self.report["log_snapshots"].append(self.save(label+"-submissions.json", raw))
        self.check("Log retains at most 256 actual submissions", len(doc["rows"])<=256)
        for row in doc["rows"]:
            key = (self.tracking, row["sequence"])
            if key in self.rows:
                self.check("Repeated submission identity has immutable content", self.rows[key] == row, key)
            self.rows[key] = row
            self.check("Native source view independently matches actual engine projection",
                       close_values(calibrated_view(row), row["view"]), {"sequence": row["sequence"]})
            self.check("Every recorded submitted surface has matching collision",
                       row["revision_id"] == row["collision_revision_id"] and
                       (row["evaluation"] is None or row["committed_leaf_keys"] == row["evaluation"]["leaf_keys"]), row["sequence"])
        self.save("all-submissions.json", list(self.rows.values()))
        return doc

    def capture(self, label, camera):
        if not self.captures:
            return
        before = self.tracking_status()
        image = self.call("CaptureViewport", {"captureTransform": camera, "annotations": None, "bShowUI": False}, EDITOR)
        after = self.tracking_status()
        raw = base64.b64decode(image["image"]["data"], validate=True)
        self.check("Original-resolution capture contains PNG bytes", raw.startswith(b"\x89PNG\r\n\x1a\n"))
        filename = label+".png"
        (self.folder/filename).write_bytes(raw)
        self.report["captures"].append({"file": filename, "sha256": sha(raw), "captured_seconds": time.perf_counter(),
            "camera": camera, "before": before, "after": after,
            "metadata": {k: v for k, v in image.items() if k != "image"}})

    def audit_case(self, label, status):
        job = status.get("last_completed_job_id") or status["last_job_id"]
        job_status = self.call("GetTerrainBuildStatus", {"jobId": job})
        self.check("Tracking's completed job remains retrievable", job_status.get("ok") and
                   job_status["state"] == "completed", job_status)
        raw = self.paged("GetTerrainBuildResult", {"jobId": job})
        plan = json.loads(raw)
        transfer = job_status["view_transfer"]
        view_path = self.folder/(label+".view")
        view_path.write_text(transfer)
        direct = subprocess.run([str(ROOT/"build/core-release/planet-core"), "compile-terrain-view",
            "--source", str(self.source_path), "--view", str(view_path)], capture_output=True, text=True, timeout=35)
        self.check("Live compiled plan equals direct Release bytes", direct.returncode == 0 and direct.stdout == raw,
                   {"case": label, "stderr": direct.stderr})
        mesh = plan["terrain"]
        uploaded_raw = self.paged("GetTerrainMesh", {"displayId": self.display})
        uploaded = json.loads(uploaded_raw)
        self.check("Retrieved live plan is the committed surface", uploaded["revision_id"] ==
                   uploaded["collision_revision_id"] == mesh["revision_id"] == status["revision_id"])
        expected = [[legacy.float32(x*100), legacy.float32(-y*100), legacy.float32(z*100)]
                    for x, y, z in (v["position_m"] for v in mesh["vertices"])]
        self.check("Actual uploaded vertices/topology equal the view plan", uploaded["vertices_cm"] == expected
                   and uploaded["triangles"] == mesh["triangles"] and uploaded["node_ids"] ==
                   [v["node_id"] for v in mesh["vertices"]])
        self.save(label+"-plan.json", raw)
        self.save(label+"-uploaded.json", uploaded_raw)
        surface = legacy.UploadedSurface(uploaded, self.source["width_m"], self.source["resolution"])
        candidates = legacy.probe_points(mesh, 1100, 9827+len(self.report["cases"]))
        boundary = [p for p in candidates if p[2] == "domain-boundary"][::4][:64]
        edges = [p for p in candidates if p[2] in ("actual-triangle-edge", "near-edge")][:64]
        interior = [p for p in candidates if p[2] == "random-interior"][:128]
        points = boundary+edges+interior
        self.check("Live collision sample includes boundaries, seams and interiors", len(points)>=200
                   and len(interior)>=80 and len(edges)>=40)
        actual = self.call("ProbeTerrainSurfaces", {"displayId": self.display,
            "pointsJson": json.dumps([[x, y] for x, y, _ in points])})
        self.check("Real collision batch retains committed geometry", actual.get("ok") and
                   len(actual["probes"]) == len(points) and actual["revision_id"] == actual["collision_revision_id"] == mesh["revision_id"])
        records = []
        for (x, y, kind), probe in zip(points, actual["probes"]):
            reference = surface.query(x, y)
            trace, query = probe["trace"], probe["query"]
            pos = reference["source_local_m"]
            origin = uploaded["inspection_transform"]["location_cm"]
            world = [100*pos[0]+origin[0], -100*pos[1]+origin[1], 100*pos[2]+origin[2]]
            error = math.dist(trace["world_cm"], world)/100 if "world_cm" in trace else None
            records.append({"point": [x, y], "kind": kind, "reference": reference,
                            "trace": trace, "query": query, "world_error_m": error})
        self.save(label+"-probes.json", records)
        self.report["actual_probes"] += len(records)
        self.check("Actual replacement collision agrees with uploaded surface within 2 cm", all(
            r["trace"].get("ok") and r["trace"].get("hit") and r["query"].get("ok") and
            r["trace"]["revision_id"] == r["trace"]["collision_revision_id"] == mesh["revision_id"] and
            r["trace"]["source_id"] == r["query"]["source_id"] == mesh["source_id"] and
            r["query"]["revision_id"] == r["query"]["collision_revision_id"] == mesh["revision_id"] and
            math.dist(r["query"]["source_local_m"],r["reference"]["source_local_m"])<=1e-6 and
            r["world_error_m"] is not None and
            r["world_error_m"]<=.02 for r in records), label)
        self.report["cases"].append({"label": label, "status": status, "job_status": job_status,
            "plan": label+"-plan.json", "uploaded": label+"-uploaded.json", "probes": label+"-probes.json",
            "probe_count": len(records), "max_world_error_m": max(r["world_error_m"] for r in records)})
        print(label+": "+str(len(mesh["leaves"]))+" leaves, "+str(len(records))+" actual collision probes", flush=True)

    def execute(self):
        self.initialize()
        self.setup_surface()
        camera = self.move("initial-far", 300000)
        started = self.call("StartTerrainTracking", {"displayId": self.display, "maxErrorPx": 1.5,
                            "mergeRatio": .7, "pinRadiusM": 0})
        self.check("Camera following starts on the immutable active source", started.get("ok"), started)
        self.tracking = started["tracking_id"]
        self.capture("00-first-submission", camera)
        self.settle()
        self.capture("00-far", camera)
        self.log("00-far")
        self.check("Legacy manual rebuild rejects while following owns the pipeline", not self.call(
            "StartTerrainBuild", {"regionJobId": self.report["region_job_id"], "snapshotIndex": 8,
            "selection": "finest", "maxErrorM": 10, "pinEastM": 0, "pinNorthM": 0, "pinRadiusM": 0}).get("ok"))
        self.completed(self.call("StartGlobalCompile", {"recipe": "mixed", "seed": "1847",
            "subdivisions": 0, "steps": 1, "dtMyr": 1.0}, COMPILER))
        expired = self.call("GetCompileStatus", {"jobId": self.report["region_job_id"]}, COMPILER)
        self.check("Original regional job expires from the latest-job cache", not expired.get("ok"), expired)
        self.report["source_expiry"] = expired
        previous_revision = self.tracking_status()["revision_id"]
        distances = [120000, 60000, 30000, 16000, 9000, 5000, 9000, 16000, 60000, 300000,
                     5000, 300000, 5000, 300000]
        for index, distance in enumerate(distances, 1):
            label = f"{index:02d}-distance-{distance}"
            camera = self.move(label, distance)
            if index in (1, 5, 6, 11):
                self.capture(label+"-pending", camera)
            status = self.settle()
            if status["revision_id"] != previous_revision:
                self.audit_case(label, status)
                previous_revision = status["revision_id"]
            if index in (1, 3, 5, 6, 8, 10, 11, 14):
                self.capture(label+"-settled", camera)
            self.log(label)
        stationary = self.tracking_status()
        self.camera_path("stationary", [self.camera(distances[-1]) for _ in range(12)], 30)
        stationary_after = self.settle()
        self.check("Stationary view reuses geometry without preparation or publication",
                   stationary_after["counts"]["starts"] == stationary["counts"]["starts"] and
                   stationary_after["counts"]["publications"] == stationary["counts"]["publications"])
        self.log("stationary")
        rapid_before = self.tracking_status()
        self.report["rapid_before"] = rapid_before
        rapid_path = self.camera_path("rapid-cuts", [self.camera(5000 if i%2 else 300000,
            (i%3-1)*500) for i in range(56)], 30)
        self.report["rapid_path"] = {k: v for k, v in rapid_path.items() if k not in ("poses_json", "steps")}
        rapid_after = self.settle()
        self.log("rapid-cuts")
        self.report["rapid_after"] = rapid_after
        path_rows = [row for row in self.rows.values() if row.get("path_id") == rapid_path["path_id"]]
        self.check("Every rapid path pose has one tagged actual render submission",
                   len(path_rows) == 56 and {row["path_pose_index"] for row in path_rows} == set(range(56)))
        path_rows.sort(key=lambda row: row["path_pose_index"])
        path_poses = json.loads(rapid_path["poses_json"])
        self.check("Every tagged submission has the requested camera origin and basis", all(
            close_values(row["raw_view"]["origin_world_cm"], pose[:3], absolute=1e-4,
                         relative=1e-12) and
            close_values({key: row["raw_view"][key] for key in
                          ("forward_world", "right_world", "up_world")},
                         unreal_rotator_basis(*pose[3:]), absolute=2e-6, relative=1e-10)
            for pose, row in zip(path_poses, path_rows)))
        pending_views = {json.dumps(row["view"],sort_keys=True) for row in path_rows
            if row["pending_operation"] in ("preparation", "cook")
            and row["desired_sequence"] > row["accepted_sequence"]}
        self.check("At least two changed actual views arrive while accepted geometry remains pending",
                   len(pending_views)>=2,len(pending_views))
        self.check("Accepted geometry publishes before the rapid-cut stream ends", any(
            row["path_pose_index"] < 55 and row["publication_count"] > rapid_before["counts"]["publications"]
            for row in path_rows), {"before": rapid_before["counts"], "path_rows": len(path_rows)})
        self.check("Rapid camera changes cannot starve accepted publication",
                   rapid_after["counts"]["publications"] > rapid_before["counts"]["publications"],
                   {"before": rapid_before, "after": rapid_after})
        # A bounded stream of actual camera changes makes the submission minimum explicit.
        jitter = [self.camera(60000*(1+.002*math.sin(i)), 10*math.sin(i*.3)) for i in range(110)]
        self.camera_path("threshold-jitter-a", jitter[:55], 30)
        self.log("jitter-54")
        self.camera_path("threshold-jitter-b", jitter[55:], 30)
        self.log("jitter-109")
        self.settle()
        for i in range(12):
            camera = self.move("ordered-motion-"+str(i), 60000*math.exp(-i/5), 500*math.sin(i/3))
            self.capture(f"motion-{i:02d}", camera)
        final = self.settle()
        self.log("final")
        self.check("At least 100 evaluated actual render submissions retained",
                   sum(row["evaluation"] is not None for row in self.rows.values())>=100, len(self.rows))
        self.check("At least ten geometry publications observed", final["counts"]["publications"]>=10, final["counts"])
        self.check("At least 2000 real collision probes retained across replacements", self.report["actual_probes"]>=2000)
        stopped = self.call("StopTerrainTracking", {"trackingId": self.tracking})
        self.check("Explicit Stop retains the complete surface", stopped.get("ok") and
                   stopped["revision_id"] == stopped["collision_revision_id"] == final["revision_id"], stopped)
        self.report["final_tracking"] = stopped
        self.report["final_display"] = self.call("GetTerrainStatus", {"displayId": self.display})
        self.check("The run leaves the level clean", self.report["final_display"]["world_package_dirty"] is False)
        self.report["status"] = "pass"

    def finish(self):
        self.report["submission_count"] = len(self.rows)
        self.report["summary"] = {"total": len(self.report["checks"]),
            "passed": sum(c["passed"] for c in self.report["checks"]),
            "actual_probes": self.report["actual_probes"], "geometry_cases": len(self.report["cases"])}
        self.save("report.json", self.report)
        self.client.close()

    def restore_editor_state(self):
        if "camera_before" in self.report:
            self.call("SetCameraTransform", {"transform": self.report["camera_before"]}, EDITOR)
            restored = self.call("GetCameraTransform", toolset=EDITOR)
            self.check("Evidence run restores the original editor camera",
                       close_values(restored, self.report["camera_before"]), restored)
        if "selection_before" in self.report:
            self.call("SelectActors", {"actors": self.report["selection_before"]}, EDITOR)
            restored = self.call("GetSelectedActors", toolset=EDITOR)
            self.check("Evidence run restores the original actor selection",
                       restored == self.report["selection_before"], restored)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--capture", action="store_true")
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Preserve the prior run and use a new output directory")
    folder = args.output.resolve()
    folder.mkdir(parents=True)
    run = Run(folder, args.capture)
    try:
        run.execute()
    except Exception as error:
        run.report["errors"].append(type(error).__name__+": "+str(error))
        print(run.report["errors"][-1], flush=True)
        if run.tracking:
            try:
                run.report["failure_stop"] = run.call("StopTerrainTracking", {"trackingId": run.tracking})
            except Exception as cleanup:
                run.report["errors"].append("Stop cleanup: "+str(cleanup))
    finally:
        try:
            run.restore_editor_state()
        except Exception as cleanup:
            run.report["status"] = "fail"
            run.report["errors"].append("Editor-state cleanup: "+str(cleanup))
        run.finish()
    return 0 if run.report["status"] == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
