#!/usr/bin/env python3
"""Check saved phase-three executions, coverage and exact artifact provenance.

This does not replace executing the model, testing the live native host or
inspecting its captures. Human visual acceptance remains a separate decision.
"""
import hashlib
import importlib.util
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-3"
CAPTURE_NAMES = {
    "region-lake-spill-initial.png", "region-lake-spill-middle.png", "region-lake-spill-final.png", "region-lake-spill-close.png",
    "region-mountain-coast-initial.png", "region-mountain-coast-middle.png", "region-mountain-coast-final.png",
    "region-mountain-coast-drainage.png", "region-mountain-coast-sediment.png",
    "region-mountain-coast-top.png", "region-mountain-coast-opposite.png",
}
spec = importlib.util.spec_from_file_location("native_verification", ROOT / "scripts/verify-native-tests.py")
native = importlib.util.module_from_spec(spec)
spec.loader.exec_module(native)


def read(name):
    return json.loads((EVIDENCE / name).read_text())


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def passing_checks(report, label):
    checks = report.get("checks", [])
    require(bool(checks) and all(row["passed"] for row in checks), label + ": failed or missing checks")


def manifest_coverage(manifest):
    required = {"README.md", "CMakeLists.txt", "CMakePresets.json",
                "scripts/verify_catchment.py", "scripts/verify_global.py", "scripts/verify_phase1.py",
                "scripts/verify-region-mcp.py", "scripts/verify-global-mcp.py", "scripts/verify-mcp-compiler.py",
                "scripts/verify-native-tests.py", "scripts/check-phase3-evidence.py", "scripts/probe-mcp.py",
                "scripts/doctor.py", "scripts/build-unreal.sh", "scripts/launch-unreal.sh",
                "docs/REGION-MODEL.md", "docs/REGION-CONTRACT.md", "docs/RENDER.md", "docs/INTENT-PHASE3.md",
                "unreal/PlanetCompilerHost/PlanetCompilerHost.uproject"}
    for directory in ("core", "tests", "unreal/PlanetCompilerHost/Source", "unreal/PlanetCompilerHost/Config"):
        required.update(str(path.relative_to(ROOT)) for path in (ROOT / directory).rglob("*") if path.is_file())
    required_evidence = {"README.md", "review.md", "independent-review.md", "native-source-review.md",
                         "native-build.log", "native-load-review.log", "native-tests.json",
                         "before-focus-fix-native-build.log", "before-focus-fix-native-tests.json",
                         "native-tests-initial-16-of-17.json", "mcp-region.json", "mcp-global-regression.json",
                         "mcp-strip-regression.json", "host-live.json", "ui-review.json", "ui-playback-review.json",
                         "editor-details.png", "editor-details.txt", "mandatory-coverage.json",
                         "initial-observed-diagnostics.json", "preserved-debug-record.json",
                         "initial-view-targeting-failure/mcp-region.json", "prior-debug-104-of-106/report.json"}
    required_evidence.update(CAPTURE_NAMES)
    required_evidence.update("initial-view-targeting-failure/" + name for name in CAPTURE_NAMES)
    for filename in required_evidence:
        require((EVIDENCE / filename).is_file(), "Missing phase-three evidence: " + filename)
    # Every retained artifact is part of the record, including original failures and
    # the saved public-API harness binaries. The manifest cannot hash itself.
    required.update(str(path.relative_to(ROOT)) for path in EVIDENCE.rglob("*")
                    if path.is_file() and path != EVIDENCE / "phase-report.json")
    missing = required - manifest["sha256"].keys()
    require(not missing, "Manifest omits source or evidence: " + ", ".join(sorted(missing)))


def public_api_provenance(directory):
    build = json.loads((directory / "public-api-probe-build.json").read_text())
    for kind in ("source", "executable"):
        require(digest(directory / build[kind]) == build[kind + "_sha256"],
                "Saved public-API probe " + kind + " disagrees with build provenance")
    require(build["compile_command"] and len(build["library_sha256"]) == 64,
            "Public-API probe build provenance is incomplete")
    # The library lived in the transient build tree. Its recorded hash identifies
    # that execution; no independently retained library or reproducible build is claimed.


