#!/usr/bin/env python3
"""The equality record: both boundary checkers, the same trees (RFC-BPR-0135, AC02).

The CMake scripts and the Python checker must report the same set of
violations on every contract case and on the scan roots of the 40 most recent
commits that changed either gate, with the prefilter on and off. The only
allowed differences are the RFC's declared ones, each recognised here by its
own check:

* **D1** the violation count: the architecture script counts its property
  list, so a message holding ``;`` counts once per piece. Recognised when the
  two message lists are equal and the script's count is exactly the sum of
  their list lengths.
* **D2** a missing required file: the script stops at its ``file(READ)``;
  the new checker records ``required file is missing: <path>`` and goes on.
  Recognised when the script stopped on a read of a file that does not exist,
  the new set holds that message, and it holds everything the script said.
* **D3** CRLF read as LF on POSIX. Recognised when the tree holds CRLF and the
  script, run again on the same tree with CRLF turned to LF, reports exactly
  the new set.
* **D4** (owner amendment, 2026-12-06) the core gate reports every violation
  and reads each ``target_link_libraries`` call whole. Recognised when the
  script stopped at its first ``message(FATAL_ERROR)`` and the new list starts
  with that message (every later one is allowed), and when each remaining
  difference is a link item the script read only up to the first ``)``
  inside a call (it says the cut item, the new checker the whole one).

Anything else is an undeclared difference and fails the comparison.

Two commands:

* ``history`` compares both gates on the 40 most recent commits that changed
  either gate, prefilter on and off, and writes the record;
* ``summary LOG`` condenses the contract comparison log that the contracts
  write when ``BPR_BOUNDARY_CHECKER=compare`` (see
  ``boundary_checker_support.py``).

Needs Python 3.13, cmake and the deployed cpp-architecture-rules skill.
"""

from __future__ import annotations

import sys

# The tree's Python floor (BPR_PYTHON_MINIMUM_VERSION, RFC-BPR-0135). Keep this
# block free of syntax newer than the version it refuses, so an older
# interpreter reports the floor instead of failing partway through.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "boundary_equality.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import tarfile
import time
from collections import Counter
from collections.abc import Mapping, Sequence
from dataclasses import asdict, dataclass, field
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
ENGINE_SCRIPTS = REPOSITORY_ROOT / ".agents" / "skills" / "cpp-architecture-rules" / "scripts"
CAPTURE = Path(__file__).resolve().parent / "boundary_equality_capture.cmake"
GATE_SCRIPTS = {
    "architecture": "cmake/VerifyArchitectureBoundaries.cmake",
    "core": "cmake/VerifyCoreBoundary.cmake",
}
GATES = ("architecture", "core")
HISTORY_COMMITS = 40
# The files outside the scan roots that the gates read by name. A history
# tree is the scan roots plus these, exported with `git archive`.
NAMED_FILES = (
    "CMakeLists.txt",
    "tests/CMakeLists.txt",
    "scripts/designated_live_macos_capsule.py",
)
ROOT_TOKEN = "<root>"
SUMMARY_PATTERN = re.compile(r"^architecture boundaries: ([0-9]+) violation\(s\)$")
ERROR_HEADER = re.compile(r"^CMake Error at (.+?):([0-9]+) \(([A-Za-z_]+)\):$", re.MULTILINE)


def _engine():
    if sys.version_info < (3, 13):
        raise SystemExit(f"boundary_equality.py needs Python 3.13 or newer; this is {sys.version.split()[0]}")
    for path in (str(ENGINE_SCRIPTS), str(REPOSITORY_ROOT / "scripts")):
        if path not in sys.path:
            sys.path.insert(0, path)
    import architecture_boundaries
    from architecture_boundaries import cmake_dialect, core
    from cpp_architecture_rules import engine, tree

    return architecture_boundaries, cmake_dialect, core, engine, tree


# -- the CMake script --------------------------------------------------------


@dataclass
class CmakeRun:
    """What the CMake script said, in order, and how it ended."""

    messages: list[str]
    count: int | None  # the architecture script's own count, when it said one
    ended: str  # "end", "first-fatal" (the core script's stop) or "error"
    error_command: str = ""
    error_text: str = ""
    returncode: int = 0


