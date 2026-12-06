"""Which checker the boundary contracts run, and how (RFC-BPR-0135).

``BPR_BOUNDARY_CHECKER`` selects it:

* ``cmake`` (the default until the CTest rows switch): each case stages its
  tree on disk and runs the CMake script with ``cmake -P``;
* ``python``: each case builds its tree in memory and calls the Python
  checker in this process, returning the same ``returncode``, ``stdout`` and
  ``stderr`` shape, so the contracts' assertions stand unchanged. A case that
  is about the command itself (exit codes, exact bytes on disk, a missing
  root) passes ``on_disk=True`` and runs ``scripts/verify_architecture_boundaries.py``
  over a staged tree instead;
* ``compare``: the equality record (RFC-BPR-0135, AC02). Each case's tree is
  staged once and run through the CMake script and through the Python
  checker in process with the prefilter on and off; any difference other than
  a declared one (D1-D4, recognised by ``boundary_equality.py``) fails the
  case. The case sees the Python result. Set ``BPR_BOUNDARY_EQUALITY_LOG`` to
  a file to keep one JSON line per comparison, which
  ``boundary_equality.py summary`` condenses.

With the Python checker (``python`` or ``compare``), every registered rule
must be fired by some case or exempted with a reason in
``boundary_rule_coverage.py`` (AC03); the contract's full run checks it last.

The Python checker needs Python 3.13 and the cpp-architecture-rules skill
deployed under ``.agents/skills`` (``mask repair``).
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import threading
import unittest
from collections.abc import Mapping
from dataclasses import asdict
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

ENTRY = REPOSITORY_ROOT / "scripts" / "verify_architecture_boundaries.py"
ENGINE_SCRIPTS = REPOSITORY_ROOT / ".agents" / "skills" / "cpp-architecture-rules" / "scripts"
CHECKERS = ("cmake", "python", "compare")
CMAKE_SCRIPTS = {
    "architecture": REPOSITORY_ROOT / "cmake" / "VerifyArchitectureBoundaries.cmake",
    "core": REPOSITORY_ROOT / "cmake" / "VerifyCoreBoundary.cmake",
}


def checker() -> str:
    selected = os.environ.get("BPR_BOUNDARY_CHECKER") or "cmake"
    if selected not in CHECKERS:
        raise ValueError(f"BPR_BOUNDARY_CHECKER must be one of {', '.join(CHECKERS)}, not {selected!r}")
    return selected


def _rule_sets():
    if sys.version_info < (3, 13):
        raise RuntimeError(f"the Python boundary checker needs Python 3.13 or newer; this is {sys.version.split()[0]}")
    if not (ENGINE_SCRIPTS / "cpp_architecture_rules" / "__init__.py").is_file():
        raise RuntimeError("the cpp-architecture-rules skill is not deployed under .agents/skills; run `mask repair`")
    for path in (str(ENGINE_SCRIPTS), str(REPOSITORY_ROOT / "scripts")):
        if path not in sys.path:
            sys.path.insert(0, path)
    from architecture_boundaries import GATES
    from cpp_architecture_rules import harness

    return GATES, harness


def write_tree(root: Path, files: Mapping[str, str | bytes]) -> None:
    for relative_path, contents in files.items():
        path = root / relative_path
        path.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(contents, bytes):
            path.write_bytes(contents)
        else:
            # `newline=""` writes the literal bytes on every platform.
            path.write_text(contents, encoding="utf-8", newline="")


def run_gate(
    gate: str,
    files: Mapping[str, str | bytes],
    *,
    on_disk: bool = False,
    prefilter: bool = True,
) -> subprocess.CompletedProcess[str]:
    """Run ``gate`` over ``files`` (paths relative to the root) with the
    selected checker."""
    selected = checker()
    if selected == "compare":
        return _compare(gate, files)
    if selected == "python":
        gates, harness = _rule_sets()
        outcome = harness.run_check(gates[gate], dict(files), prefilter=prefilter)
        record_fired(gate, outcome.result)
        if not on_disk:
            return subprocess.CompletedProcess(["<in process>", gate], outcome.returncode, outcome.stdout, outcome.stderr)
    with contained_temporary_directory() as temporary_directory:
        root = Path(temporary_directory)
        write_tree(root, files)
        return run_command(gate, root, prefilter=prefilter)


_lock = threading.Lock()
_coverage: dict[str, object] = {}
_calls: dict[str, int] = {}


def coverage(gate: str):
    """The rules the Python checker fired for ``gate`` in this process."""
    _, harness = _rule_sets()
    with _lock:
        return _coverage.setdefault(gate, harness.Coverage())


def record_fired(gate: str, result) -> None:
    """A rule counts as fired when it said one of its own messages; the
    missing-file message (D2) a rule stopped on does not exercise it."""
    gates, _ = _rule_sets()
    missing = gates[gate]().missing_message.partition("{path}")[0]
    fired = {violation.rule for violation in result.violations if not violation.message.startswith(missing)}
    collected = coverage(gate)
    with _lock:
        collected.fired |= fired


def coverage_problems(gate: str) -> list[str]:
    """Registered rules no case fired and no exemption explains (AC03)."""
    from boundary_rule_coverage import EXEMPTIONS

    gates, _ = _rule_sets()
    return coverage(gate).uncovered(gates[gate](), EXEMPTIONS[gate])


def _case() -> str:
    frame = sys._getframe(2)
    while frame is not None:
        candidate = frame.f_locals.get("self")
        if isinstance(candidate, unittest.TestCase):
            subtest = getattr(candidate, "_subtest", None)
            return subtest.id() if subtest is not None else candidate.id()
        frame = frame.f_back
    return "<outside a case>"


def _compare(gate: str, files: Mapping[str, str | bytes]) -> subprocess.CompletedProcess[str]:
    import boundary_equality

    gates, harness = _rule_sets()
    case = _case()
    with _lock:
        call = _calls[case] = _calls.get(case, 0) + 1
    with contained_temporary_directory() as temporary_directory:
        root = Path(temporary_directory) / "tree"
        root.mkdir()
        write_tree(root, files)
        cmake = boundary_equality.run_cmake(gate, root)
        lf_run: list[boundary_equality.CmakeRun] = []

        def rerun_lf() -> boundary_equality.CmakeRun:
            if not lf_run:
                lf_root = Path(temporary_directory) / "lf"
                lf_root.mkdir()
                write_tree(
                    lf_root,
                    {
                        path: (value.encode("utf-8") if isinstance(value, str) else value).replace(b"\r\n", b"\n")
                        for path, value in files.items()
                    },
                )
                lf_run.append(boundary_equality.run_cmake(gate, lf_root))
            return lf_run[0]

        verdicts = {}
        shown = None
        for prefilter in (True, False):
            outcome = harness.run_check(gates[gate], dict(files), prefilter=prefilter)
            record_fired(gate, outcome.result)
            python = boundary_equality.PythonRun(
                [violation.message for violation in outcome.result.violations],
                list(outcome.result.failures),
                outcome.returncode,
                "<memory>",
            )
            verdict = boundary_equality.compare(
                gate, cmake, python, cmake_root=str(root), read=files, rerun_lf=rerun_lf
            )
            verdicts["on" if prefilter else "off"] = asdict(verdict)
            if prefilter:
                shown = outcome
    log = os.environ.get("BPR_BOUNDARY_EQUALITY_LOG")
    if log:
        line = json.dumps({"gate": gate, "case": case, "call": call, "prefilter": verdicts}, sort_keys=True)
        with _lock, open(log, "a", encoding="utf-8") as stream:
            stream.write(line + "\n")
    problems = [f"prefilter {setting}: {problem}" for setting, v in verdicts.items() for problem in v["problems"]]
    if problems:
        raise AssertionError(f"the two {gate} checkers differ: " + " | ".join(problems))
    return subprocess.CompletedProcess(["<compared>", gate], shown.returncode, shown.stdout, shown.stderr)


def run_command(gate: str, root: Path, *, prefilter: bool = True) -> subprocess.CompletedProcess[str]:
    """The selected checker's command over a tree on disk."""
    if checker() != "cmake":
        command = [sys.executable, "-B", str(ENTRY), "--root", str(root), "--gate", gate]
        if not prefilter:
            command.append("--no-prefilter")
    else:
        command = [shutil.which("cmake") or "cmake", f"-DBPR_ROOT={root}", "-P", str(CMAKE_SCRIPTS[gate])]
    return subprocess.run(command, check=False, capture_output=True, text=True)
