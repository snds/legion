#!/usr/bin/env python3
"""Report actual prerequisites; never installs, builds, or accepts licenses."""
import argparse
from unreal_environment import inspect_environment, print_report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true", help="Print a machine-readable report to stdout.")
    args = parser.parse_args()
    report = inspect_environment()
    print_report(report, as_json=args.json)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