def run_cmake(gate: str, root: Path, *, script: Path | None = None) -> CmakeRun:
    """Run ``gate``'s script over ``root`` through the capture wrapper."""
    script = script or REPOSITORY_ROOT / GATE_SCRIPTS[gate]
    log = root.parent / f".{root.name}.{gate}.equality-log"
    command = [
        shutil.which("cmake") or "cmake",
        f"-DBPR_ROOT={root}",
        f"-DBPR_EQUALITY_GATE={script}",
        f"-DBPR_EQUALITY_LOG={log}",
        "-P",
        str(CAPTURE),
    ]
    completed = subprocess.run(command, check=False, capture_output=True)
    try:
        data = log.read_bytes()
    finally:
        log.unlink(missing_ok=True)
    entries = _parse_log(data)
    messages: list[str] = []
    count: int | None = None
    ended = "error"
    for mode, said in entries:
        if mode == "END":
            ended = "end"
        elif mode == "SEND_ERROR":
            messages.append(said)
        elif mode == "FATAL_ERROR":
            summary = SUMMARY_PATTERN.match(said) if gate == "architecture" else None
            if summary is not None:
                count = int(summary.group(1))
                ended = "end"
            else:
                messages.append(said)
                ended = "first-fatal"
    run = CmakeRun(messages, count, ended, returncode=completed.returncode)
    if ended == "error":
        stderr = completed.stderr.decode("utf-8", errors="replace")
        header = ERROR_HEADER.search(stderr)
        run.error_command = header.group(3) if header else ""
        run.error_text = stderr[header.start() :] if header else stderr
    return run


def _parse_log(data: bytes) -> list[tuple[str, str]]:
    entries: list[tuple[str, str]] = []
    position = 0
    while position < len(data):
        newline = data.index(b"\n", position)
        mode, _, size = data[position:newline].decode("ascii").partition(" ")
        start = newline + 1
        end = start + int(size)
        entries.append((mode, data[start:end].decode("utf-8", errors="surrogateescape")))
        if data[end : end + 1] != b"\n":
            raise ValueError(f"equality log entry {mode} is not terminated")
        position = end + 1
    return entries


# -- the Python checker ------------------------------------------------------


@dataclass
class PythonRun:
    messages: list[str]
    failures: list[str]
    exit_code: int
    root: str


def run_python(gate: str, tree: object, *, prefilter: bool) -> PythonRun:
    architecture_boundaries, _, _, engine, _ = _engine()
    ruleset = architecture_boundaries.GATES[gate]()
    result = engine.run(ruleset, tree, prefilter=prefilter)
    return PythonRun([v.message for v in result.violations], list(result.failures), result.exit_code, tree.describe())


def memory_tree(gate: str, files: Mapping[str, str | bytes]):
    architecture_boundaries, _, _, _, tree = _engine()
    return tree.MemoryTree(dict(files), architecture_boundaries.GATES[gate]().scan_roots)


def disk_tree(gate: str, root: Path):
    architecture_boundaries, _, _, _, tree = _engine()
    return tree.DiskTree(root, architecture_boundaries.GATES[gate]().scan_roots)


# -- comparison ---------------------------------------------------------------


@dataclass
class Verdict:
    equal: bool
    declared: list[str] = field(default_factory=list)  # e.g. ["D1: ...", "D2: ..."]
    problems: list[str] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)  # observations that are not differences
    cmake_violations: int = 0
    python_violations: int = 0

    @property
    def ok(self) -> bool:
        return not self.problems

    def labels(self) -> list[str]:
        return [entry.partition(":")[0] for entry in self.declared]


def _normalize(message: str, roots: Sequence[str]) -> str:
    for root in roots:
        if root:
            message = message.replace(root.rstrip("/") + "/", ROOT_TOKEN + "/")
    return message


