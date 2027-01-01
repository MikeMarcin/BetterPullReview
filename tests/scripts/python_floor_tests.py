#!/usr/bin/env python3
"""The tree states one Python floor, and its entry points refuse below it.

RFC-BPR-0135, AC08 ([[BPR-2520]]). `BPR_PYTHON_MINIMUM_VERSION` in
`cmake/BprDependencies.cmake` is the floor. This contract holds three things to
it:

- every interpreter guard in `scripts/` and `tests/` (a `MINIMUM_PYTHON...`
  tuple, or a `sys.version_info < (x, y)` comparison) names that floor, and no
  CMake file outside `BprDependencies.cmake` names a literal Python version;
- the documentation gate, its tests, the boundary checker and the entry points
  RFC-BPR-0135 added refuse a 3.12 interpreter with exit 2, the required
  version, the version found and the interpreter's path, before doing anything
  else; with a real 3.12 on `PATH` (`python3.12`) the same is checked on it;
- no live document states a 3.10, 3.11 or 3.12 Python requirement.

The 3.12 runs replace `sys.version_info` and run the script as `__main__`, so
the guard sees 3.12 on whatever interpreter runs this contract.
"""

from __future__ import annotations

import sys

# Keep this block free of syntax newer than the version it refuses.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "python_floor_tests.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import re
import shutil
import subprocess
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from skip_report import SkipReportingTestRunner  # noqa: E402

DEPENDENCIES_CMAKE = REPOSITORY_ROOT / "cmake" / "BprDependencies.cmake"
DECLARED_FLOOR = re.compile(r'set\(\s*BPR_PYTHON_MINIMUM_VERSION\s+"(?P<major>[0-9]+)\.(?P<minor>[0-9]+)"\s*\)')

# The entry points AC08 names, and those RFC-BPR-0135 added.
REFUSING_ENTRY_POINTS = (
    "scripts/verify_documentation.py",
    "tests/scripts/verify_documentation_tests.py",
    "scripts/verify_architecture_boundaries.py",
    "tests/scripts/verify_architecture_boundaries_tests.py",
    "tests/scripts/cmake_dialect_tests.py",
    "tests/scripts/generate_cmake_dialect_vectors.py",
    "tests/scripts/python_floor_tests.py",
)

GUARD_TUPLE = re.compile(r"^\s*MINIMUM_PYTHON\w*\s*=\s*\((?P<major>\d+),\s*(?P<minor>\d+)\)", re.MULTILINE)
GUARD_COMPARISON = re.compile(r"sys\.version_info\s*<\s*\((?P<major>\d+),\s*(?P<minor>\d+)\)")
CMAKE_PYTHON_LITERAL = re.compile(r"find_package\(\s*Python3?\s+(?P<version>[0-9][0-9.]*)")

# Live documents: everything tracked as Markdown except the dated record
# (issues, verification ledgers, RFCs and their plans) and vendored sources.
RECORD_PREFIXES = ("docs/issues/", "docs/verification/", "docs/rfcs/", "third_party/", "_coding-standard/")
OLD_REQUIREMENT = re.compile(
    r"python\s*3?\.?\s*(?:3\.)?1[0-2]\s*(?:\+|or newer|or later)|python3\.1[0-2]\s*(?:\+|or newer)",
    re.IGNORECASE,
)


def declared_floor() -> tuple[int, int]:
    match = DECLARED_FLOOR.search(DEPENDENCIES_CMAKE.read_text(encoding="utf-8"))
    if match is None:
        raise AssertionError(f"{DEPENDENCIES_CMAKE} does not state BPR_PYTHON_MINIMUM_VERSION as MAJOR.MINOR")
    return int(match["major"]), int(match["minor"])


def tracked(*patterns: str) -> list[str]:
    result = subprocess.run(
        ["git", "-C", str(REPOSITORY_ROOT), "ls-files", "-z", "--", *patterns],
        capture_output=True,
        check=True,
    )
    return [name for name in result.stdout.decode("utf-8").split("\0") if name]


def run_as_python(version: tuple[int, int, int], script: str, *arguments: str, stub_modules: tuple[str, ...] = ()):
    """Run `script` as `__main__` with the guard seeing `version`.

    Each name in `stub_modules` is bound to an empty module first, so a script
    whose imports past its guard live outside the checkout still reaches its
    argument parser. The documentation gate imports `board_model` and
    `project_config` from the gitignored, MASK-deployed spec-toolkit-core skill: a
    fresh worktree has no copy, and on Windows the contained row is denied the
    symlink into the MASK store ([[BPR-0873]])."""
    path = str(REPOSITORY_ROOT / script)
    bootstrap = (
        "import runpy, sys, types\n"
        f"for name in {list(stub_modules)!r}: sys.modules[name] = types.ModuleType(name)\n"
        f"sys.version_info = {version + ('final', 0)!r}\n"
        f"sys.argv = {[path, *arguments]!r}\n"
        f"runpy.run_path({path!r}, run_name='__main__')\n"
    )
    return subprocess.run([sys.executable, "-B", "-c", bootstrap], capture_output=True, text=True, timeout=60)


