#!/usr/bin/env python3
"""The equality record's recognisers accept D1-D4 and nothing else (RFC-BPR-0135).

Most cases compare made-up runs; two run the real CMake core script through
the capture wrapper. Needs Python 3.13, cmake and the deployed
cpp-architecture-rules skill.
"""

from __future__ import annotations

import sys

# The tree's Python floor (BPR_PYTHON_MINIMUM_VERSION, RFC-BPR-0135). Keep this
# block free of syntax newer than the version it refuses, so an older
# interpreter reports the floor instead of failing partway through.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "boundary_equality_tests.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import boundary_equality as eq  # noqa: E402
from boundary_checker_support import write_tree  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

ROOT = "/staged/tree"
MISSING = "required file is missing: src/adapters/github/CMakeLists.txt"
READ_ERROR = (
    "CMake Error at /checkout/cmake/VerifyArchitectureBoundaries.cmake:120 (file):\n"
    "  file failed to open for reading (No such file or directory):\n\n"
    f"    {ROOT}/src/adapters/github/CMakeLists.txt\n"
)
SUBSTRING_ERROR = (
    "CMake Error at /checkout/cmake/VerifyArchitectureBoundaries.cmake:4040 (string):\n"
    "  string begin index: -1 is out of range 0 - 812\n"
)


def cmake_run(messages, *, count=None, ended="end", command="", text="", code=1):
    return eq.CmakeRun(list(messages), count, ended, command, text, code)


def python_run(messages, *, failures=(), code=None):
    if code is None:
        code = 2 if failures else (1 if messages else 0)
    return eq.PythonRun(list(messages), list(failures), code, "<memory>")


def compare(gate, cmake, python, files=None, rerun_lf=None):
    return eq.compare(gate, cmake, python, cmake_root=ROOT, read=files or {}, rerun_lf=rerun_lf)


class RecogniserTests(unittest.TestCase):
    def test_identical_sets_need_no_declaration(self) -> None:
        verdict = compare("architecture", cmake_run(["a", "b"], count=2), python_run(["b", "a"]))
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.declared, [])

    def test_absolute_paths_are_compared_below_each_root(self) -> None:
        verdict = compare(
            "core",
            cmake_run([f"file stream acquisition in {ROOT}/src/core/a.cpp"], ended="first-fatal"),
            python_run(["file stream acquisition in <memory>/src/core/a.cpp"]),
        )
        self.assertTrue(verdict.ok, verdict.problems)

    def test_d1_is_the_count_of_split_messages(self) -> None:
        verdict = compare("architecture", cmake_run(["x;y", "z"], count=3), python_run(["x;y", "z"]))
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.labels(), ["D1"])

    def test_a_count_off_by_anything_else_fails(self) -> None:
        verdict = compare("architecture", cmake_run(["x", "z"], count=3), python_run(["x", "z"]))
        self.assertFalse(verdict.ok)

    def test_d2_is_a_superset_naming_the_missing_file(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["a"], ended="error", command="file", text=READ_ERROR),
            python_run(["a", MISSING, "later"]),
        )
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.labels(), ["D2"])

    def test_d2_without_everything_the_script_said_fails(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["a"], ended="error", command="file", text=READ_ERROR),
            python_run([MISSING, "later"]),
        )
        self.assertFalse(verdict.ok)

    def test_d2_needs_the_file_to_be_missing(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["a"], ended="error", command="file", text=READ_ERROR),
            python_run(["a", MISSING]),
            files={"src/adapters/github/CMakeLists.txt": ""},
        )
        self.assertFalse(verdict.ok)

    def test_a_command_error_that_is_not_a_missing_file_is_undeclared(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["anchor missing"], ended="error", command="string", text=SUBSTRING_ERROR),
            python_run(["anchor missing", "a later rule"]),
        )
        self.assertFalse(verdict.ok)
        self.assertIn("not a missing file", verdict.problems[0])
        self.assertIn("superset", verdict.problems[0])

    def test_a_command_error_with_identical_sets_is_a_note(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["anchor missing"], ended="error", command="string", text=SUBSTRING_ERROR),
            python_run(["anchor missing"]),
        )
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.declared, [])
        self.assertIn("string error", verdict.notes[0])

    def test_a_command_error_where_python_passes_fails(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run([], ended="error", command="string", text=SUBSTRING_ERROR),
            python_run([]),
        )
        self.assertFalse(verdict.ok)

    def test_d3_reruns_the_script_over_lf(self) -> None:
        files = {"src/a.cpp": "x\r\n"}
        verdict = compare(
            "architecture",
            cmake_run(["cr only"], count=1),
            python_run(["lf"]),
            files=files,
            rerun_lf=lambda: cmake_run(["lf"], count=1),
        )
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.labels(), ["D3"])

    def test_d3_needs_crlf_in_the_tree(self) -> None:
        verdict = compare(
            "architecture",
            cmake_run(["cr only"], count=1),
            python_run(["lf"]),
            files={"src/a.cpp": "x\n"},
            rerun_lf=lambda: cmake_run(["lf"], count=1),
        )
        self.assertFalse(verdict.ok)

    def test_d4_allows_more_after_the_core_scripts_first_violation(self) -> None:
        verdict = compare("core", cmake_run(["first"], ended="first-fatal"), python_run(["first", "second"]))
        self.assertTrue(verdict.ok, verdict.problems)
        self.assertEqual(verdict.labels(), ["D4"])

    def test_d4_needs_the_first_violation_first(self) -> None:
        verdict = compare("core", cmake_run(["first"], ended="first-fatal"), python_run(["second", "first"]))
        self.assertFalse(verdict.ok)

    def test_d4_does_not_cover_the_architecture_gate(self) -> None:
        verdict = compare("architecture", cmake_run(["first"], count=1), python_run(["first", "second"]))
        self.assertFalse(verdict.ok)

    def test_an_extra_violation_without_a_stop_is_undeclared(self) -> None:
        verdict = compare("core", cmake_run([], ended="end", code=0), python_run(["new"]))
        self.assertFalse(verdict.ok)

    def test_an_incomplete_python_check_always_fails(self) -> None:
        verdict = compare("core", cmake_run([], ended="end", code=0), python_run([], failures=["unreadable"]))
        self.assertFalse(verdict.ok)