def compare(
    gate: str,
    cmake: CmakeRun,
    python: PythonRun,
    *,
    cmake_root: str,
    read: "Mapping[str, bytes] | Path",
    rerun_lf: "callable | None" = None,
) -> Verdict:
    """Compare one tree's two runs; ``read`` is the tree (a file mapping or a
    root on disk) for the recognisers; ``rerun_lf`` runs the script again over
    the tree with CRLF turned to LF (D3)."""
    _, cmake_dialect, core, _, _ = _engine()
    roots = (cmake_root, python.root)
    old_list = [_normalize(m, roots) for m in cmake.messages]
    new_list = [_normalize(m, roots) for m in python.messages]
    old, new = set(old_list), set(new_list)
    verdict = Verdict(equal=old == new, cmake_violations=len(old_list), python_violations=len(new_list))
    if python.failures:
        verdict.problems.append("the Python check was incomplete: " + "; ".join(python.failures))

    if old == new:
        if cmake.ended == "error":
            # The script stopped early, yet the rules it never reached found
            # nothing in the new checker either: the sets are the same.
            verdict.notes.append(
                f"the CMake script stopped on a {cmake.error_command or 'command'} error "
                f"({_first_error_line(cmake)}); the sets are identical"
            )
        if gate == "architecture" and cmake.ended == "end":
            said = cmake.count if cmake.count is not None else 0
            if said != len(new_list):
                pieces = sum(len(cmake_dialect.expand_list(m, keep_empty=True)) for m in cmake.messages)
                if Counter(old_list) == Counter(new_list) and said == pieces:
                    verdict.declared.append(
                        f"D1: the script counted {said} (its messages split at ';'), the new checker {len(new_list)}"
                    )
                else:
                    verdict.problems.append(f"counts differ: CMake {said}, Python {len(new_list)}")
        if (cmake.returncode != 0) != (python.exit_code != 0):
            verdict.problems.append(f"exit codes differ: CMake {cmake.returncode}, Python {python.exit_code}")
        return verdict

    # D3: CRLF read as LF. The rest is compared with the script over the LF tree.
    if _has_crlf(read) and rerun_lf is not None:
        normalized = rerun_lf()
        normalized_list = [_normalize(m, roots) for m in normalized.messages]
        if set(normalized_list) != old:
            verdict.declared.append(
                "D3: the tree holds CRLF; the script over the same tree with LF line ends "
                + ("reports the new set" if set(normalized_list) == new else "is compared instead")
            )
            cmake, old_list, old = normalized, normalized_list, set(normalized_list)
            if old == new and cmake.ended != "error":
                return verdict

    # D2: a missing required file.
    if cmake.ended == "error":
        missing = _missing_read(cmake, cmake_root, read)
        if missing is not None:
            ruleset = _engine()[0].GATES[gate]()
            message = ruleset.missing_message.format(path=missing)
            if message in new and old <= new:
                verdict.declared.append(
                    f"D2: the script stopped reading missing {missing}; the new set holds "
                    f"'{message}' and every message the script said ({len(new - old)} more)"
                )
                return verdict
            verdict.problems.append(f"the script stopped reading missing {missing} but the new set is not D2's superset")
        else:
            verdict.problems.append(
                f"the CMake script stopped on a {cmake.error_command or 'command'} error "
                f"(not a missing file): {_first_error_line(cmake)}; "
                f"{len(new - old)} new message(s), {len(old - new)} missing"
                + (" (new is a superset)" if old <= new else "")
            )
            return verdict

    if gate == "core":
        d4 = _recognise_d4(cmake, old_list, new_list, read, core, cmake_dialect)
        if d4 is not None:
            verdict.declared.extend(d4)
            return verdict

    if not verdict.problems:
        verdict.problems.append(
            f"undeclared difference: only CMake {sorted(old - new)!r}; only Python {sorted(new - old)!r}"
        )
    return verdict


def _first_error_line(cmake: CmakeRun) -> str:
    lines = [line.strip() for line in cmake.error_text.splitlines() if line.strip()]
    return " ".join(lines[1:3]) if len(lines) > 1 else (lines[0] if lines else "no error text")


def _has_crlf(read: "Mapping[str, bytes] | Path") -> bool:
    if isinstance(read, Path):
        for directory, _, names in os.walk(read):
            for name in names:
                path = Path(directory, name)
                if not path.is_symlink() and b"\r\n" in path.read_bytes():
                    return True
        return False
    return any(b"\r\n" in (value.encode() if isinstance(value, str) else value) for value in read.values())


