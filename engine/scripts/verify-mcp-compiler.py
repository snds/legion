#!/usr/bin/env python3
"""Exercise the real local Unreal compiler tools and compare with the same CLI.

Compiles authored laboratory scenarios and clears any owned diagnostic globe.
Uses the most-recent-job slot, so run when no other compiler client is active.
"""
import argparse
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("planet_mcp", ROOT / "scripts/probe-mcp.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
TOOLSET = "PlanetCompilerHost.PlanetCompilerTools"


def unpack(response):
    if response.get("isError"):
        raise RuntimeError(str(response))
    for block in response.get("content", []):
        if block.get("type") == "text":
            value = json.loads(block["text"])
            if isinstance(value, dict) and "returnValue" in value:
                value = value["returnValue"]
            return json.loads(value) if isinstance(value, str) else value
    raise ValueError("No JSON response from tool")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "evidence/phase-1/mcp-compiler.json")
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    client = module.UnrealMCP()
    report = {"checked_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "status": "fail", "toolset": TOOLSET, "checks": [], "calls": [], "cases": []}

    def check(label, condition, detail):
        report["checks"].append({"label": label, "passed": bool(condition), "detail": detail})
        if not condition:
            raise AssertionError(label + ": " + str(detail))

    def call(name, arguments):
        start = time.perf_counter()
        result = unpack(client.request("tools/call", {"name": "call_tool", "arguments": {
            "toolset_name": TOOLSET, "tool_name": name, "arguments": arguments}}))
        elapsed = (time.perf_counter() - start) * 1000
        # Store short responses, never duplicate complete paged data in the log.
        report["calls"].append({"tool": name, "elapsed_ms": elapsed,
                                "result": {k: v for k, v in result.items() if k != "data"}})
        return result

    try:
        initialized = client.request("initialize", {"protocolVersion": client.version,
            "capabilities": {}, "clientInfo": {"name": "planet-compiler-integration", "version": "0.2.0"}})
        client.version = initialized["protocolVersion"]
        client.request("notifications/initialized", notification=True)
        description = client.request("tools/call", {"name": "describe_toolset",
            "arguments": {"toolset_name": TOOLSET}})
        report["description"] = description
        check("Unreal discovers the compiler tools", not description.get("isError"), TOOLSET)
        check("Unknown jobs fail visibly", not call("GetCompileStatus", {"jobId": "missing"})["ok"], "Unknown ID rejected")
        for bad in [{"scenario": "unknown"}, {"seed": "bad quote\""}, {"steps": 0},
                    {"cells": 65}, {"dtMyr": 0}, {"steps": 128, "dtMyr": 5}]:
            check("Invalid request is rejected: " + str(bad), not call("StartCompile", bad)["ok"], bad)
        previous_id = None
        for scenario in ("spreading", "subduction", "collision", "transform", "rift"):
            request = {"scenario": scenario, "seed": "1847", "steps": 20, "dtMyr": 0.5, "cells": 16}
            started = call("StartCompile", request)
            check(scenario + ": compilation starts", started.get("ok"), started)
            job_id = started["job_id"]
            if previous_id:
                check("Earlier result expires after a new start", not call("GetCompileStatus", {"jobId": previous_id})["ok"], previous_id)
            deadline = time.monotonic() + 35
            status = started
            while status.get("state") == "running" and time.monotonic() < deadline:
                time.sleep(0.1)
                status = call("GetCompileStatus", {"jobId": job_id})
            check(scenario + ": actual compiler succeeds", status.get("state") == "completed", status)
            check("Oversized result pages are rejected", not call("GetCompileResult", {
                "jobId": job_id, "offset": 0, "maxChars": 32769})["ok"], "Maximum 32768 characters")
            offset, chunks = 0, []
            page_deadline = time.monotonic() + 120
            while True:
                if time.monotonic() >= page_deadline or len(chunks) >= 257:
                    raise RuntimeError("Strip result paging exceeded its bounded retrieval budget")
                page = call("GetCompileResult", {"jobId": job_id, "offset": offset, "maxChars": 32768})
                check(scenario + ": page sequence remains intact", page.get("ok") and page["offset"] == offset
                    and len(page["data"]) <= 32768 and page["next_offset"] == offset + len(page["data"])
                    and (bool(page["data"]) or page["done"]) and page["next_offset"] <= 8 * 1024 * 1024,
                    {"offset": offset})
                chunks.append(page["data"])
                offset = page["next_offset"]
                if page["done"]:
                    break
            raw = "".join(chunks)
            history = json.loads(raw)
            expected = subprocess.run([str(ROOT / "build/core-release/planet-core"), "compile", "--scenario", scenario,
                "--seed", "1847", "--steps", "20", "--dt-myr", "0.5", "--cells", "16"],
                capture_output=True, text=True, check=True, timeout=30).stdout
            check(scenario + ": Unreal returns the exact standalone history", raw == expected,
                  {"recipe_id": history["recipe_id"], "chars": len(raw)})
            sha = hashlib.sha256(raw.encode()).hexdigest()
            (args.output.parent / f"unreal-{scenario}.json").write_text(raw)
            report["cases"].append({"scenario": scenario, "job_id": job_id, "recipe_id": history["recipe_id"],
                                    "sha256": sha, "compiler_elapsed_ms": status["elapsed_ms"], "pages": len(chunks)})
            check("Cancellation leaves completed results intact", call("CancelCompile", {"jobId": job_id})["state"] == "completed", job_id)
            previous_id = job_id
        report["max_call_ms"] = max(c["elapsed_ms"] for c in report["calls"])
        check("Editor calls stay short during these runs", report["max_call_ms"] < 2000,
              {"max_ms": report["max_call_ms"], "limit_ms": 2000, "scope": "This machine and recorded requests only"})
        report["status"] = "pass"
    except Exception as error:
        report["error"] = str(error)
    finally:
        try:
            client.close()
        except Exception as error:
            report["session_cleanup_warning"] = str(error)
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"status": report["status"], "checks": len(report["checks"]),
                      "output": str(args.output), "error": report.get("error")}))
    return 0 if report["status"] == "pass" else 1


if __name__ == "__main__":
    raise SystemExit(main())
