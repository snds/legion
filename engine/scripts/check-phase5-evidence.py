#!/usr/bin/env python3
"""Fail-closed audit of retained phase-five evidence; no editor/network calls.

This reuses the independently frozen numerical oracle. It verifies recorded
execution, provenance and explicit review attestations, not human acceptance.
"""
from __future__ import annotations
import argparse
import ast
import copy
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import struct
import sys
import xml.etree.ElementTree as ET
import zlib

PROJECTION_SOURCE = "ViewMatrices.GetViewToClip@BeginRenderViewFamily_pre_temporal_aa"
# Actual UE float SinCos at yaw -90 retained a 4.371139e-8 axis residual.
# Allow one tenth of a microunit per component, still rejecting view modifiers.
CAMERA_BASIS_ABS_TOL = 1e-7
PORTABLE_TESTS = {"core-api", "history-api", "global-api", "global-cli", "core-cli", "catchment-api",
                  "catchment-cli", "terrain-api", "terrain-cli", "terrain-view-api", "terrain-view-cli"}
NATIVE_TESTS = {
    "PlanetCompiler.Adapter.ContractTypes", "PlanetCompiler.Global.TypedGeometryContract",
    "PlanetCompiler.Global.DisplayLifecycle", "PlanetCompiler.Global.ScheduledPlayback",
    "PlanetCompiler.Region.Contract", "PlanetCompiler.Region.DisplayAndQuery", "PlanetCompiler.Region.ScheduledPlayback",
    "PlanetCompiler.Terrain.Contract", "PlanetCompiler.Terrain.ViewContract", "PlanetCompiler.Terrain.TrackingLog",
    "PlanetCompiler.Terrain.FollowingLifecycle", "PlanetCompiler.Terrain.AsyncCollisionLifecycle",
    "PlanetCompiler.Terrain.CameraPathContract",
    *("PlanetCompiler.Terrain.Worker."+n for n in ("cancel_term_ignore", "timeout_term_ignore", "stdout_overflow", "stderr_overflow", "invalid_schema")),
    *("PlanetCompiler.Adapter.Process."+n for n in ("cancel_term_ignore", "timeout_term_ignore", "stdout_overflow", "stderr_overflow",
        "malformed_json", "invalid_schema", "nonzero_exit", "public_api_busy_cancel", "region_cancel_term_ignore", "region_invalid_schema")),
}
LIMITS = {"bounded_regional_source", "no_added_source_detail", "discrete_replacements_may_pop",
          "cpu_pinhole_correspondence_only", "whole_globe_not_accepted", "photographic_fidelity_not_accepted",
          "production_performance_not_accepted", "human_visual_acceptance_pending"}
PLAN_CASES = {f"{n}-{v}" for n in ("flat", "xy-plane", "spike", "saddle", "half-ulps") for v in ("top", "oblique", "far-off-axis")} | {
    "aspect-focal", "principal-offset", "maximum-grid", "nonmonotone-pin", "outside-pin", "outside-disjoint-pin",
    "whole-domain-pin", "negative-height-half-ulp", "behind-near", "near-equality", "near-intersection", "finest-unmet-upload-floor"}
