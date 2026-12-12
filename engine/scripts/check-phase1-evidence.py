#!/usr/bin/env python3
"""Check integrity of the recorded phase-one evidence, without rerunning Unreal."""
import hashlib
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-1"


def read(name):
    return json.loads((EVIDENCE / name).read_text())


def main():
    manifest = read("phase-report.json")
    for name, expected in manifest["sha256"].items():
        actual = hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        if actual != expected:
            raise ValueError("Recorded evidence is stale or changed: " + name)
    for config in ("debug", "release"):
        suite = ET.parse(EVIDENCE / f"core-{config}.xml").getroot()
        assert int(suite.get("tests", 0)) == 3
        assert int(suite.get("failures", 0)) == int(suite.get("errors", 0)) == 0
        report = read(f"independent-{config}/report.json")
        assert report["passed"] and len(report["checks"]) == 65
        assert all(c["passed"] for c in report["checks"])
        planted = [c for c in report["checks"] if c["id"].startswith("planted_")]
        assert len(planted) == 8
        for c in planted:
            evidence = c["evidence"]
            path = EVIDENCE / f"independent-{config}" / evidence["corrupted_output"]
            assert hashlib.sha256(path.read_bytes()).hexdigest() == evidence["corrupted_output_sha256"]
    native = read("native-tests.json")["results"]
    assert native["passed"] == native["total"] == 9 and native["failed"] == 0
    assert all(t["state"] == "Success" for t in native["tests"])
    mcp = read("mcp-compiler.json")
    assert mcp["status"] == "pass" and len(mcp["cases"]) == 5
    assert len(mcp["checks"]) == 59 and all(c["passed"] for c in mcp["checks"])
    assert read("host-live.json")["localhost_only"]
    assert all(c["passed"] for c in read("ui-review.json")["checks"])
    assert manifest["human_acceptance"] == "pending"
    print("Recorded phase-one evidence and source hashes match; human acceptance remains pending.")


if __name__ == "__main__":
    main()
