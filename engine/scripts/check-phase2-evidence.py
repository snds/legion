#!/usr/bin/env python3
"""Verify recorded phase-two evidence and its exact source/artifact hashes.

This is an integrity check of saved executions, not a replacement for running
the compiler, native tests, live MCP workflow or visual inspection.
"""
import hashlib
import importlib.util
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-2"
spec = importlib.util.spec_from_file_location("native_verification", ROOT / "scripts/verify-native-tests.py")
native_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(native_module)


def read(name):
    return json.loads((EVIDENCE / name).read_text())


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    manifest = read("phase-report.json")
    require(manifest["status"] == "verified", "Phase-two record is not verified")
    require(manifest["human_acceptance"] == "pending", "Human acceptance must remain separate")
    for name, expected in manifest["sha256"].items():
        require(sha256(ROOT / name) == expected, "Recorded evidence is stale or changed: " + name)

    required_checks = {"mixed_history", "static_history", "rigid_history", "repeat", "changed_seed",
                       "coupled_mechanisms", "zero_motion", "own_pole_1", "own_pole_2",
                       "tracer_spatial_convergence", "tracer_temporal_convergence"}
    for configuration in ("debug", "release"):
        suite = ET.parse(EVIDENCE / f"core-{configuration}.xml").getroot()
        require(int(suite.get("tests", 0)) == 5 and int(suite.get("failures", 0)) == 0
                and int(suite.get("errors", 0)) == 0 and int(suite.get("skipped", 0)) == 0
                and int(suite.get("disabled", 0)) == 0, "Core suite did not pass: " + configuration)
        cases = suite.findall("testcase")
        require(len(cases) == 5 and {case.get("name") for case in cases}
                == {"core-api", "history-api", "global-api", "global-cli", "core-cli"}
                and all(case.get("status") == "run" and not any(case.find(tag) is not None
                        for tag in ("skipped", "failure", "error")) for case in cases), "Core testcase coverage is incomplete")
        folder = EVIDENCE / f"independent-{configuration}"
        report = read(f"independent-{configuration}/report.json")
        require(report["passed"] and all(row["passed"] for row in report["checks"]), "Independent check failed")
        require(required_checks.issubset({row["id"] for row in report["checks"]}), "Independent coverage is incomplete")
        require(report["summary"]["total"] == len(report["checks"]) and report["summary"]["failed"] == 0,
                "Independent summary disagrees with individual checks")
        require(report["oracle_sha256"] == sha256(ROOT / "scripts/verify_global.py"), "Independent oracle changed")
        for name, expected in report["source_sha256"].items():
            require(sha256(ROOT / name) == expected, "Independent evidence has stale source: " + name)
        defects = report["planted_defects"]
        require(len(defects) >= 13 and all(row["detected"] for row in defects), "Planted defects were not all detected")
        for row in defects:
            require(sha256(folder / row["corrupted_output"]) == row["corrupted_output_sha256"],
                    "Planted evidence bytes changed: " + row["id"])
        regression = read(f"strip-regression-{configuration}/report.json")
        require(regression["passed"] and len(regression["checks"]) == 65
                and all(row["passed"] for row in regression["checks"]), "Strip regression failed")

    native = read("native-tests.json")
    require(native["status"] == "pass", "Native run failed")
    results = native["results"]
    require(results["passed"] == results["total"] == len(native_module.EXPECTED_TESTS) and results["failed"] == 0
            and len(results["tests"]) == len(native_module.EXPECTED_TESTS)
            and {row["name"] for row in results["tests"]} == native_module.EXPECTED_TESTS
            and all(row["state"] == "Success" for row in results["tests"]), "Native suite incomplete")
    live = read("mcp-global.json")
    require(live["status"] == "pass" and all(row["passed"] for row in live["checks"]), "Live global workflow failed")
    require({row["recipe"] for row in live["cases"]} == {"static", "rigid", "mixed"}, "Missing live global recipes")
    for row in live["cases"]:
        require(sha256(EVIDENCE / ("unreal-" + row["recipe"] + ".json")) == row["sha256"], "Live history changed")
    capture_names = {"globe-plate-initial.png", "globe-plate-middle.png", "globe-plate-final.png",
                     "globe-age-final.png", "globe-thickness-final.png", "globe-thickness-opposite.png"}
    require(capture_names.issubset({row["file"] for row in live["captures"]}), "Native views or data modes missing")
    for row in live["captures"]:
        path = EVIDENCE / row["file"]
        require(sha256(path) == row["sha256"] and path.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"),
                "Native capture changed: " + row["file"])
    strip_live = read("mcp-strip-regression.json")
    require(strip_live["status"] == "pass" and len(strip_live["cases"]) == 5
            and all(row["passed"] for row in strip_live["checks"]), "Live strip regression failed")
    require(read("host-live.json")["localhost_only"], "Host is not restricted to localhost")
    review = read("ui-review.json")
    require(review["human_acceptance"] == "pending" and len(review["checks"]) >= 7
            and all(row["passed"] for row in review["checks"]),
            "Native inspection is incomplete")
    controls = read("ui-playback-review.json")
    require(controls["status"] == "pass" and len(controls["checks"]) == 8
            and all(row["passed"] for row in controls["checks"]), "Live native controls failed")
    require(controls["playing"]["playback"] and controls["advanced"]["revision"] > controls["playing"]["revision"]
            and not controls["advanced"]["actor_tick_registered"]
            and controls["advanced"]["editor_ticker_registered"]
            and not controls["stopped"]["playback"]
            and controls["reset"]["snapshot_index"] == 0
            and controls["stable_after_reset"]["revision"] == controls["reset"]["revision"]
            and controls["age_selected"]["mode"] == "age"
            and controls["thickness_selected"]["mode"] == "thickness",
            "Recorded native control states do not substantiate the review")
    print("Phase-two source, numerical checks, native executions and inspected captures match the saved record. Human acceptance remains pending.")


if __name__ == "__main__":
    main()