DEFECTS = {"omitted-xy-upload", "omitted-quantization-pad", "coarse-node-only-aabb", "understated-off-axis-bound",
    "wrong-projection-factor", "nearest-depth-clamp", "false-finest-ready", "wrong-basis", "wrong-source", "stale-previous-source",
    "geometry-tied-to-camera", "partition-missing-face", "partition-duplicate-key", "partition-hidden-policy",
    "false-pin-satisfied", "wrong-worst-leaf", "skipped-balance-child-predicates"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def pairs(values):
    result = {}
    for key, value in values:
        require(key not in result, "Duplicate JSON key: "+key)
        result[key] = value
    return result


def parse(text):
    def real(value):
        result = float(value)
        require(math.isfinite(result), "Nonfinite JSON number")
        return result
    return json.loads(text, object_pairs_hook=pairs,
        parse_float=real,
        parse_constant=lambda x: (_ for _ in ()).throw(ValueError("Nonfinite JSON: "+x)))


def read(path):
    return parse(path.read_text())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def safe(base, name):
    require(isinstance(name, str) and name and not Path(name).is_absolute(), "Expected a relative evidence/source path")
    path = (base/name).resolve()
    require(path.is_relative_to(base.resolve()), "Path escapes its evidence/source root: "+name)
    return path


def finite(value, label):
    require(type(value) in (int, float) and math.isfinite(value), "Nonfinite/non-numeric "+label)
    return value


def passing(report, label, minimum=1, key="id"):
    rows = report.get("checks", [])
    require(isinstance(rows, list) and len(rows) >= minimum, label+": missing check rows")
    require(all(isinstance(r, dict) and r.get("passed") is True for r in rows), label+": failed/non-Boolean check")
    if key == "id":
        require(all(isinstance(r.get(key), str) and r[key] for r in rows), label+": missing check IDs")
        require(len({r[key] for r in rows}) == len(rows), label+": duplicate check IDs")
    summary = report.get("summary")
    if summary and "total" in summary:
        require(summary["total"] == summary["passed"] == len(rows) and summary.get("failed", 0) == 0,
                label+": counts disagree with executed check rows")
    return {r.get(key, str(i)): r for i, r in enumerate(rows)}


def unwrap(raw):
    value = raw
    for _ in range(12):
        if isinstance(value, str):
            value = parse(value)
        elif isinstance(value, dict) and "returnValue" in value:
            value = value["returnValue"]
        elif isinstance(value, dict) and "content" in value:
            text = [x["text"] for x in value["content"] if x.get("type") == "text"]
            require(len(text) == 1, "Ambiguous native raw response")
            value = text[0]
        else:
            return value
    raise ValueError("Native raw response nesting exceeds bound")


def validate_projection(raw):
    require(raw.get("projection_source") == PROJECTION_SOURCE, "Missing/wrong amended projection acquisition provenance")
    require(raw.get("temporal_aa_jitter") == [0, 0] and all(type(x) in (int, float) for x in raw["temporal_aa_jitter"]),
            "Actual submission has temporal projection jitter")
    m = raw["projection_no_aa"]
    require(isinstance(m, list) and len(m) == 4 and all(isinstance(r, list) and len(r) == 4 for r in m), "Projection matrix shape")
    for row in m:
        for x in row:
            finite(x, "projection entry")
    for i, j in ((0,1),(0,2),(0,3),(1,0),(1,2),(1,3),(3,0),(3,1),(3,3)):
        require(abs(m[i][j]) <= 1e-12, "Unsupported skew/orthographic projection")
    require(abs(m[2][3]-1) <= 1e-12 and m[0][0] > 0 and m[1][1] > 0, "Unsupported perspective projection")
    rect = raw["rect"]
    require(all(type(rect[k]) in (int, float) and int(rect[k]) == rect[k] for k in ("x", "y", "width", "height")), "Nonintegral constrained rectangle")
    require(64 <= rect["width"] <= 8192 and 64 <= rect["height"] <= 8192, "Constrained output size outside contract")


def png_size(path):
    data = path.read_bytes()
    require(data[:8] == b"\x89PNG\r\n\x1a\n", "Capture is not original PNG bytes")
    offset, dimensions, image_data, ended = 8, None, False, False
    while offset < len(data):
        require(offset+12 <= len(data), "Truncated PNG chunk")
        count = struct.unpack(">I", data[offset:offset+4])[0]
        kind = data[offset+4:offset+8]
        end = offset+12+count
        require(end <= len(data), "Truncated PNG payload")
        payload = data[offset+8:offset+8+count]
        crc = struct.unpack(">I", data[offset+8+count:end])[0]
        require(zlib.crc32(kind+payload)&0xffffffff == crc, "PNG chunk checksum changed")
        if kind == b"IHDR":
            require(dimensions is None and count == 13 and offset == 8, "Invalid PNG header")
            dimensions = struct.unpack(">II", payload[:8])
        image_data |= kind == b"IDAT"
        offset = end
        if kind == b"IEND":
            require(count == 0 and offset == len(data), "PNG contains trailing bytes")
            ended = True
            break
    require(dimensions and all(dimensions) and image_data and ended, "Incomplete PNG")
    return dimensions


def portable_xml(path):
    root = ET.parse(path).getroot()
    tests = list(root.iter("testcase"))
    for suite in root.iter():
        if suite.tag in ("testsuite", "testsuites"):
            require(all(int(suite.attrib.get(k, "0")) == 0 for k in ("failures", "errors", "skipped", "disabled")), "Portable XML reports incomplete execution")
    require(len(tests) == 11 and {t.attrib.get("name") for t in tests} == PORTABLE_TESTS, "Portable test coverage differs from all eleven required tests")
    require(all(t.attrib.get("status") == "run" and all(t.find(k) is None for k in ("failure", "error", "skipped")) for t in tests), "Portable test failed/skipped")


def native_results(report):
    require(report["status"] == "pass", "Native automation failed")
    results = report["results"]
    require(unwrap(report["raw"]["RunTestsByFilter"]) == results, "Native summary differs from raw tool response")
    require(results["passed"] == results["total"] == len(results["tests"]) == 28 and results["failed"] == results["skipped"] == 0, "Native automation incomplete")
    require({r["name"] for r in results["tests"]} == NATIVE_TESTS and all(r["state"] == "Success" and not r.get("errors") for r in results["tests"]), "Native tests missing, repeated or failed")


def unreal_camera_basis(pitch, yaw, roll):
    """FRotator world X/Y/Z axes are camera forward/right/up, respectively.

    Derive from the requested angles, never from the submitted view. Unreal's
    pitch and roll signs correspond to Rz(yaw) Ry(-pitch) Rx(-roll).
    """
    pitch, yaw, roll = (math.radians(x) for x in (pitch, yaw, roll))
    sp, cp, sy, cy, sr, cr = math.sin(pitch), math.cos(pitch), math.sin(yaw), math.cos(yaw), math.sin(roll), math.cos(roll)
    return {"forward_world": [cp*cy, cp*sy, sp],
        "right_world": [sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp],
        "up_world": [-cr*sp*cy-sr*sy, sr*cy-cr*sp*sy, cr*cp]}


def rapid_camera_path(folder, run, rows, audit_inputs):
    """Bind the bounded asynchronous camera request to actual tagged draws."""
    links = [p for p in run["paths"] if p["label"] == "rapid-cuts"]
    require(len(links) == 1, "Missing/repeated rapid camera path link")
    link = links[0]
    require(link["status"]["file"] == "rapid-cuts-camera-path.json", "Missing retained rapid camera path")
    name = link["status"]["file"]
    path = safe(folder, name)
    require(digest(path) == link["status"]["sha256"] == audit_inputs.get(name), "Rapid camera path hash/input mismatch")
    record = read(path)
    require(run["rapid_path"] == {k:v for k,v in record.items() if k not in ("poses_json", "steps")}, "Rapid path summary differs from retained status")
    before, after = run["rapid_before"], run["rapid_after"]
    require(record["ok"] is True and record["state"] == "completed" and
        record["pose_count"] == record["applied_poses"] == record["submitted_poses"] == link["pose_count"] == 56,
        "Rapid camera path did not complete all 56 submissions")
    require(record["path_id"] and record["path_id"] == link["path_id"] and
        record["tracking_id"] == before["tracking_id"] == after["tracking_id"] == run["final_tracking"]["tracking_id"],
        "Rapid camera path belongs to another path/session")
    require(20 <= finite(record["interval_ms"], "camera path interval") == link["interval_ms"] <= 100 and
        record["deadline_ms"] == 30000 and 0 <= finite(record["elapsed_ms"], "camera path duration") < 30000,
        "Rapid camera path interval/deadline violates its bounded contract")
    request = record["poses_json"]
    require(isinstance(request, str) and len(request) <= 32768, "Missing/oversized bounded camera request")
    poses = parse(request)
    require(isinstance(poses, list) and len(poses) == 56, "Rapid camera request does not contain 56 poses")
    tagged = [r for r in rows if r.get("path_id") == record["path_id"]]
    require(len(tagged) == 56 and all(type(r.get("path_pose_index")) is int for r in tagged) and
        [r["path_pose_index"] for r in tagged] == list(range(56)), "Rapid path lacks 56 unique ordered tagged submissions")
    steps = record["steps"]
    require(isinstance(steps, list) and len(steps) == 56, "Rapid path lacks all retained steps")
    prior_sequence, prior_finished = before["observed_sequence"], finite(record["started_seconds"], "path start")
    for index, (pose, step, row) in enumerate(zip(poses, steps, tagged)):
        require(isinstance(pose, list) and len(pose) == 6 and
            all(type(x) in (int, float) and math.isfinite(x) for x in pose) and
            all(-360 <= x <= 360 for x in pose[3:]), "Invalid raw camera pose")
        require(type(step["pose_index"]) is int and step["pose_index"] == index and step["observed"] is True and
            step["location_world_cm"] == pose[:3] and step["rotation_pitch_yaw_roll_deg"] == pose[3:],
            "Camera path step differs from its requested pose")
        require(prior_sequence <= step["sequence_before"] < row["sequence"] <= step["sequence_after"] <= after["observed_sequence"] and
            step["revision_before"] == step["revision_after"] == row["revision_id"],
            "Camera path step does not bind its actual submitted geometry/sequence")
        require(prior_finished <= finite(step["applied_seconds"], "pose time") <=
            finite(row["observed_seconds"], "submission time") <= finite(step["finished_seconds"], "pose finish") <=
            finite(record["finished_seconds"], "path finish"), "Camera path timing/order differs from actual submission")
        origin = row["raw_view"]["origin_world_cm"]
        require(len(origin) == 3 and all(math.isclose(finite(a, "actual camera origin"), b, rel_tol=1e-12, abs_tol=1e-4)
            for a,b in zip(origin, pose[:3])), "Camera request origin differs from actual submitted view")
        for key, expected in unreal_camera_basis(*pose[3:]).items():
            actual = row["raw_view"][key]
            require(isinstance(actual, list) and len(actual) == 3 and
                all(math.isclose(finite(a, "actual camera basis"), b, rel_tol=1e-10, abs_tol=CAMERA_BASIS_ABS_TOL)
                    for a,b in zip(actual, expected)), "Camera request rotation differs from actual submitted "+key)
        prior_sequence, prior_finished = step["sequence_after"], step["finished_seconds"]
    changed = {json.dumps(row["view"], sort_keys=True) for row in tagged
        if row["pending_operation"] in ("preparation", "cook") and row["desired_sequence"] > row["accepted_sequence"]}
    require(len(changed) >= 2, "Camera path did not submit two changed views while accepted work was pending")
    require(any(r["path_pose_index"] < 55 and r["publication_count"] > before["counts"]["publications"] for r in tagged) and
        after["counts"]["publications"] > before["counts"]["publications"], "Publication only advanced after movement stopped")


class Checker:
    def __init__(self, root):
        self.root = root.resolve()
        self.evidence = self.root/"evidence/phase-5"
        self.checked = []
        self.oracles = {}

    def hashes(self, base, values, required=()):
        require(isinstance(values, dict) and set(required) <= values.keys(), "Hash record omits required source/evidence")
        for name, expected in values.items():
            expected = expected if isinstance(expected, str) else expected["sha256"]
            require(isinstance(expected, str) and len(expected) == 64 and digest(safe(base, name)) == expected, "Changed source/evidence: "+name)

    def link(self, item):
        path = safe(self.evidence, item["file"])
        require(digest(path) == item["sha256"], "Changed linked evidence: "+item["file"])
        return path

    def path(self, key):
        return safe(self.evidence, self.manifest["paths"][key])

    def core_sources(self):
        return {"CMakeLists.txt"} | {str(p.relative_to(self.root)) for p in (self.root/"core").rglob("*") if p.suffix in (".cpp", ".hpp")}

    def native_sources(self):
        return {str(p.relative_to(self.root)) for p in (self.root/"unreal/PlanetCompilerHost/Source").rglob("*") if p.is_file()}

    def oracle(self, source):
        key = self.v.old.source_identity(source)
        if key not in self.oracles:
            self.oracles[key] = self.v.ViewOracle(source)
        return self.oracles[key]

    def manifest_check(self):
        self.manifest = read(self.evidence/"phase-report.json")
        m = self.manifest
        require(m.get("phase") == 5 and m.get("status") == "verified" and m.get("human_acceptance") == "pending", "Phase five is incomplete or conflates human acceptance")
        require(set(m["limitations"]) >= LIMITS and all(isinstance(m["limitations"][k], str) and m["limitations"][k].strip() for k in LIMITS), "Missing explicit scope/acceptance limits")
        required = {"CMakeLists.txt", "CMakePresets.json", "README.md", "docs/INTENT-PHASE5.md", "docs/VIEW-CONTRACT.md", "docs/TERRAIN-CONTRACT.md",
            "scripts/check-phase5-evidence.py", "scripts/verify_terrain_view.py", "scripts/terrain-view-api-probe.cpp", "scripts/verify_terrain.py",
            "scripts/terrain-api-probe.cpp", "scripts/verify_catchment.py", "scripts/verify_global.py", "scripts/verify_phase1.py",
            "scripts/verify-terrain-view-mcp.py", "scripts/audit-terrain-view-native.py", "scripts/verify-native-tests.py", "scripts/verify-terrain-mcp.py",
            "scripts/build-unreal.sh", "scripts/launch-unreal.sh", "scripts/doctor.py", "scripts/probe-mcp.py", "scripts/unreal_environment.py",
            "docs/RENDER.md", "docs/BUDGET.md", "unreal/PlanetCompilerHost/PlanetCompilerHost.uproject"}
        for directory in ("core", "tests", "unreal/PlanetCompilerHost/Source", "unreal/PlanetCompilerHost/Config"):
            required |= {str(p.relative_to(self.root)) for p in (self.root/directory).rglob("*") if p.is_file() and "__pycache__" not in p.parts}
        required |= {str(p.relative_to(self.root)) for p in self.evidence.rglob("*") if p.is_file() and p.name != "phase-report.json"}
        required |= {f"build/core-{c}/{name}" for c in ("debug", "release") for name in ("planet-core", "libplanet_core.a")}
        required.add("unreal/PlanetCompilerHost/Binaries/Mac/libUnrealEditor-PlanetCompilerHost.dylib")
        self.hashes(self.root, m["sha256"], required)
        self.checked.append("complete source/evidence manifest")
        sys.path.insert(0, str(self.root/"scripts"))
        spec = importlib.util.spec_from_file_location("verify_terrain_view", self.root/"scripts/verify_terrain_view.py")
        self.v = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.v)
        sys.modules["verify_terrain_view"] = self.v
        spec = importlib.util.spec_from_file_location("phase5_native_audit", self.root/"scripts/audit-terrain-view-native.py")
        self.native_module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.native_module)

    def freeze(self):
        folder = self.evidence/"oracle-freeze"
        receipt = read(folder/"receipt.json")
        require(receipt["new_implementation_read"] is False and receipt["compiler_executed"] is False, "Missing independent preimplementation freeze")
        require(receipt["self_test"]["status"] == "pass" and len(receipt["self_test"]["checks"]) >= 14 and all(x is True for x in receipt["self_test"]["checks"].values()), "Frozen oracle self-test incomplete")
        for row in receipt["sources"].values():
            require(digest(safe(folder, row["retained"])) == row["sha256"], "Frozen oracle input changed")
        amendment = read(self.evidence/"oracle-amendment.json")
        require(amendment["frozen_oracle_sha256"] == digest(folder/"verify_terrain_view.py") and amendment["runtime_oracle_sha256"] == digest(self.root/"scripts/verify_terrain_view.py"), "Undisclosed oracle amendment")
        before = {n.name: ast.dump(n, include_attributes=False) for n in ast.parse((folder/"verify_terrain_view.py").read_text()).body if isinstance(n, (ast.FunctionDef, ast.ClassDef))}
        after = {n.name: ast.dump(n, include_attributes=False) for n in ast.parse((self.root/"scripts/verify_terrain_view.py").read_text()).body if isinstance(n, (ast.FunctionDef, ast.ClassDef))}
        names = set(amendment["unchanged_ast_definitions"])
        require({"ViewOracle", "validate_plan", "measure_correspondences", "self_test", "partition", "plan_identity"} <= names, "Oracle amendment does not preserve expected mathematics")
        require(all(before[name] == after[name] for name in names), "Frozen expected mathematics changed")
        require("Native amendment 1" in (self.root/"docs/VIEW-CONTRACT.md").read_text() and (self.evidence/"native-projection-amendment.md").is_file(), "Projection acquisition amendment not retained")
        require("Native amendment 2" in (self.root/"docs/VIEW-CONTRACT.md").read_text(), "Bounded camera path amendment not retained")
        self.checked.append("preimplementation oracle and explicit amendments")

    def view_run(self, configuration):
        folder = safe(self.evidence, self.manifest["paths"]["view_runs"][configuration])
        report = read(folder/"report.json")
        require(report.get("passed") is True and report.get("status") == "pass", "Independent view run failed")
        checks = passing(report, "view "+configuration, 91)
        required = {"plan-"+n for n in PLAN_CASES} | {"detect-"+n for n in DEFECTS} | {
            "identity-principal-metadata-not-geometry", "identity-exact-replay", "hysteresis-equality-retain-release", "public-api-invariants", "retained-run-inputs-stable"}
        defect_names = []
        for row in report["planted_defects"]:
            if isinstance(row, dict):
                require(row["detected"] is True and digest(safe(folder, row["file"])) == row["sha256"], "Missing or changed planted corruption")
                defect_names.append(row["id"])
            else:
                # The later balance-child trap has a named record and a detailed
                # executed check, while the original sixteen use object records.
                require(row == "skipped-balance-child-predicates" and checks["detect-"+row]["detail"]["detected"] is True, "Unrecognized corruption receipt")
                defect_names.append(row)
        require(len(defect_names) == len(set(defect_names)) and required <= checks.keys() and set(defect_names) >= DEFECTS, "Missing independent view trap/fixture")
        self.hashes(folder, report["artifacts"])
        inputs = read(folder/"frozen-inputs.json")
        require(inputs["binary_sha256"] == digest(self.root/f"build/core-{configuration}/planet-core") and
            inputs["oracle_sha256"] == digest(self.root/"scripts/verify_terrain_view.py") and
            inputs["phase4_oracle_sha256"] == digest(self.root/"scripts/verify_terrain.py"), "View run uses stale binary/oracle")
        api = read(folder/"api-build-provenance.json")
        self.hashes(self.root, api["source_hashes"], self.core_sources())
        require(api["library_sha256"] == digest(self.root/f"build/core-{configuration}/libplanet_core.a") and
            api["harness_sha256"] == digest(self.root/"scripts/terrain-view-api-probe.cpp") and
            api["executable_sha256"] == inputs["api_probe_sha256"] == digest(folder/"terrain-view-api-probe"), "View public API provenance changed")
        invariant = read(folder/"api-invariants-stdout.json")
        require(invariant["source_unchanged"] is True and len(invariant["checks"]) >= 48 and all(x is True for x in invariant["checks"].values()), "Actual public API invariants missing")
        projected = 0
        for name in sorted(PLAN_CASES):
            doc = read(folder/(name+"-stdout.json"))
            source = doc["terrain"]["source"]
            oracle = self.oracle(source)
            require((folder/(name+".source")).read_text() == self.v.old.source_text(source), "Saved view source transfer mismatch")
            self.v.validate_plan(doc, source, doc["view"], doc["policy"], oracle=oracle)
            rows = read(folder/(name+"-correspondences.json"))
            expected = self.v.measure_correspondences(doc, oracle, len(rows))
            require(rows == expected, "Saved projected correspondences differ from independently reconstructed geometry")
            projected += sum(r["reason"] == "finite" and r["displacement_px"] is not None for r in rows)
        require(projected == report["summary"]["independent_projected_correspondences"] >= 10000, "Direct projected correspondence coverage disagrees")
        points = 0
        for path in folder.glob("api-*-stdout.jsonl"):
            rows = [parse(line) for line in path.read_text().splitlines()]
            name = path.name[4:-len("-stdout.jsonl")].rsplit("-", 1)[0]
            doc = read(folder/(name+"-stdout.json"))
            for row in rows:
                if row["kind"] != "projection":
                    continue
                expected = self.v.project_point(doc["view"], row["point_m"])
                if expected is None:
                    require(row["pixel"] is None, "API projected an invisible point")
                else:
                    require(isinstance(row["pixel"], list) and len(row["pixel"]) == 2, "Missing API pixel")
                    for a, b in zip(row["pixel"], expected):
                        self.v.near(a, b, "retained API projection", absolute=2e-7, relative=2e-12)
                points += 1
            require(rows[-1]["source_unchanged"] is True, "Public API mutated source")
        require(points == report["summary"]["public_api_projected_points"] >= 2000 and report["summary"]["public_api_invariants"] == len(invariant["checks"]), "API result counts disagree")
        require(report["summary"]["detected_corruptions"] == len(report["planted_defects"]) >= 17, "Planted corruption count differs")
        for name in DEFECTS:
            require((folder/("corrupt-"+name+".json")).is_file(), "Missing planted corrupt output")

    def regressions(self, configuration):
        binary = digest(self.root/f"build/core-{configuration}/planet-core")
        for family, count, corruptions, script in (("terrain",105,22,"verify_terrain.py"), ("region",112,24,"verify_catchment.py"),
                                                 ("global",78,13,"verify_global.py"), ("strip",65,8,"verify_phase1.py")):
            folder = self.evidence/f"regressions/{family}-{configuration}"
            report = read(folder/"report.json")
            require(report["passed"] is True, "Regression failed: "+family)
            passing(report, family, count)
            self.hashes(folder, report.get("artifacts", {}))
            if family == "terrain":
                inputs = read(folder/"frozen-inputs.json")
                require(inputs["binary_sha256"] == binary and inputs["oracle_sha256"] == digest(self.root/"scripts"/script), "Stale terrain regression")
                require(report["summary"]["detected_corruptions"] >= corruptions, "Missing terrain corruptions")
                probes = sum(len(read(p)) for p in folder.glob("*.queries.json"))
                require(probes == report["summary"]["independent_geometric_probes"] >= 10000, "Terrain geometric probe coverage differs")
                api = read(folder/"public-api-build.json")
                require(api["header_sha256"] == digest(self.root/"core/include/planet/terrain.hpp") and api["harness_sha256"] == digest(self.root/"scripts/terrain-api-probe.cpp"), "Terrain API source mismatch")
            else:
                require(report["compiler_sha256"] == binary and report["oracle_sha256"] == digest(self.root/"scripts"/script), "Stale regression compiler/oracle: "+family)
                self.hashes(self.root, report["source_sha256"])
                require(len(report["planted_defects"]) >= corruptions and all(r["detected"] is True for r in report["planted_defects"]), "Missing regression corruptions: "+family)
                for name in report.get("case_files", {}).values():
                    require(safe(folder, name).is_file(), "Missing regression case")
                api = read(folder/"public-api-probe-build.json") if family == "region" else None
            if api:
                require(api["library_sha256"] == digest(self.root/f"build/core-{configuration}/libplanet_core.a") and api["executable_sha256"] == digest(folder/"public-api-probe"), "Stale regression API executable/library")
        self.checked.append(configuration+" eleven portable tests, independent view and four regressions")

    def native(self):
        report = read(self.path("native_tests"))
        native_results(report)
        build = read(self.path("native_build_provenance"))
        require(build["returncode"] == 0 and digest(safe(self.evidence, build["log"])) == build["log_sha256"], "Native build failed or lacks exact log")
        self.hashes(self.root, build["source_sha256"], self.core_sources() | self.native_sources())
        required = {"build/core-release/planet-core", "build/core-release/libplanet_core.a", "unreal/PlanetCompilerHost/Binaries/Mac/libUnrealEditor-PlanetCompilerHost.dylib"}
        self.hashes(self.root, build["artifacts"], required)
        review = read(self.path("native_source_review"))
        require(review["outcome"] == "no_remaining_source_level_blocker_identified" and review["open_findings"] == [] and review["reviewers"], "Native source review incomplete")
        self.hashes(self.root, review["source_sha256"], self.native_sources())
        host = read(self.path("host_live"))
        require(host["status"] == "pass" and host["localhost_only"] is True and host["listener"] == "127.0.0.1:8765" and host["clean_editor_restart"] is True, "Current local native host/restart not verified")
        require(host["native_tests"] == self.manifest["paths"]["native_tests"] and host["native_tests_sha256"] == digest(self.path("native_tests")) and
            host["native_binary_sha256"] == build["artifacts"]["unreal/PlanetCompilerHost/Binaries/Mac/libUnrealEditor-PlanetCompilerHost.dylib"], "Native execution is not bound to current build")
        require(len(host["evidence"]) >= 3, "Missing listener/launch/editor-log evidence")
        for item in host["evidence"]:
            self.link(item)
        self.checked.append("current native build, clean local host and 28 actual tests")

    def live(self):
        folder = self.path("native_run")
        self.live_folder = folder
        run = self.run = read(folder/"report.json")
        require(run["status"] == "pass" and not run["errors"], "Actual live run failed/incomplete")
        passing(run, "live", key="label")
        require(run["script_sha256"] == digest(self.root/"scripts/verify-terrain-view-mcp.py"), "Live harness changed after execution")
        audit = read(self.path("native_audit"))
        require(audit["status"] == "pass" and audit["human_acceptance"] == "pending", "Independent native audit failed")
        passing(audit, "native audit", key="label")
        require(audit["script_sha256"] == digest(self.root/"scripts/audit-terrain-view-native.py") and audit["oracle_sha256"] == digest(self.root/"scripts/verify_terrain_view.py"), "Stale native audit/oracle")
        self.hashes(folder, audit["inputs"], {"report.json", "all-submissions.json", "initial-terrain.json", "source.txt"})
        initial = read(folder/"initial-terrain.json")
        source = initial["source"]
        oracle = self.oracle(source)
        self.v.old.validate_terrain(initial, source, oracle=oracle.geometry)
        require((folder/"source.txt").read_text() == self.v.old.source_text(source), "Native immutable source transfer changed")
        require(run["source_expiry"].get("ok") is False, "Source retention after job expiry unverified")
        all_errors, probes, max_error = None, 0, 0.0
        seen_cases = set()
        for case in run["cases"]:
            require(case["label"] not in seen_cases, "Repeated native case")
            seen_cases.add(case["label"])
            doc = read(safe(folder, case["plan"]))
            self.v.validate_plan(doc, source, doc["view"], doc["policy"], oracle=oracle)
            mesh = doc["terrain"]
            errors = {r["key"]:r["mask_error_m"] for r in mesh["hierarchy"]}
            require(all_errors is None or all_errors == errors, "Native source hierarchy changed")
            all_errors = errors
            upload = read(safe(folder, case["uploaded"]))
            vertices = [[self.v.float32(100*x), self.v.float32(-100*y), self.v.float32(100*z)] for x,y,z in (v["position_m"] for v in mesh["vertices"])]
            require(upload["vertices_cm"] == vertices and upload["triangles"] == mesh["triangles"] and upload["node_ids"] == [v["node_id"] for v in mesh["vertices"]], "Actual upload differs from audited geometry")
            require(upload["revision_id"] == upload["collision_revision_id"] == mesh["revision_id"] and upload["source_id"] == mesh["source_id"], "Uploaded display/collision identity mismatch")
            transform = {"location_cm":[0,0,10000000], "rotation_quat_xyzw":[0,0,0,1], "scale_xyz":[1,1,1]}
            require(upload["inspection_transform"] == transform, "Unsupported live transform")
            surface = self.native_module.live.legacy.UploadedSurface(upload, source["width_m"], source["resolution"])
            records = read(safe(folder, case["probes"]))
            require(len(records) == case["probe_count"] >= 200 and {"domain-boundary", "random-interior"} <= {r["kind"] for r in records}, "Native collision sample missing/unsampled")
            for row in records:
                point = surface.query(*row["point"])["source_local_m"]
                world = [point[0]*100, -point[1]*100, point[2]*100+10000000]
                trace, query = row["trace"], row["query"]
                require(trace["ok"] is True and trace["hit"] is True and query["ok"] is True, "Missing actual trace/query")
                require(trace["revision_id"] == trace["collision_revision_id"] == query["revision_id"] == mesh["revision_id"] and trace["source_id"] == query["source_id"] == mesh["source_id"], "Mixed probe source/revisions")
                require(trace["inspection_transform"] == query["inspection_transform"] == transform, "Mixed probe transforms")
                error = math.dist(trace["world_cm"], world)/100
                require(error <= .02 and math.dist(trace["source_local_m"], point) <= .02 and math.dist(query["source_local_m"], point) <= 1e-6 and math.dist(query["world_cm"], world)/100 <= 1e-6, "Actual probe misses the uploaded surface")
                require(math.isclose(error, row["world_error_m"], abs_tol=1e-12, rel_tol=1e-9), "Reported collision error differs from coordinates")
                max_error = max(max_error, error)
                probes += 1
        require(all_errors is not None and probes == run["actual_probes"] == audit["summary"]["actual_collision_probes"] >= 2000, "Native actual hit count disagrees")
        require(math.isclose(max_error, audit["summary"]["max_collision_error_m"], abs_tol=1e-12, rel_tol=1e-9), "Native audit maximum differs")
        rows = read(folder/"all-submissions.json")
        require(len(rows) == run["submission_count"] == audit["summary"]["actual_submissions"], "Actual submission counts disagree")
        require(len({r["sequence"] for r in rows}) == len(rows) and all(a["sequence"] < b["sequence"] and a["observed_seconds"] <= b["observed_seconds"] for a,b in zip(rows,rows[1:])), "Submission rows repeat or reorder")
        snapshots, snapshot_documents = {}, []
        for item in run["log_snapshots"]:
            path = safe(folder, item["file"])
            require(digest(path) == item["sha256"] and path.stat().st_size <= 8*1024*1024, "Native immutable log snapshot changed/oversized")
            snapshot = read(path)
            snapshot_documents.append((item["file"], snapshot))
            require(len(snapshot["rows"]) <= 256 and type(snapshot["dropped_rows"]) is int and snapshot["dropped_rows"] >= 0, "Native log capacity invalid")
            for row in snapshot["rows"]:
                require(row["sequence"] not in snapshots or snapshots[row["sequence"]] == row, "Live paging changed an existing observation")
                snapshots[row["sequence"]] = row
        require([snapshots[k] for k in sorted(snapshots)] == rows, "All-submissions differs from immutable retrieved snapshots")
        stationary_index = next((i for i, (name, _) in enumerate(snapshot_documents) if Path(name).name == "stationary-submissions.json"), None)
        require(stationary_index is not None and stationary_index > 0, "Missing stationary interval evidence")
        lower = max(r["sequence"] for r in snapshot_documents[stationary_index-1][1]["rows"])
        upper = max(r["sequence"] for r in snapshot_documents[stationary_index][1]["rows"])
        stationary_rows = [r for r in rows if lower <= r["sequence"] <= upper]
        require(len(stationary_rows) >= 2 and len({json.dumps(r["view"], sort_keys=True) for r in stationary_rows}) == 1 and
            len({r["publication_count"] for r in stationary_rows}) == len({r["revision_id"] for r in stationary_rows}) == 1,
            "Stationary actual submissions changed view/geometry or recooked")
        stationary_status = [c["result"] for c in run["calls"] if isinstance(c.get("result"), dict) and
            "observed_sequence" in c["result"] and "counts" in c["result"] and lower <= c["result"]["observed_sequence"] <= upper]
        require(len(stationary_status) >= 2 and len({s["counts"]["starts"] for s in stationary_status}) == 1,
            "Stationary interval started another preparation")
        evaluated = unmet = pending = 0
        maximum_unmet_ms = 0.0
        audits = {r["sequence"]:r for r in audit["submissions"]}
        require(len(audits) == len(rows), "Audit omitted submission rows")
        for row in rows:
            validate_projection(row["raw_view"])
            require(row["pending_operation"] in ("none", "catalog", "preparation", "cook"), "Unknown pending operation")
            require(self.native_module.live.close_values(self.native_module.live.calibrated_view(row),row["view"]), "Native view not calibrated to actual matrix/rect")
            require(row["source_id"] == initial["source_id"] == row["collision_source_id"] and row["revision_id"] == row["collision_revision_id"] and row["collision_enabled"] is True and row["supported_transform"] is True, "Submitted surface identity/transform/collision mismatch")
            expected_revision = self.v.partition_identity(initial["source_id"], row["committed_leaf_keys"])
            require(row["revision_id"] == expected_revision or (row["revision_id"] == initial["revision_id"] and row["committed_leaf_keys"] == [r["key"] for r in initial["leaves"]]), "Submitted keys do not identify submitted geometry")
            maximum_unmet_ms = max(maximum_unmet_ms, finite(row["over_budget_ms"], "observed unmet duration"))
            require(row["over_budget_ms"] >= 0, "Negative unmet duration")
            if row["evaluation"] is None:
                require(audits[row["sequence"]]["evaluation"] == "unavailable", "Audit fabricated readiness")
                continue
            policy = dict(row["policy"], previous_source_id=row["source_id"], previous_leaf_keys=row["committed_leaf_keys"])
            expected = oracle.evaluate(row["committed_leaf_keys"], row["view"], policy, all_errors)
            self.v.compare_record(row["evaluation"], {k:v for k,v in expected.items() if k != "leaves"}, "actual committed readiness")
            self.v.validate_evaluation(audits[row["sequence"]]["expected"], expected)
            evaluated += 1
            unmet += not expected["within_budget"]
            pending += row["pending_operation"] in ("preparation", "cook")
        require(evaluated == audit["summary"]["evaluated_submissions"] >= 100 and pending > 0 and unmet == audit["summary"]["unmet_submissions"] > 0, "Missing actual evaluated/pending/unmet views")
        rapid_camera_path(folder, run, rows, audit["inputs"])
        for call in run["calls"]:
            result = call.get("result")
            if isinstance(result, dict) and "queue" in result:
                q = result["queue"]
                require(all(type(q[k]) in (int,float) and q[k] in (0,1) for k in ("preparation","cook","desired")) and q["preparation"]+q["cook"] <= 1, "Controller queue exceeded its bounded slots")
        final = run["final_tracking"]
        require(final["state"] == "stopped" and final["ready"] is False and final["revision_id"] == final["collision_revision_id"], "Final stop failed to retain complete geometry")
        require(final["counts"]["publications"] == audit["summary"]["publications"] >= 10 and max(r["publication_count"] for r in rows) >= 10, "Fewer than ten observed publications")
        require(run["final_display"]["world_package_dirty"] is False, "Live run dirtied scene")
        observations = self.manifest["observations"]
        require(math.isclose(observations["max_observed_unmet_ms"], maximum_unmet_ms, rel_tol=1e-9, abs_tol=1e-9), "Unmet-duration observation is not the retained maximum")
        require(observations["timing_scope"] and observations["collision_gate_m"] == .02, "Missing timing/gate scope")
        self.checked.append(f"{evaluated} actual evaluated submissions, {probes} collision hits and bounded publication progress")

    def reviews(self):
        run, folder = self.run, self.live_folder
        controls = read(self.path("ui_controls"))
        require(controls["status"] == "pass" and controls["mechanism"] == "actual_slate_ui", "Actual native UI controls not exercised")
        checks = passing(controls, "UI controls")
        require({"start_following", "stop_following"} <= checks.keys(), "Actual Start/Stop controls missing")
        for key in ("start_following", "stop_following"):
            require(checks[key]["evidence"], "Control action has no retained interaction evidence")
            for item in checks[key]["evidence"]:
                self.link(item)
        start, stop = checks["start_following"]["after"], checks["stop_following"]["after"]
        require(start["state"] in ("catalog","following","preparing","cooking") and stop["state"] == "stopped" and stop["ready"] is False, "Control states do not show actual Start then Stop")
        require(start["tracking_id"] == stop["tracking_id"] and stop["revision_id"] == stop["collision_revision_id"], "Controls affected inconsistent sessions/surfaces")
        require(controls["final_state"]["world_package_dirty"] is False and controls["temporary_observer_removed"] is True, "UI review leaves dirty scene or temporary observer")
        review = read(self.path("ui_review"))
        require(review["status"] == "pass" and review["human_acceptance"] == "pending" and review["reviewers"], "Independent original-pixel review missing")
        passing(review, "pixel review", key="label")
        require(any(r.get("independent_of_native_implementation") is True for r in review["reviewers"]), "Pixel reviewer authored native implementation")
        captures = {r["file"]:r for r in run["captures"]}
        require(len(captures) == len(run["captures"]) >= 15, "Insufficient/repeated capture coverage")
        reviewed = {r["file"]:r for r in review["captures"]}
        require(len(reviewed) == len(review["captures"]) and reviewed.keys() == captures.keys(), "Not every delivered image was reviewed")
        for name, capture in captures.items():
            path = safe(folder, name)
            width, height = png_size(path)
            row = reviewed[name]
            require(digest(path) == capture["sha256"] == row["sha256"] and [width,height] == [row["width"],row["height"]] and min(width,height) >= 64, "Reviewer saw different/resized/incomplete pixels")
            require(row["passed"] is True and row["original_pixels_reviewed"] is True and row["observations"].strip(), "Image has no explicit original-pixel review")
        ordered = [r for r in run["captures"] if Path(r["file"]).name.startswith("motion-")]
        require(len(ordered) == 12 and all(a["captured_seconds"] < b["captured_seconds"] for a,b in zip(ordered,ordered[1:])), "Missing/reordered exhaustive motion sequence")
        require(read(self.path("native_audit"))["summary"]["motion_frames"] == len(ordered), "Native audit motion count differs")
        motion = review["motion"]
        require(motion["kind"] == "exhaustive_bounded_sequence" and motion["frame_files"] == [r["file"] for r in ordered] and motion["order_reviewed"] is True, "Motion review did not inspect every frame in order")
        require(all(isinstance(motion[k], str) and motion[k].strip() for k in ("popping_observation","readiness_lag_observation","limitations")), "Motion review omits popping/readiness limits")
        require(any("pending" in name for name in captures) and any("settled" in name for name in captures) and "00-far.png" in captures, "Missing before/pending/after and far views")
        self.checked.append("actual Start/Stop, every original PNG and all twelve ordered motion frames")

    def execute(self):
        self.manifest_check()
        self.freeze()
        for configuration in ("debug", "release"):
            portable_xml(safe(self.evidence, self.manifest["paths"]["portable_tests"][configuration]))
            self.view_run(configuration)
            self.regressions(configuration)
        self.native()
        self.live()
        self.reviews()
        return {"status":"pass", "phase":5, "checked":self.checked, "human_acceptance":"pending"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    try:
        result = Checker(args.root).execute()
    except (AssertionError, AttributeError, KeyError, OverflowError, TypeError, ValueError, OSError, ET.ParseError) as error:
        print(json.dumps({"status":"fail", "phase":5, "error":type(error).__name__+": "+str(error), "human_acceptance":"pending"}))
        return 1
    print(json.dumps(result))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