def independent(configuration, prefix, minimum_checks, minimum_defects, oracle):
    directory = EVIDENCE / f"{prefix}-{configuration}"
    report = json.loads((directory / "report.json").read_text())
    require(report["passed"], prefix + ": run failed")
    passing_checks(report, prefix)
    require(len(report["checks"]) >= minimum_checks, prefix + ": incomplete coverage")
    require(len({row["id"] for row in report["checks"]}) == len(report["checks"]), prefix + ": repeated check IDs")
    require(report["summary"]["total"] == report["summary"]["passed"] == len(report["checks"])
            and report["summary"]["failed"] == 0,
            prefix + ": summary disagrees with individual results")
    require(report["oracle_sha256"] == digest(ROOT / oracle), prefix + ": oracle changed")
    for filename, expected in report["source_sha256"].items():
        require(digest(ROOT / filename) == expected, prefix + ": stale source " + filename)
    defects = report["planted_defects"]
    require(len(defects) >= minimum_defects and all(row["detected"] for row in defects),
            prefix + ": undetected or missing planted defects")
    for row in defects:
        require(digest(directory / row["corrupted_output"]) == row["corrupted_output_sha256"],
                prefix + ": changed planted artifact " + row["id"])
    for filename, artifact in report.get("artifacts", {}).items():
        path = directory / filename
        require(path.stat().st_size == artifact["bytes"] and digest(path) == artifact["sha256"],
                prefix + ": changed execution artifact " + filename)
    if prefix == "independent":
        public_api_provenance(directory)
    return report


