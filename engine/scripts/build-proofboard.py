#!/usr/bin/env python3
"""Build a self-contained evidence viewer from actual phase-one results."""
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-1"


def read(path):
    return json.loads(path.read_text()) if path.exists() else None


def main():
    report = read(EVIDENCE / "independent-release/report.json")
    if report is None:
        raise SystemExit("Run independent verification before building the board.")
    cases = {name: read(EVIDENCE / "independent-release" / file)
             for name, file in report["case_files"].items()}
    mcp = read(EVIDENCE / "mcp-compiler.json")
    automation = read(EVIDENCE / "native-tests.json")
    (EVIDENCE / "model.md").write_text((ROOT / "docs/MODEL.md").read_text())
    suites = {}
    for config in ("debug", "release"):
        path = EVIDENCE / f"core-{config}.xml"
        if path.exists():
            node = ET.parse(path).getroot()
            suites[config] = {"tests": int(node.get("tests", 0)),
                              "failures": int(node.get("failures", 0)),
                              "errors": int(node.get("errors", 0))}
    data = {"report": report, "cases": cases, "mcp": mcp, "automation": automation, "suites": suites}
    template = (ROOT / "scripts/proofboard-template.html").read_text()
    # Literal angle brackets escaped so seed/output strings cannot end the script element.
    encoded = json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c").replace(">", "\\u003e").replace("&", "\\u0026")
    destination = EVIDENCE / "proofboard.html"
    destination.write_text(template.replace("__EVIDENCE_JSON__", encoded))
    print(destination)


if __name__ == "__main__":
    main()
