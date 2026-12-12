#!/usr/bin/env python3
"""Run the PlanetCompiler automation tests in the actual local Unreal editor."""
import argparse
import datetime
import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("planet_global_probe", ROOT / "scripts/verify-global-mcp.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
EXPECTED_TESTS = {
    "PlanetCompiler.Adapter.ContractTypes",
    "PlanetCompiler.Global.TypedGeometryContract",
    "PlanetCompiler.Global.DisplayLifecycle",
    "PlanetCompiler.Global.ScheduledPlayback",
    "PlanetCompiler.Region.Contract",
    "PlanetCompiler.Region.DisplayAndQuery",
    "PlanetCompiler.Region.ScheduledPlayback",
    "PlanetCompiler.Terrain.Contract",
    "PlanetCompiler.Terrain.ViewContract",
    "PlanetCompiler.Terrain.CameraPathContract",
    "PlanetCompiler.Terrain.TrackingLog",
    "PlanetCompiler.Terrain.FollowingLifecycle",
    "PlanetCompiler.Terrain.AsyncCollisionLifecycle",
    *("PlanetCompiler.Terrain.Worker." + name for name in (
        "cancel_term_ignore", "timeout_term_ignore", "stdout_overflow", "stderr_overflow", "invalid_schema")),
    *("PlanetCompiler.Adapter.Process." + name for name in (
        "cancel_term_ignore", "timeout_term_ignore", "stdout_overflow", "stderr_overflow",
        "malformed_json", "invalid_schema", "nonzero_exit", "public_api_busy_cancel")),
    "PlanetCompiler.Adapter.Process.region_cancel_term_ignore",
    "PlanetCompiler.Adapter.Process.region_invalid_schema",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "evidence/phase-3/native-tests.json")
    args = parser.parse_args()
    client = module.module.UnrealMCP()
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "raw": {}}

    def call(name, arguments):
        raw = client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": "AutomationTestToolset.AutomationTestToolset",
            "tool_name": name, "arguments": arguments}})
        report["raw"][name] = raw
        return module.unpack(raw)

    try:
        initialized = client.request("initialize", {"protocolVersion": client.version, "capabilities": {},
            "clientInfo": {"name": "planet-native-verification", "version": "0.4.0"}})
        client.version = initialized["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        report["discovery"] = call("DiscoverTests", {"bForceRediscover": True})
        report["available"] = call("ListTests", {"nameFilter": "PlanetCompiler", "tagFilter": "", "limit": 100})
        report["results"] = call("RunTestsByFilter", {"filterExpression": "StartsWith:PlanetCompiler"})
        results = report["results"]
        if not isinstance(results, dict) or results.get("total") != len(EXPECTED_TESTS):
            raise AssertionError("Expected the strip, global, regional and terrain native test suites")
        if len(results["tests"]) != len(EXPECTED_TESTS) or {test["name"] for test in results["tests"]} != EXPECTED_TESTS:
            raise AssertionError("Native test names are incomplete or repeated")
        if results.get("failed") != 0 or results.get("passed") != results["total"]:
            raise AssertionError("A native test failed or was skipped")
        if not all(test["state"] == "Success" for test in results["tests"]):
            raise AssertionError("Native results include a non-successful test")
        report["status"] = "pass"
    except Exception as error:
        report["error"] = str(error)
    finally:
        try:
            client.close()
        except Exception as error:
            report["cleanup_warning"] = str(error)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"status": report["status"], "results": report.get("results"), "error": report.get("error")}))
    return 0 if report["status"] == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