class the_floor_is_stated_once(unittest.TestCase):
    def test_the_declared_floor_is_3_13(self) -> None:
        self.assertEqual(declared_floor(), (3, 13))

    def test_every_interpreter_guard_names_the_declared_floor(self) -> None:
        floor = declared_floor()
        files = tracked("scripts/*.py", "tests/*.py", "packaging/*.py")
        self.assertGreater(len(files), 100, "git ls-files found too few scripts to check")
        offences = []
        guards = 0
        for name in files:
            text = (REPOSITORY_ROOT / name).read_text(encoding="utf-8", errors="surrogateescape")
            for pattern in (GUARD_TUPLE, GUARD_COMPARISON):
                for match in pattern.finditer(text):
                    guards += 1
                    found = (int(match["major"]), int(match["minor"]))
                    if found != floor:
                        line = text.count("\n", 0, match.start()) + 1
                        offences.append(f"{name}:{line}: {match.group(0).strip()} (floor is {floor[0]}.{floor[1]})")
        self.assertGreaterEqual(guards, len(REFUSING_ENTRY_POINTS), "fewer guards found than entry points named here")
        self.assertEqual(offences, [], "\n".join(offences))

    def test_no_cmake_file_names_its_own_python_version(self) -> None:
        offences = []
        for name in tracked("*.cmake", "CMakeLists.txt", "*/CMakeLists.txt"):
            text = (REPOSITORY_ROOT / name).read_text(encoding="utf-8", errors="surrogateescape")
            for match in CMAKE_PYTHON_LITERAL.finditer(text):
                line = text.count("\n", 0, match.start()) + 1
                offences.append(f"{name}:{line}: {match.group(0)} (use ${{BPR_PYTHON_MINIMUM_VERSION}})")
        self.assertEqual(offences, [], "\n".join(offences))


class older_interpreters_are_refused_by_name(unittest.TestCase):
    def assert_refused(self, outcome, script: str, found: str, interpreter: str) -> None:
        self.assertEqual(outcome.returncode, 2, outcome.stderr)
        self.assertEqual(outcome.stdout, "")
        floor = declared_floor()
        self.assertIn(f"{Path(script).name} requires Python {floor[0]}.{floor[1]} or newer", outcome.stderr)
        self.assertIn(f"this is {found} at ", outcome.stderr)
        self.assertIn(interpreter, outcome.stderr)
        self.assertNotIn("Traceback", outcome.stderr)

    def test_each_entry_point_refuses_3_12_with_exit_2(self) -> None:
        for script in REFUSING_ENTRY_POINTS:
            with self.subTest(script=script):
                self.assert_refused(run_as_python((3, 12, 9), script), script, "3.12.9", sys.executable)

    def test_the_floor_itself_is_accepted(self) -> None:
        # The guard lets the floor through to the gate's own argument parser.
        outcome = run_as_python(
            (3, 13, 0),
            "scripts/verify_documentation.py",
            "--help",
            stub_modules=("board_model", "project_config"),
        )
        self.assertEqual(outcome.returncode, 0, outcome.stderr)
        self.assertNotIn("requires Python", outcome.stderr)
        self.assertIn("--root", outcome.stdout)

    def test_a_real_3_12_interpreter_is_refused(self) -> None:
        interpreter = shutil.which("python3.12")
        if interpreter is None:
            self.skipTest("no python3.12 on PATH; the simulated 3.12 case above still ran")
        probe = subprocess.run(
            [interpreter, "-c", "import sys; print('%d.%d.%d' % sys.version_info[:3]); print(sys.executable)"],
            capture_output=True,
            text=True,
            check=True,
        )
        found, executable = probe.stdout.split()
        for script in REFUSING_ENTRY_POINTS:
            with self.subTest(script=script):
                outcome = subprocess.run(
                    [interpreter, "-B", str(REPOSITORY_ROOT / script)], capture_output=True, text=True, timeout=60
                )
                self.assert_refused(outcome, script, found, executable)


class no_live_document_states_an_older_floor(unittest.TestCase):
    def test_live_documents_state_no_3_10_to_3_12_requirement(self) -> None:
        documents = [name for name in tracked("*.md") if not name.startswith(RECORD_PREFIXES)]
        self.assertGreater(len(documents), 20, "git ls-files found too few documents to check")
        offences = []
        for name in documents:
            text = (REPOSITORY_ROOT / name).read_text(encoding="utf-8", errors="surrogateescape")
            for match in OLD_REQUIREMENT.finditer(text):
                line = text.count("\n", 0, match.start()) + 1
                offences.append(f"{name}:{line}: {match.group(0)}")
        self.assertEqual(offences, [], "\n".join(offences))

    def test_the_document_scan_finds_an_old_requirement(self) -> None:
        for sample in ("Python 3.10 or newer", "Python 3.12+", "python3.11 or newer", "PYTHON 3.10+"):
            with self.subTest(sample=sample):
                self.assertIsNotNone(OLD_REQUIREMENT.search(sample))
        for sample in ("Python 3.13 or newer", "Python 3.14+", "Qt 6.10", "3.10:1 contrast"):
            with self.subTest(sample=sample):
                self.assertIsNone(OLD_REQUIREMENT.search(sample))


if __name__ == "__main__":
    unittest.main(testRunner=SkipReportingTestRunner)
