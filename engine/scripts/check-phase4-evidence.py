#!/usr/bin/env python3
"""Audit the retained phase-four execution and provenance record.

This checks saved evidence, not current editor state or human visual acceptance.
"""
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-4"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text(), parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))


def passing(report, label):
    rows = report.get("checks", [])
    require(rows and all(row.get("passed") is True for row in rows), label + ": missing/failed checks")


def main():
    manifest = read(EVIDENCE / "phase-report.json")
    require(manifest["phase"] == 4 and manifest["status"] == "verified", "Phase four has not passed")
    require(manifest["human_acceptance"] == "pending", "Human acceptance must stay separate")
    required = {"CMakeLists.txt", "CMakePresets.json", "README.md", "docs/INTENT-PHASE4.md",
                "docs/TERRAIN-CONTRACT.md", "scripts/check-phase4-evidence.py", "scripts/verify_terrain.py", "scripts/terrain-api-probe.cpp",
                "scripts/verify-terrain-mcp.py", "scripts/verify-native-tests.py", "scripts/probe-mcp.py",
                "scripts/verify_catchment.py", "scripts/verify_global.py", "scripts/verify_phase1.py",
                "scripts/doctor.py", "scripts/build-unreal.sh", "scripts/launch-unreal.sh",
                "scripts/unreal_environment.py", "docs/RENDER.md", "docs/BUDGET.md",
                "unreal/PlanetCompilerHost/README.md", "unreal/PlanetCompilerHost/PlanetCompilerHost.uproject"}
    for directory in ("core", "tests", "unreal/PlanetCompilerHost/Source", "unreal/PlanetCompilerHost/Config"):
        required.update(str(path.relative_to(ROOT)) for path in (ROOT / directory).rglob("*") if path.is_file())
    required.update(str(path.relative_to(ROOT)) for path in EVIDENCE.rglob("*")
                    if path.is_file() and path.name != "phase-report.json")
    require(required <= manifest["sha256"].keys(), "Manifest omits source or retained evidence")
    for filename, expected in manifest["sha256"].items():
        require(digest(ROOT / filename) == expected, "Changed source/evidence: " + filename)

    frozen = read(EVIDENCE / "oracle-freeze/receipt.json")
    require(frozen["new_implementation_read"] is False and frozen["self_test"]["status"] == "pass",
            "Independent preimplementation oracle receipt is missing")
    require(digest(EVIDENCE / "oracle-freeze/verify_terrain.py") == frozen["oracle_sha256"], "Frozen oracle changed")
    require(digest(EVIDENCE / "oracle-freeze/TERRAIN-CONTRACT.md") == frozen["contract_sha256"], "Frozen contract changed")
    coverage = read(EVIDENCE / "mandatory-coverage.json")

    test_names = {"core-api", "history-api", "global-api", "global-cli", "core-cli", "catchment-api",
                  "catchment-cli", "terrain-api", "terrain-cli"}
    for configuration in ("debug", "release"):
        suite = ET.parse(EVIDENCE / f"core-{configuration}.xml").getroot()
        tests = list(suite.iter("testcase"))
        require(all(int(suite.attrib.get(key, "0")) == 0 for key in ("failures", "errors", "skipped", "disabled")),
                configuration + ": portable suite reports incomplete execution")
        require({test.attrib["name"] for test in tests} == test_names and len(tests) == len(test_names),
                configuration + ": portable suite coverage changed")
        require(all(test.attrib.get("status") == "run" and test.find("failure") is None and test.find("skipped") is None and test.find("error") is None
                    for test in tests), configuration + ": portable test failed/skipped")
        directory = EVIDENCE / ("independent-" + configuration)
        report = read(directory / "report.json")
        require(report["passed"] and report["status"] == "pass", configuration + ": independent terrain failed")
        passing(report, "Independent terrain " + configuration)
        summary = report["summary"]
        require(summary["total"] == summary["passed"] == len(report["checks"]) >= coverage["expected_total"]
                and summary["failed"] == 0 and summary["detected_corruptions"] >= 22
                and summary["independent_geometric_probes"] >= 10000,
                configuration + ": incomplete independent geometry/corruption coverage")
        require(len({row["id"] for row in report["checks"]}) == len(report["checks"]), "Repeated independent check IDs")
        by_id = {row["id"]: row for row in report["checks"]}
        require(set(coverage["required_check_ids"]) <= by_id.keys(), "Missing required independent coverage")
        for filename, expected in report["artifacts"].items():
            require(digest(directory / filename) == expected, "Changed independent run artifact: " + filename)
        inputs = read(directory / "frozen-inputs.json")
        require(inputs["oracle_sha256"] == digest(ROOT / "scripts/verify_terrain.py"), "Independent run uses stale oracle")
        require(inputs["binary_sha256"] == digest(ROOT / f"build/core-{configuration}/planet-core"),
                configuration + ": retained execution does not name the current binary")
        api = read(directory / "public-api-build.json")
        require(api["header_sha256"] == digest(ROOT / "core/include/planet/terrain.hpp")
                and api["harness_sha256"] == digest(ROOT / "scripts/terrain-api-probe.cpp")
                and api["executable_sha256"] == digest(directory / "public-api-probe")
                and api["library_sha256"] == digest(ROOT / f"build/core-{configuration}/libplanet_core.a"),
                "Public API probe provenance mismatch")
        query_checks = [row["detail"] for row in report["checks"] if row["id"].endswith("-actual-public-queries")]
        require(sum(row["actual_public_source_queries"] for row in query_checks) >= coverage["minimum_actual_public_source_queries"]
                and sum(row["actual_public_emitted_queries"] for row in query_checks) >= coverage["minimum_actual_public_emitted_queries"]
                and all(row["non_grid_node_points"] >= 80 and row["strictly_interior_points"] >= 80 for row in query_checks),
                "Public API query coverage is not stratified or sufficient")
        invariants = by_id["public-api-actual-overlay-and-immutability"]["detail"]
        require(invariants["overlay_error_m"] == 1.5 and len(invariants["checks"]) >= 21
                and all(invariants["checks"].values()), "Public API invariants failed")
        for family, minimum, defects in (("regional", 112, 24), ("global", 78, 13), ("strip", 65, 8)):
            regression = read(EVIDENCE / f"{family}-{configuration}/report.json")
            verifier = {"regional": "verify_catchment.py", "global": "verify_global.py", "strip": "verify_phase1.py"}[family]
            require(regression["compiler_sha256"] == inputs["binary_sha256"]
                    and regression["oracle_sha256"] == digest(ROOT / "scripts" / verifier),
                    family + ": regression used a different compiler or oracle")
            for filename, expected in regression["source_sha256"].items():
                require(digest(ROOT / filename) == expected, family + ": regression source changed: " + filename)
            require(regression["passed"], family + ": prior model regression failed")
            passing(regression, family)
            require(len(regression["checks"]) >= minimum and len(regression["planted_defects"]) >= defects
                    and all(row["detected"] for row in regression["planted_defects"]), family + ": incomplete regression coverage")

    native = read(EVIDENCE / "native-tests.json")
    require(native["status"] == "pass", "Native test execution failed")
    loader = importlib.util.spec_from_file_location("native_tests", ROOT / "scripts/verify-native-tests.py")
    module = importlib.util.module_from_spec(loader)
    loader.loader.exec_module(module)
    results = native["results"]
    require(results["passed"] == results["total"] == len(module.EXPECTED_TESTS) and results["failed"] == 0,
            "Native tests incomplete")
    require({row["name"] for row in results["tests"]} == module.EXPECTED_TESTS
            and all(row["state"] == "Success" for row in results["tests"]), "Native tests missing or skipped")
    require(any("Terrain" in name for name in module.EXPECTED_TESTS), "No terrain native tests")
    source_review = read(EVIDENCE / "native-source-review.json")
    require(source_review["outcome"] == "no_remaining_source_level_blocker_identified"
            and not source_review["open_findings"], "Native source review has an unresolved blocker")
    for filename, expected in source_review["source_sha256"].items():
        require(digest(ROOT / filename) == expected, "Native source changed after independent review: " + filename)

    live_folder = EVIDENCE / manifest["native_run"]
    live = read(live_folder / "report.json")
    require(live["status"] == "pass" and not live["failures"], "Live terrain execution failed")
    passing(live, "Live terrain")
    require(live["probe_script_sha256"] == digest(ROOT / "scripts/verify-terrain-mcp.py"), "Live probe source changed")
    require(live["probe_count"] >= 10000 and live["distinct_probe_count"] >= 10000
            and live["collision_error_m"]["max"] <= .02, "Real collision coverage/error gate failed")
    probes, distinct = 0, set()
    selections, snapshots = set(), set()
    for case in live["cases"]:
        selections.add(case["request"]["selection"])
        snapshots.add(case["request"]["snapshotIndex"])
        for item in (case["output"], case["uploaded"]):
            require(digest(live_folder / item["file"]) == item["sha256"], "Live buffer/output artifact changed")
        records = read(live_folder / case["probe_file"])
        require(len(records) == case["probe_count"] and records, "Native case omitted probes")
        for row in records:
            probes += 1
            distinct.add((case["source_id"], case["revision_id"], row["east_m"], row["north_m"]))
            trace, query = row["trace"], row["query"]
            require(trace["ok"] and trace["hit"] and query["ok"], "A real collision/query failed")
            require(trace["collision_revision_id"] == trace["revision_id"] == query["revision_id"] == case["revision_id"],
                    "Recorded probe has mixed revisions")
            require(trace["source_id"] == query["source_id"] == case["source_id"], "Recorded probe has mixed sources")
            reference = row["reference"]["source_local_m"]
            world = [100*reference[0], -100*reference[1], 100*reference[2]+10000000]
            measured = {"trace_error_m": math.dist(trace["source_local_m"], reference),
                        "query_error_m": math.dist(query["source_local_m"], reference),
                        "world_error_m": math.dist(trace["world_cm"], world)/100,
                        "query_world_error_m": math.dist(query["world_cm"], world)/100}
            require(all(math.isclose(row[key], value, rel_tol=1e-12, abs_tol=1e-14)
                        for key, value in measured.items()), "Saved error differs from actual retained coordinates")
            require(row["trace_error_m"] <= .02 and row["query_error_m"] <= 1e-6, "Recorded native height mismatch")
            require(row["world_error_m"] <= .02 and row["query_world_error_m"] <= 1e-6
                    and trace["inspection_transform"] == query["inspection_transform"]
                    == {"location_cm": [0, 0, 10000000], "rotation_quat_xyzw": [0, 0, 0, 1], "scale_xyz": [1, 1, 1]},
                    "World-space collision and display transforms disagree")
    require(probes == live["probe_count"] and len(distinct) == live["distinct_probe_count"], "Probe counts disagree")
    require({"coarse", "mixed", "finest", "error"} <= selections and len(snapshots) >= 3,
            "Native selection/snapshot coverage incomplete")

    review = read(EVIDENCE / "ui-review.json")
    require(review["status"] == "pass" and review["human_acceptance"] == "pending" and review["reviewers"],
            "Independent native pixel review missing")
    passing(review, "Native pixel review")
    require(len(review["captures"]) >= 10 and review["retained_limitations"], "Native visual coverage/limits missing")
    captured = {row["file"]: row["sha256"] for row in live["captures"]}
    require({row["file"] for row in review["captures"]} == captured.keys(), "Not every final capture was reviewed")
    for row in review["captures"]:
        require(row["passed"] and captured.get(row["file"]) == row["sha256"]
                and digest(live_folder / row["file"]) == row["sha256"], "Reviewed different or failed image bytes")
    controls = read(EVIDENCE / "ui-controls.json")
    require(controls["status"] == "pass", "Actual native controls not verified")
    passing(controls, "Native controls")
    for filename in ("native-source-review.md", "independent-review.md", "README.md", "native-build.log", "host-live.json"):
        require((EVIDENCE / filename).is_file(), "Missing final evidence: " + filename)
    host = read(EVIDENCE / "host-live.json")
    require(host["status"] == "pass" and host["localhost_only"] and host["listener"] == "127.0.0.1:8765",
            "Local native host not verified")
    print("Phase-four source, independent geometry, native collision probes and inspected captures match the saved evidence. Human acceptance remains pending.")


if __name__ == "__main__":
    main()
