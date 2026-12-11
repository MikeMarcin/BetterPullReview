"""How the boundary contracts run the checker (RFC-BPR-0135).

Each case builds its tree in memory and calls the Python checker in this
process, returning the same ``returncode``, ``stdout`` and ``stderr`` shape
the command gives, so the contracts' assertions read as they did when the
gates were CMake scripts. A case that is about the command itself (exit
codes, exact bytes on disk) passes ``on_disk=True`` and runs
``scripts/verify_architecture_boundaries.py`` over a staged tree instead.

Every registered rule must be fired by some case or exempted with a reason in
``boundary_rule_coverage.py`` (AC03); each contract's full run checks it last.

``BPR_BOUNDARY_CHECKER=always-pass`` is the negative control (AC05): the
checker is replaced by one that passes every tree, in process and on disk,
and each contract must then fail. ``BPR_BOUNDARY_CHECKER=legacy-views`` is the
comment and literal fix's control (AC06): every case runs in process with the
lexer views the gate reads replaced by the CMake script's own comment
stripping (``boundary_legacy_views.py``), and the contract's comment and
literal cases must then fail.

The checker needs Python 3.13 and the pinned cpp-architecture-rules skill
deployed under ``.agents/skills`` (``mask repair``), or, inside the Windows
test container, the build tree's staged copy of that deployment
(``verify_architecture_boundaries.py --stage-engine``).
"""

from __future__ import annotations

import os
import subprocess
import sys
from collections.abc import Iterator, Mapping
from contextlib import contextmanager
from functools import cache
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

ENTRY = REPOSITORY_ROOT / "scripts" / "verify_architecture_boundaries.py"
ALWAYS_PASS = "always-pass"
LEGACY_VIEWS = "legacy-views"


def _selected() -> str:
    selected = os.environ.get("BPR_BOUNDARY_CHECKER") or ""
    if selected not in ("", ALWAYS_PASS, LEGACY_VIEWS):
        raise ValueError(
            f"BPR_BOUNDARY_CHECKER may only be {ALWAYS_PASS!r} or {LEGACY_VIEWS!r}, not {selected!r}"
        )
    return selected


def always_pass() -> bool:
    return _selected() == ALWAYS_PASS


def legacy_views() -> bool:
    return _selected() == LEGACY_VIEWS


@contextmanager
def _views_for_this_run() -> Iterator[None]:
    """Under ``legacy-views``, the gate's lexer views become the CMake
    script's comment stripping for the run; otherwise nothing changes."""
    if not legacy_views():
        yield
        return
    from architecture_boundaries.gate import Gate
    from boundary_legacy_views import LEGACY_VIEWS as DERIVED, legacy_view

    lexer_view = Gate.view

    def view(self, path: str, name: str) -> str:
        if name not in DERIVED:
            return lexer_view(self, path, name)
        return legacy_view(lexer_view(self, path, "raw"), name)

    Gate.view = view
    try:
        yield
    finally:
        Gate.view = lexer_view


@cache
def _rule_sets():
    if sys.version_info < (3, 13):
        raise RuntimeError(f"the Python boundary checker needs Python 3.13 or newer; this is {sys.version.split()[0]}")
    if str(REPOSITORY_ROOT / "scripts") not in sys.path:
        sys.path.insert(0, str(REPOSITORY_ROOT / "scripts"))
    from verify_architecture_boundaries import chosen_engine, engine_problem

    engine = chosen_engine()
    problem = engine_problem(engine)
    if problem is not None:
        raise RuntimeError(f"{problem}; run `mask repair`")
    if str(engine / "scripts") not in sys.path:
        sys.path.insert(0, str(engine / "scripts"))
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
    """Run ``gate`` over ``files`` (paths relative to the root)."""
    if always_pass():
        return subprocess.CompletedProcess(["<always pass>", gate], 0, f"{gate}: 0 violations\n", "")
    gates, harness = _rule_sets()
    with _views_for_this_run():
        outcome = harness.run_check(gates[gate], dict(files), prefilter=prefilter)
    record_fired(gate, outcome.result)
    if not on_disk or legacy_views():
        return subprocess.CompletedProcess(["<in process>", gate], outcome.returncode, outcome.stdout, outcome.stderr)
    with contained_temporary_directory() as temporary_directory:
        root = Path(temporary_directory)
        write_tree(root, files)
        return run_command(gate, root, prefilter=prefilter)


_coverage: dict[str, object] = {}


def coverage(gate: str):
    """The rules the checker fired for ``gate`` in this process."""
    _, harness = _rule_sets()
    return _coverage.setdefault(gate, harness.Coverage())


def record_fired(gate: str, result) -> None:
    """A rule counts as fired when it said one of its own messages; the
    missing-file message (D2) a rule stopped on does not exercise it."""
    gates, _ = _rule_sets()
    missing = gates[gate]().missing_message.partition("{path}")[0]
    coverage(gate).fired |= {
        violation.rule for violation in result.violations if not violation.message.startswith(missing)
    }


def coverage_problems(gate: str) -> list[str]:
    """Registered rules no case fired and no exemption explains (AC03)."""
    from boundary_rule_coverage import EXEMPTIONS

    if always_pass():
        return [f"BPR_BOUNDARY_CHECKER={ALWAYS_PASS}: no rule ran"]
    gates, _ = _rule_sets()
    return coverage(gate).uncovered(gates[gate](), EXEMPTIONS[gate])


def run_command(gate: str, root: Path, *, prefilter: bool = True) -> subprocess.CompletedProcess[str]:
    """The checker's command over a tree on disk."""
    if always_pass():
        return subprocess.CompletedProcess(["<always pass>", gate], 0, f"{gate}: 0 violations\n", "")
    command = [sys.executable, "-B", str(ENTRY), "--root", str(root), "--gate", gate]
    if not prefilter:
        command.append("--no-prefilter")
    return subprocess.run(command, check=False, capture_output=True, text=True)