def main():
    manifest = read("phase-report.json")
    require(manifest["phase"] == 3 and manifest["status"] == "verified", "Phase three is not verified")
    require(manifest["human_acceptance"] == "pending", "Human acceptance must remain separate")
    manifest_coverage(manifest)
    for filename, expected in manifest["sha256"].items():
        require(digest(ROOT / filename) == expected, "Source or evidence changed: " + filename)

    for configuration in ("debug", "release"):
        suite = ET.parse(EVIDENCE / f"core-{configuration}.xml").getroot()
        expected_names = {"core-api", "history-api", "global-api", "global-cli", "core-cli", "catchment-api", "catchment-cli"}
        cases = suite.findall("testcase")
        require(int(suite.get("tests", 0)) == len(expected_names)
                and all(int(suite.get(key, 0)) == 0 for key in ("failures", "errors", "skipped", "disabled"))
                and len(cases) == len(expected_names) and {row.get("name") for row in cases} == expected_names
                and all(row.get("status") == "run" and not any(row.find(tag) is not None
                        for tag in ("skipped", "failure", "error")) for row in cases),
                "Portable tests incomplete: " + configuration)
        region = independent(configuration, "independent", 112, 24, "scripts/verify_catchment.py")
        required_coverage = read("mandatory-coverage.json")
        require(len(set(required_coverage["required_check_ids"])) == 112
                and set(required_coverage["required_check_ids"]).issubset({row["id"] for row in region["checks"]})
                and required_coverage["expected_total"] == 112, "Independent mandatory coverage is incomplete")
        for category in ("compile-", "forcing-", "frozen-water-", "prefix-", "refinement-", "identity-", "plant-", "invalid-"):
            require(any(row["id"].startswith(category) for row in region["checks"]), "Missing regional coverage: " + category)
        required_region_checks = {"compile-maximum-records", "compile-early-epoch", "identity-full-parent-not-prefix",
            "query-reference-triangles", "dry-no-erosion", "lake-deposit-displacement", "refinement-continuum-lake-volume",
            "refinement-morphology-time", "api-water-port-paths", "api-solid-port-partition", "api-zero-runoff-limit",
            "api-lake-port-displacement", "api-finite-inventory-exhaustion", "api-analytic-incision",
            "api-piecewise-hypsometry", "api-authoritative-surface-queries", "unsupported-closed-lake-overtop"}
        require(required_region_checks.issubset({row["id"] for row in region["checks"]}), "Missing scientific or interface coverage")
        global_report = independent(configuration, "global-regression", 78, 13, "scripts/verify_global.py")
        strip_report = independent(configuration, "strip-regression", 65, 8, "scripts/verify_phase1.py")
        require(region["compiler_sha256"] == global_report["compiler_sha256"] == strip_report["compiler_sha256"],
                "Regional/global/strip checks used different compiler bytes: " + configuration)

    tests = read("native-tests.json")
    result = tests["results"]
    require(tests["status"] == "pass" and result["passed"] == result["total"] == len(native.EXPECTED_TESTS)
            and result["failed"] == 0 and len(result["tests"]) == len(native.EXPECTED_TESTS)
            and {row["name"] for row in result["tests"]} == native.EXPECTED_TESTS
            and all(row["state"] == "Success" for row in result["tests"]), "Native suite failed or incomplete")

    live = read("mcp-region.json")
    require(live["status"] == "pass", "Live regional integration failed")
    passing_checks(live, "Live regional integration")
    require({row["case"] for row in live["cases"]} == {"plane", "closed-basin", "lake-spill", "mountain-coast"},
            "Missing live regional cases")
    for row in live["cases"]:
        require(digest(EVIDENCE / row["file"]) == row["sha256"], "Live regional bytes changed")
    require(len(live["queries"]) >= 90 and any(row["request"]["resolution"] == 64 and row["request"]["steps"] == 8
            for row in live["cases"]), "Native queries do not cover all cases, epochs and the largest grid")
    require(CAPTURE_NAMES.issubset({row["file"] for row in live["captures"]}), "Missing native views or modes")
    for row in live["captures"]:
        path = EVIDENCE / row["file"]
        require(digest(path) == row["sha256"] and path.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"),
                "Native capture changed: " + row["file"])
    for filename, count in (("mcp-global-regression.json", 3), ("mcp-strip-regression.json", 5)):
        regression = read(filename)
        require(regression["status"] == "pass" and len(regression["cases"]) == count, "Live regression failed: " + filename)
        passing_checks(regression, filename)
        for row in regression["cases"]:
            case_name = row["recipe"] if "recipe" in row else row["scenario"]
            saved = "unreal-" + case_name + ".json"
            require(digest(EVIDENCE / saved) == row["sha256"], "Live regression bytes changed: " + saved)
    original_views = read("initial-view-targeting-failure/mcp-region.json")
    require(CAPTURE_NAMES.issubset({row["file"] for row in original_views["captures"]}), "Original failed views are incomplete")
    for row in original_views["captures"]:
        require(digest(EVIDENCE / "initial-view-targeting-failure" / row["file"]) == row["sha256"],
                "Original failed view changed: " + row["file"])
    host = read("host-live.json")
    require(host["status"] == "pass" and host["localhost_only"] and host["listener"] == "127.0.0.1:8765"
            and "127.0.0.1:8765" in host["listener_observation"]
            and host["loaded_host_evidence"] == "native-load-review.log", "Host runtime evidence is incomplete")
    review = read("ui-review.json")
    require(review["status"] == "pass" and review["human_acceptance"] == "pending" and len(review["checks"]) >= 7
            and review["reviewers"] and review["retained_limitations"], "Native inspection incomplete")
    passing_checks(review, "Native inspection")
    require(CAPTURE_NAMES.issubset({row["file"] for row in review["captures"]}), "Visual review omits required captures")
    for row in review["captures"]:
        require(row["passed"] and digest(EVIDENCE / row["file"]) == row["sha256"],
                "Visual review failed or inspected different image bytes: " + row["file"])
    controls = read("ui-playback-review.json")
    require(controls["status"] == "pass", "Live native controls failed")
    passing_checks(controls, "Live native controls")
    require(controls["playing"]["playback"] and controls["advanced"]["revision"] > controls["playing"]["revision"]
            and not controls["advanced"]["actor_tick_registered"] and controls["advanced"]["editor_ticker_registered"]
            and not controls["stopped"]["playback"] and controls["reset"]["snapshot_index"] == 0
            and controls["stable_after_reset"]["revision"] == controls["reset"]["revision"]
            and controls["drainage_selected"]["mode"] == "drainage"
            and controls["sediment_selected"]["mode"] == "sediment", "Native control states contradict recorded review")
    states = [controls[key] for key in ("playing", "advanced", "stopped", "reset", "stable_after_reset",
                                      "drainage_selected", "sediment_selected")]
    require(len({row["display_id"] for row in states}) == 1 and all(not row["world_package_dirty"] for row in states)
            and not controls["reset"]["playback"] and not controls["stable_after_reset"]["playback"],
            "Native controls changed identity, dirtied the level or failed to remain stopped after reset")
    print("Phase-three source, numerical checks, native executions and inspected captures match the saved record. Human acceptance remains pending.")


if __name__ == "__main__":
    main()