class ScriptStopTests(unittest.TestCase):
    """A CMake command error in a ported rule (``string(SUBSTRING)`` out of
    range) stops that rule; it never lets the rule pass silently."""

    def run_rule(self, says_first: bool):
        eq._engine()
        from architecture_boundaries.gate import Registry, ScriptStop
        from cpp_architecture_rules import harness
        from cpp_architecture_rules.engine import RuleSet

        registry = Registry()

        @registry.rule("test.stops")
        def stops(g):
            if says_first:
                yield "the anchor is missing"
            raise ScriptStop("string(SUBSTRING) -1 4 of 10 bytes")

        rules = RuleSet("test", ("src",))
        rules.extend(registry.rules)
        return harness.run_check(rules, {"src/a.cpp": ""})

    def test_after_a_violation_the_rule_stops_and_the_run_reports_it(self) -> None:
        outcome = self.run_rule(says_first=True)
        self.assertEqual(outcome.returncode, 1)
        self.assertEqual([v.message for v in outcome.result.violations], ["the anchor is missing"])

    def test_before_any_violation_the_run_is_incomplete(self) -> None:
        outcome = self.run_rule(says_first=False)
        self.assertEqual(outcome.returncode, 2)
        self.assertIn("rule test.stops raised ScriptStop", outcome.result.failures[0])


class CoreScriptTests(unittest.TestCase):
    """The real core script through the capture wrapper."""

    def compare_tree(self, files: dict[str, str]) -> eq.TreeRecord:
        with contained_temporary_directory() as temporary:
            root = Path(temporary) / "tree"
            root.mkdir()
            write_tree(root, files)
            return eq.compare_disk_tree("core", root)

    def test_a_generator_expression_with_a_parenthesis_is_d4(self) -> None:
        record = self.compare_tree(
            {
                "src/core/policy.cpp": "struct identity {};\n",
                "src/core/CMakeLists.txt": (
                    "target_link_libraries(better_pull_review_core PRIVATE glaze::glaze $<$<BOOL:ON>:fm(t)> Qt6::Core)\n"
                ),
            }
        )
        for setting, verdict in record.prefilter.items():
            with self.subTest(prefilter=setting):
                self.assertEqual(verdict["problems"], [])
                self.assertEqual(len(verdict["declared"]), 2, verdict["declared"])
                self.assertTrue(all(entry.startswith("D4:") for entry in verdict["declared"]))

    def test_the_capture_keeps_each_message_byte_for_byte(self) -> None:
        with contained_temporary_directory() as temporary:
            root = Path(temporary) / "tree"
            root.mkdir()
            write_tree(root, {"src/core/a.cpp": "#include <QString>\n"})
            run = eq.run_cmake("core", root)
        self.assertEqual(run.ended, "first-fatal")
        self.assertEqual(run.messages, ["Functional-core boundary violation in src/core/a.cpp: #[ \t]*include[ \t]*[<\"]Q"])


if __name__ == "__main__":
    unittest.main()
