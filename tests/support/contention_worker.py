#!/usr/bin/env python3
"""One CPU- and fsync-heavy background worker for a hostile test run.

RFC-BPR-0136 ([[BPR-2538]]). `scripts/run_test_suite.py --contend N` starts N
of these for the run's duration and stops each by its own process ID; a
worker also ends by itself when its parent is gone or `--seconds` pass. Each
worker alternates a short CPU spin with a small file written and fsynced in
a scratch directory it makes (scripts/contained_temporary_support) and removes, so the courses share the
machine with load and a busy disk, as on a slow release host.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import signal
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import make_contained_temporary_directory  # noqa: E402


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--seconds", type=float, default=6 * 3600, help="ends by itself after this long")
    parser.add_argument("--spin-ms", type=float, default=40.0)
    parser.add_argument("--write-kib", type=int, default=256)
    args = parser.parse_args(argv)
    parent = os.getppid()
    root = str(make_contained_temporary_directory(prefix="bpr-contention-"))
    stopping = False

    def stop(_signal: int, _frame: object) -> None:
        nonlocal stopping
        stopping = True

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    block = os.urandom(args.write_kib * 1024)
    deadline = time.monotonic() + args.seconds
    rounds = 0
    try:
        while not stopping and time.monotonic() < deadline and os.getppid() == parent:
            spin_end = time.perf_counter() + args.spin_ms / 1000.0
            digest = hashlib.sha256()
            while time.perf_counter() < spin_end:
                digest.update(block[:4096])
            path = os.path.join(root, f"load-{rounds % 4}")
            with open(path, "wb") as handle:
                handle.write(block)
                handle.flush()
                os.fsync(handle.fileno())
            rounds += 1
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print(f"bpr-contention-worker: pid={os.getpid()} rounds={rounds}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