def _exists(read: "Mapping[str, bytes] | Path", relative: str) -> bool:
    if isinstance(read, Path):
        return (read / relative).is_file()
    return relative in read


def _text(read: "Mapping[str, bytes] | Path", relative: str) -> str | None:
    if isinstance(read, Path):
        path = read / relative
        return path.read_bytes().decode("utf-8", errors="surrogateescape") if path.is_file() else None
    value = read.get(relative)
    if value is None:
        return None
    return value if isinstance(value, str) else value.decode("utf-8", errors="surrogateescape")


def _missing_read(cmake: CmakeRun, root: str, read: "Mapping[str, bytes] | Path") -> str | None:
    """The tree-relative file a ``file(READ|STRINGS|SHA256)`` error names, when
    it does not exist."""
    if cmake.error_command != "file":
        return None
    # file(READ) puts the path on its own line; file(STRINGS) and
    # file(SHA256) quote it inside the sentence.
    for found in re.finditer(re.escape(root.rstrip("/") + "/") + r"([^\"\s]+)", cmake.error_text):
        relative = found.group(1)
        if not _exists(read, relative):
            return relative
    return None


def _link_messages(text: str, *, whole: bool, core, cmake_dialect) -> list[str]:
    """The link-item messages of the script's reading (``whole=False``: each call
    to the first ``)``) or D4's (each call to its balanced ``)``)."""
    calls: list[str] = []
    if whole:
        for opener in re.finditer(r"target_link_libraries[ \t]*\(", text):
            depth, index, close = 1, opener.end(), -1
            while index < len(text):
                if text[index] == "(":
                    depth += 1
                elif text[index] == ")":
                    depth -= 1
                    if depth == 0:
                        close = index
                        break
                index += 1
            if close == -1:
                close = text.find(")", opener.end())
                if close == -1:
                    break
            calls.append(text[opener.start() : close + 1])
    else:
        calls = re.findall(r"target_link_libraries[ \t]*\([^)]*\)", text)
    messages: list[str] = []
    for call in calls:
        inner = re.sub(r"\)$", "", re.sub(r"^target_link_libraries[ \t]*\(", "", call))
        items = [item for item in cmake_dialect.expand_list(re.sub(r"[ \t\r\n]+", ";", inner), keep_empty=True) if item]
        if not items or items[0] != "better_pull_review_core":
            continue
        for item in items[1:]:
            if re.fullmatch(r"PUBLIC|PRIVATE|INTERFACE", item) or item in core.CORE_ALLOWED_LINK_TARGETS:
                continue
            messages.append(
                f"Functional-core boundary violation in src/core/CMakeLists.txt: {item} is not an owner-approved core library"
            )
    return messages


def _recognise_d4(cmake: CmakeRun, old_list, new_list, read, core, cmake_dialect) -> list[str] | None:
    old, new = set(old_list), set(new_list)
    text = _text(read, core.CORE_CMAKE) or ""
    script_links = set(_link_messages(text, whole=False, core=core, cmake_dialect=cmake_dialect))
    whole_links = set(_link_messages(text, whole=True, core=core, cmake_dialect=cmake_dialect))
    cut_only = script_links - whole_links
    whole_only = whole_links - script_links
    found: list[str] = []
    if not old - new <= cut_only:
        return None
    if cmake.ended == "first-fatal":
        first = old_list[0]
        if new_list and (new_list[0] == first or (first in cut_only and new_list[0] in whole_only)):
            found.append(
                f"D4: the script stopped at its first violation; the new list starts with it "
                f"and holds {len(new - old)} more"
            )
        else:
            return None
    elif not new - old <= whole_only:
        return None
    if (old - new) or (new - old) & whole_only:
        found.append(
            "D4: a target_link_libraries call holds ')' inside a generator expression; the script read "
            f"{sorted(old & cut_only)!r} where the new checker reads {sorted(new & whole_only)!r}"
        )
    return found or None


# -- one tree through both ----------------------------------------------------


@dataclass
class TreeRecord:
    gate: str
    prefilter: dict[str, dict]  # "on"/"off" -> asdict(Verdict)

    @property
    def ok(self) -> bool:
        return all(not v["problems"] for v in self.prefilter.values())


