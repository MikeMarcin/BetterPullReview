"""Which checker the boundary contracts run, and how (RFC-BPR-0135).

``BPR_BOUNDARY_CHECKER`` selects it:

* ``cmake`` (the default until the CTest rows switch): each case stages its
  tree on disk and runs the CMake script with ``cmake -P``;
* ``python``: each case builds its tree in memory and calls the Python
  checker in this process, returning the same ``returncode``, ``stdout`` and
  ``stderr`` shape, so the contracts' assertions stand unchanged. A case that
  is about the command itself (exit codes, exact bytes on disk, a missing
  root) passes ``on_disk=True`` and runs ``scripts/verify_architecture_boundaries.py``
  over a staged tree instead.

The Python checker needs Python 3.13 and the cpp-architecture-rules skill
deployed under ``.agents/skills`` (``mask repair``).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
from collections.abc import Mapping
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

ENTRY = REPOSITORY_ROOT / "scripts" / "verify_architecture_boundaries.py"
ENGINE_SCRIPTS = REPOSITORY_ROOT / ".agents" / "skills" / "cpp-architecture-rules" / "scripts"
CHECKERS = ("cmake", "python")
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
    coverage: object | None = None,
) -> subprocess.CompletedProcess[str]:
    """Run ``gate`` over ``files`` (paths relative to the root) with the
    selected checker."""
    selected = checker()
    if selected == "python" and not on_disk:
        gates, harness = _rule_sets()
        outcome = harness.run_check(gates[gate], dict(files), prefilter=prefilter, coverage=coverage)
        return subprocess.CompletedProcess(["<in process>", gate], outcome.returncode, outcome.stdout, outcome.stderr)
    with contained_temporary_directory() as temporary_directory:
        root = Path(temporary_directory)
        write_tree(root, files)
        return run_command(gate, root, prefilter=prefilter)


def run_command(gate: str, root: Path, *, prefilter: bool = True) -> subprocess.CompletedProcess[str]:
    """The selected checker's command over a tree on disk."""
    if checker() == "python":
        command = [sys.executable, "-B", str(ENTRY), "--root", str(root), "--gate", gate]
        if not prefilter:
            command.append("--no-prefilter")
    else:
        command = [shutil.which("cmake") or "cmake", f"-DBPR_ROOT={root}", "-P", str(CMAKE_SCRIPTS[gate])]
    return subprocess.run(command, check=False, capture_output=True, text=True)
