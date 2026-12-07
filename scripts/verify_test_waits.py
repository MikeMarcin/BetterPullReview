#!/usr/bin/env python3
"""Refuse test waits on time and unbounded SQLite locks (RFC-BPR-0136, BPR-2536).

In `tests/`, a C++ source may not:

- take a SQLite write lock (`BEGIN IMMEDIATE` or `BEGIN EXCLUSIVE`) in a
  file that never calls `sqlite3_busy_timeout` (`lock_without_timeout`);
- pace a wait with a fixed sleep: `sleep_for`, `msleep`, `qWait` or
  `QThread::sleep`/`usleep` (`fixed_sleep`, counted per line);
- define its own `wait_for` helper (`local_wait_for`).

A course waits with `bpr::tests::wait_for_state` (`tests/support/
wait_for_state.hpp`), the one file exempt here. What the tree held when the
rule arrived is listed per file in `tests/test_waits_ratchet.json`, and that
file may only shrink: a count above its entry fails as new, and a count below
it fails until the entry is lowered (`--update` lowers entries and never
raises or adds one). Exit 0 when the tree matches, 1 on findings, 2 on usage.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

RATCHET = Path("tests/test_waits_ratchet.json")
EXEMPT = {"tests/support/wait_for_state.hpp"}
SUFFIXES = {".cpp", ".hpp", ".h", ".cc", ".mm"}
KINDS = ("fixed_sleep", "local_wait_for", "lock_without_timeout")

WRITE_LOCK = re.compile(r"BEGIN[ \t]+(IMMEDIATE|EXCLUSIVE)")
BUSY_TIMEOUT = re.compile(r"sqlite3_busy_timeout[ \t]*\(")
FIXED_SLEEP = re.compile(r"(\bsleep_for|\bmsleep|\bqWait|QThread::u?sleep)[ \t]*\(")
LOCAL_WAIT_FOR = re.compile(
    r"^[ \t]*(?:static[ \t]+|inline[ \t]+)*(?:void|bool|auto)[ \t]+wait_for[ \t]*\(|\bwait_for[ \t]*=[ \t]*\[", re.M
)


def counts(text: str) -> dict[str, int]:
    found = {
        "fixed_sleep": sum(1 for line in text.splitlines() if FIXED_SLEEP.search(line)),
        "local_wait_for": len(LOCAL_WAIT_FOR.findall(text)),
        "lock_without_timeout": 1 if WRITE_LOCK.search(text) and not BUSY_TIMEOUT.search(text) else 0,
    }
    return {kind: value for kind, value in found.items() if value}


def scan(root: Path) -> dict[str, dict[str, int]]:
    result: dict[str, dict[str, int]] = {}
    for path in sorted((root / "tests").rglob("*")):
        if path.suffix not in SUFFIXES or not path.is_file():
            continue
        relative = path.relative_to(root).as_posix()
        if relative in EXEMPT:
            continue
        found = counts(path.read_text(encoding="utf-8", errors="replace"))
        if found:
            result[relative] = found
    return result


def read_ratchet(root: Path) -> dict[str, dict[str, int]]:
    path = root / RATCHET
    if not path.is_file():
        return {}
    document = json.loads(path.read_text(encoding="utf-8"))
    if document.get("schema") != "bpr.test-waits-ratchet.v1":
        raise ValueError(f"{RATCHET}: unknown schema")
    return document["files"]


def write_ratchet(root: Path, files: dict[str, dict[str, int]]) -> None:
    document = {
        "schema": "bpr.test-waits-ratchet.v1",
        "rule": "RFC-BPR-0136: these counts may only shrink; scripts/verify_test_waits.py --update lowers them",
        "files": {path: files[path] for path in sorted(files)},
    }
    (root / RATCHET).write_text(json.dumps(document, indent=1, sort_keys=False) + "\n", encoding="utf-8")


def findings(found: dict[str, dict[str, int]], ratchet: dict[str, dict[str, int]]) -> list[str]:
    messages = []
    for path in sorted(set(found) | set(ratchet)):
        for kind in KINDS:
            have = found.get(path, {}).get(kind, 0)
            allowed = ratchet.get(path, {}).get(kind, 0)
            if have > allowed:
                what = {
                    "fixed_sleep": "a fixed sleep used as a wait; wait on state with bpr::tests::wait_for_state",
                    "local_wait_for": "a local wait_for helper; use bpr::tests::wait_for_state",
                    "lock_without_timeout": "a SQLite write lock (BEGIN IMMEDIATE/EXCLUSIVE) without sqlite3_busy_timeout; wait for hosts idle and bound the lock",
                }[kind]
                messages.append(f"{path}: {kind} {have} > ratchet {allowed}: {what}")
            elif have < allowed:
                messages.append(
                    f"{path}: {kind} {have} < ratchet {allowed}: lower the ratchet (scripts/verify_test_waits.py --update)"
                )
    return messages


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--update", action="store_true", help="lower ratchet entries to the tree; never raise or add one")
    args = parser.parse_args(argv)
    root = args.root.resolve()
    if not (root / "tests").is_dir():
        print(f"verify_test_waits: no tests/ under {root}", file=sys.stderr)
        return 2
    try:
        ratchet = read_ratchet(root)
    except (ValueError, KeyError, json.JSONDecodeError) as error:
        print(f"verify_test_waits: {error}", file=sys.stderr)
        return 2
    found = scan(root)
    if args.update:
        lowered = {}
        for path, kinds in ratchet.items():
            kept = {kind: min(value, found.get(path, {}).get(kind, 0)) for kind, value in kinds.items()}
            kept = {kind: value for kind, value in kept.items() if value}
            if kept:
                lowered[path] = kept
        write_ratchet(root, lowered)
        ratchet = lowered
    messages = findings(found, ratchet)
    for message in messages:
        print(message)
    total = sum(sum(kinds.values()) for kinds in ratchet.values())
    if messages:
        print(f"TEST_WAITS_FAILED: {len(messages)} finding(s)")
        return 1
    print(f"TEST_WAITS_OK: {len(found)} ratcheted file(s), {total} ratcheted hit(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