def compare_disk_tree(gate: str, root: Path, *, script: Path | None = None) -> TreeRecord:
    cmake = run_cmake(gate, root, script=script)

    def rerun_lf() -> CmakeRun:
        copy = root.parent / f"{root.name}.lf"
        if not copy.exists():
            shutil.copytree(root, copy, symlinks=True)
            for directory, _, names in os.walk(copy):
                for name in names:
                    path = Path(directory, name)
                    if not path.is_symlink():
                        data = path.read_bytes()
                        if b"\r\n" in data:
                            path.write_bytes(data.replace(b"\r\n", b"\n"))
        local_script = script
        if script is not None and script.is_relative_to(root):
            local_script = copy / script.relative_to(root)
        try:
            return run_cmake(gate, copy, script=local_script)
        finally:
            shutil.rmtree(copy, ignore_errors=True)

    record = TreeRecord(gate, {})
    for prefilter in (True, False):
        python = run_python(gate, disk_tree(gate, root), prefilter=prefilter)
        verdict = compare(gate, cmake, python, cmake_root=str(root), read=root, rerun_lf=rerun_lf)
        record.prefilter["on" if prefilter else "off"] = asdict(verdict)
    return record


# -- history ------------------------------------------------------------------


def gate_commits(count: int = HISTORY_COMMITS, revision: str = "HEAD") -> list[str]:
    output = subprocess.run(
        ["git", "-C", str(REPOSITORY_ROOT), "log", f"-n{count}", "--format=%H", revision, "--", *GATE_SCRIPTS.values()],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    return output.split()


def export_tree(commit: str, destination: Path) -> None:
    """The commit's scan roots and named files, through ``git archive``."""
    architecture_boundaries = _engine()[0]
    roots: set[str] = set()
    for gate in GATES:
        roots.update(architecture_boundaries.GATES[gate]().scan_roots)
    listed = subprocess.run(
        ["git", "-C", str(REPOSITORY_ROOT), "ls-tree", "--name-only", commit, "--", *sorted(roots), *NAMED_FILES],
        check=True,
        capture_output=True,
        text=True,
    ).stdout.split()
    destination.mkdir(parents=True)
    archive = subprocess.run(
        ["git", "-C", str(REPOSITORY_ROOT), "archive", "--format=tar", commit, "--", *listed],
        check=True,
        capture_output=True,
    ).stdout
    archive_path = destination.parent / f"{destination.name}.tar"
    archive_path.write_bytes(archive)
    try:
        with tarfile.open(archive_path) as bundle:
            bundle.extractall(destination, filter="data")
    finally:
        archive_path.unlink()


def _history_one(arguments: tuple[str, str, str]) -> dict:
    commit, work, subject = arguments
    root = Path(work) / commit[:12]
    started = time.monotonic()
    try:
        export_tree(commit, root)
        # The gates as they stand now run over the old tree, from inside it as
        # they do in a checkout: the architecture script skips its own file.
        current = root / GATE_SCRIPTS["architecture"]
        current.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(REPOSITORY_ROOT / GATE_SCRIPTS["architecture"], current)
        records = {}
        for gate in GATES:
            script = current if gate == "architecture" else None
            record = compare_disk_tree(gate, root, script=script)
            records[gate] = record.prefilter
        return {"commit": commit, "subject": subject, "seconds": round(time.monotonic() - started, 1), "gates": records}
    finally:
        shutil.rmtree(root, ignore_errors=True)


def history(work: Path, jobs: int, count: int) -> list[dict]:
    commits = gate_commits(count)
    subjects = {}
    for commit in commits:
        subjects[commit] = subprocess.run(
            ["git", "-C", str(REPOSITORY_ROOT), "log", "-1", "--format=%s", commit],
            check=True,
            capture_output=True,
            text=True,
        ).stdout.strip()
    work.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ProcessPoolExecutor(max_workers=jobs) as pool:
        results = list(pool.map(_history_one, [(c, str(work), subjects[c]) for c in commits]))
    return results


def _record_ok(gates: Mapping[str, Mapping[str, Mapping]]) -> bool:
    return all(not verdict["problems"] for prefilters in gates.values() for verdict in prefilters.values())


def summarize_history(results: list[dict]) -> dict:
    declared: Counter[str] = Counter()
    failing = []
    for entry in results:
        for gate, prefilters in entry["gates"].items():
            for setting, verdict in prefilters.items():
                for label in {d.partition(":")[0] for d in verdict["declared"]}:
                    declared[f"{gate}/{label}"] += 1
                if verdict["problems"]:
                    failing.append(f"{entry['commit'][:12]} {gate} prefilter {setting}: {verdict['problems']}")
    return {
        "commits": len(results),
        "identical": sum(
            1
            for entry in results
            for prefilters in entry["gates"].values()
            for verdict in prefilters.values()
            if verdict["equal"] and not verdict["declared"] and not verdict["problems"]
        ),
        "declared": dict(sorted(declared.items())),
        "failing": failing,
    }


# -- the contracts' comparison log ---------------------------------------------


def summarize_log(paths: Sequence[Path]) -> dict:
    """Counts per gate, the failing comparisons, and every comparison that was
    not plainly identical (its declared differences and notes), in full."""
    entries = [
        json.loads(line)
        for path in paths
        for line in path.read_text(encoding="utf-8").splitlines()
        if line.strip()
    ]
    by_gate: dict[str, Counter[str]] = {}
    cases: dict[str, set[str]] = {}
    failing = []
    explained = []
    for entry in entries:
        counter = by_gate.setdefault(entry["gate"], Counter())
        cases.setdefault(entry["gate"], set()).add(entry["case"])
        counter["comparisons"] += 1
        for setting, verdict in entry["prefilter"].items():
            if verdict["problems"]:
                failing.append(f"{entry['case']} #{entry['call']} prefilter {setting}: {verdict['problems']}")
            elif verdict["declared"]:
                for label in {d.partition(":")[0] for d in verdict["declared"]}:
                    counter[f"{label} (prefilter {setting})"] += 1
            else:
                counter[f"identical (prefilter {setting})"] += 1
            if verdict.get("notes"):
                counter[f"identical after a CMake command error (prefilter {setting})"] += 1
        if any(v["declared"] or v.get("notes") or v["problems"] for v in entry["prefilter"].values()):
            explained.append(entry)
    return {
        "gates": {
            gate: {"cases": len(cases[gate]), **dict(sorted(counter.items()))}
            for gate, counter in sorted(by_gate.items())
        },
        "failing": failing,
        "not_plainly_identical": explained,
    }


def main(argv: Sequence[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    commands = parser.add_subparsers(dest="command", required=True)
    run_history = commands.add_parser("history", help="compare both gates over the gate-changing commits")
    run_history.add_argument("--work", type=Path, required=True, help="an empty scratch directory for the trees")
    run_history.add_argument("--record", type=Path, required=True, help="where to write the JSON record")
    run_history.add_argument("--jobs", type=int, default=4)
    run_history.add_argument("--count", type=int, default=HISTORY_COMMITS)
    summary = commands.add_parser("summary", help="condense contract comparison logs")
    summary.add_argument("log", type=Path, nargs="+")
    summary.add_argument("--record", type=Path, help="also write the condensed record as JSON")
    arguments = parser.parse_args(list(argv))

    if arguments.command == "history":
        _engine()
        started = time.monotonic()
        results = history(arguments.work, min(max(arguments.jobs, 1), 8), arguments.count)
        head = subprocess.run(
            ["git", "-C", str(REPOSITORY_ROOT), "rev-parse", "HEAD"], check=True, capture_output=True, text=True
        ).stdout.strip()
        record = {
            "checkers_at": head,
            "seconds": round(time.monotonic() - started, 1),
            "summary": summarize_history(results),
            "commits": results,
        }
        arguments.record.write_text(json.dumps(record, indent=1, sort_keys=True) + "\n", encoding="utf-8")
        print(json.dumps(record["summary"], indent=1))
        return 0 if all(_record_ok(entry["gates"]) for entry in results) and len(results) == arguments.count else 1
    summary_value = summarize_log(arguments.log)
    if arguments.record:
        arguments.record.write_text(json.dumps(summary_value, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({key: summary_value[key] for key in ("gates", "failing")}, indent=1))
    return 1 if summary_value["failing"] else 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
