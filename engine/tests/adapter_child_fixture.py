#!/usr/bin/python3
"""Adversarial children for native adapter tests; never a compiler substitute.

The internal Unreal tests invoke this fixed script directly. No MCP operation can
choose an executable, fixture mode, timeout override, or marker path.
"""

import os
from pathlib import Path
import signal
import sys
import time


def main() -> int:
    if len(sys.argv) != 3:
        print("fixture requires MODE READY_PATH", file=sys.stderr)
        return 2
    mode, ready_path = sys.argv[1:]
    modes = {
        "cancel_term_ignore", "timeout_term_ignore", "stdout_overflow",
        "stderr_overflow", "malformed_json", "invalid_schema", "nonzero_exit",
    }
    if mode not in modes:
        print("unknown fixture mode", file=sys.stderr)
        return 2

    # Keep known regressions from stranding the editor test process. SIGALRM is
    # deliberately left at its default fatal disposition, independently of TERM.
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    signal.alarm(6)
    marker = Path(ready_path)
    # Atomic publication means the native test sees a complete PID only after
    # the SIGTERM-ignore handler and watchdog are active.
    pending = marker.with_suffix(".pending")
    pending.write_text(str(os.getpid()), encoding="ascii")
    pending.replace(marker)

    if mode == "malformed_json":
        os.write(1, b'{"schema_version":')
        return 0
    if mode == "invalid_schema":
        os.write(1, b'{"schema_version":null,"recipe_id":null,"snapshots":false}\n')
        return 0
    if mode == "nonzero_exit":
        os.write(2, b"adapter fixture deliberate failure\n")
        return 7
    if mode in {"stdout_overflow", "stderr_overflow"}:
        descriptor = 1 if mode == "stdout_overflow" else 2
        # More than either cap, but a finite 16 MiB reservoir keeps a reverted
        # unbounded reader from exhausting the machine during this regression.
        block = b"X" * 32768
        for _ in range(512):
            remaining = memoryview(block)
            while remaining:
                count = os.write(descriptor, remaining)
                remaining = remaining[count:]
    while True:
        time.sleep(0.05)


if __name__ == "__main__":
    raise SystemExit(main())
