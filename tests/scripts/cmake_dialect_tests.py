#!/usr/bin/env python3
"""The CMake-dialect translator reproduces what the real cmake produced.

``tests/scripts/cmake_dialect_vectors.json`` was written by
``tests/scripts/generate_cmake_dialect_vectors.py`` from ``cmake -P`` (its
version is recorded in the file); this test holds
``scripts/architecture_boundaries/cmake_dialect.py`` to every vector, so the
faithful port of the boundary gates (RFC-BPR-0135) reads patterns, lists and
``file(STRINGS)`` as CMake does. It needs no cmake to run.
"""

from __future__ import annotations

import sys

# The tree's Python floor (BPR_PYTHON_MINIMUM_VERSION, RFC-BPR-0135). Keep this
# block free of syntax newer than the version it refuses, so an older
# interpreter reports the floor instead of failing partway through.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "cmake_dialect_tests.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import importlib.util
import json
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
# Loaded by path: the translator needs neither cmake nor the rules engine.
_SPEC = importlib.util.spec_from_file_location(
    "cmake_dialect", REPOSITORY_ROOT / "scripts" / "architecture_boundaries" / "cmake_dialect.py"
)
cmake_dialect = importlib.util.module_from_spec(_SPEC)
sys.modules["cmake_dialect"] = cmake_dialect
_SPEC.loader.exec_module(cmake_dialect)

sys.path.insert(0, str(Path(__file__).resolve().parent))
from boundary_legacy_views import strip_block_comments  # noqa: E402

VECTORS = json.loads((REPOSITORY_ROOT / "tests" / "scripts" / "cmake_dialect_vectors.json").read_text(encoding="utf-8"))
SEPARATOR = VECTORS["separator"]


def items(values: list[str]) -> str:
    return "".join(SEPARATOR + value for value in values)


def evaluate(vector: dict, *, prefilter: bool) -> str:
    operation = vector["operation"]
    pattern = vector["pattern"]
    text = vector["input"]
    if operation == "MATCHES":
        found = cmake_dialect.compile(pattern).search(text, prefilter=prefilter)
        if found is None:
            return "0" + SEPARATOR * 10
        return "1" + "".join(SEPARATOR + found.group(number) for number in range(10))
    if operation == "MATCH":
        found = cmake_dialect.compile(pattern).search(text, prefilter=prefilter)
        return "" if found is None else found.group(0)
    if operation == "MATCHALL":
        return cmake_dialect.compile(pattern).matchall(text, prefilter=prefilter)
    if operation == "REPLACE":
        return cmake_dialect.compile(pattern).replace(text, vector["replacement"], prefilter=prefilter)
    if operation == "LIST":
        return items(cmake_dialect.expand_list(text, keep_empty=True))
    if operation == "LENGTH":
        return str(len(cmake_dialect.expand_list(text, keep_empty=True)))
    if operation == "ARGN":
        return cmake_dialect.join_message(text)
    if operation == "STRINGS":
        return items(cmake_dialect.file_strings(text))
    if operation == "STRIP":
        return cmake_dialect.strip(text)
    if operation == "TOUPPER":
        return cmake_dialect.to_upper(text)
    if operation == "BLOCKS":
        # The gate's former comment stripping, now only the legacy-views
        # control (boundary_legacy_views.py).
        return strip_block_comments(text)
    raise AssertionError(f"unknown operation {operation}")


class CMakeDialectVectorTests(unittest.TestCase):
    def test_every_vector_matches_cmake(self) -> None:
        self.assertGreater(len(VECTORS["vectors"]), 50)
        for prefilter in (True, False):
            for vector in VECTORS["vectors"]:
                with self.subTest(prefilter=prefilter, **{key: vector[key] for key in ("operation", "pattern", "input")}):
                    self.assertEqual(evaluate(vector, prefilter=prefilter), vector["output"])

    def test_every_operation_is_covered(self) -> None:
        operations = {vector["operation"] for vector in VECTORS["vectors"]}
        self.assertEqual(
            operations,
            {"MATCHES", "MATCH", "MATCHALL", "REPLACE", "LIST", "LENGTH", "ARGN", "STRINGS", "STRIP", "TOUPPER", "BLOCKS"},
        )


class CMakeDialectTranslationTests(unittest.TestCase):
    def test_dialect_traits_translate(self) -> None:
        self.assertEqual(cmake_dialect.translate("a$"), r"a\Z")
        self.assertEqual(cmake_dialect.translate("a{2}"), r"a\{2\}")
        self.assertEqual(cmake_dialect.translate("[\\]"), r"[\\]")
        self.assertEqual(cmake_dialect.translate("\\d"), "d")

    def test_refused_patterns_raise(self) -> None:
        for pattern in ("(", "a)", "[a", "*a", "a**", "\\"):
            with self.subTest(pattern=pattern), self.assertRaises(cmake_dialect.CMakeRegexError):
                cmake_dialect.compile(pattern)

    def test_required_literal_is_sound(self) -> None:
        self.assertEqual(cmake_dialect.compile("(^|[^A-Za-z0-9_])QProcess([^A-Za-z0-9_]|$)").literal, "QProcess")
        self.assertEqual(cmake_dialect.compile("add_subdirectory\\([ \t]*git").literal, "add_subdirectory(")
        self.assertEqual(cmake_dialect.compile("ab?c").literal, "a")
        self.assertEqual(cmake_dialect.compile("a|bcd").literal, "")
        self.assertEqual(cmake_dialect.compile("x(abc)+y").literal, "abc")
        self.assertEqual(cmake_dialect.compile("(abc)*").literal, "")

    def test_any_of_literals_are_sound(self) -> None:
        self.assertEqual(cmake_dialect.compile("(abc|de)f?").any_of, ("abc", "de"))
        self.assertEqual(cmake_dialect.compile("(^|[^a-z])(fork|exec)[(]").any_of, ("fork", "exec"))
        self.assertEqual(cmake_dialect.compile("x(ab|c*)").any_of, ("x",))
        self.assertEqual(cmake_dialect.compile("(ab|c*)").any_of, ())
        self.assertEqual(cmake_dialect.compile("(ab)?cd|e+").any_of, ("cd", "e"))
        patterns = {vector["pattern"] for vector in VECTORS["vectors"] if vector["pattern"]}
        patterns |= {"(NSTask|(^|[^A-Za-z0-9_])(_?w?system|fork)[ \t]*\\()", "a(b|cd)+e", "(x|y)(zz|w)"}
        texts = [vector["input"] for vector in VECTORS["vectors"]]
        texts += ["fork (", " _wsystem(", "NSTask", "abcdcde", "xzz yw", "e", "cd"]
        for pattern in sorted(patterns):
            try:
                regex = cmake_dialect.compile(pattern)
            except cmake_dialect.CMakeRegexError:
                continue
            for text in texts:
                with self.subTest(pattern=pattern, text=text):
                    for found in regex.iterate(text, prefilter=False):
                        if regex.any_of:
                            self.assertTrue(any(literal in found.group(0) for literal in regex.any_of))
                    self.assertEqual(regex.search(text, prefilter=True), regex.search(text, prefilter=False))

    def test_plain_patterns_iterate_as_cmake_steps(self) -> None:
        """A pattern with no ``^`` that cannot match empty runs through
        ``finditer`` and ``sub``; each must agree with CMake's own stepping."""
        patterns = {vector["pattern"] for vector in VECTORS["vectors"] if vector["operation"] in ("MATCHALL", "REPLACE")}
        patterns |= {"[ \t\r\n]+", "//[^\r\n]*", '"([^"\\\\\n]|\\\\.)*"', "(a)(b)?c", "x$", "[^;]+;", "(ab|a)(c|bcd)"}
        inputs = [vector["input"] for vector in VECTORS["vectors"]]
        inputs += ["", "abc ac\tabcd  x\r\n// y\n\"q\\\"r\"z", "a;b;;c;x", "abcd abc x"]
        replacements = ("", " ", "<\\0>", "[\\1|\\2]", "\\\\n\\n", "\\9")
        plain = 0
        for pattern in sorted(patterns):
            fast = cmake_dialect.Regex(pattern)
            if not fast._plain:
                continue
            plain += 1
            stepping = cmake_dialect.Regex(pattern)
            stepping._plain = False
            for text in inputs:
                with self.subTest(pattern=pattern, text=text):
                    self.assertEqual(fast.matchall(text, prefilter=False), stepping.matchall(text, prefilter=False))
                    for replacement in replacements:
                        self.assertEqual(
                            fast.replace(text, replacement, prefilter=False),
                            stepping.replace(text, replacement, prefilter=False),
                        )
        self.assertGreater(plain, 5)
        for pattern in ("a*", "x|", "(^|y)z", "$"):
            with self.subTest(not_plain=pattern):
                self.assertFalse(cmake_dialect.Regex(pattern)._plain)

    def test_caret_after_consumption_falls_back_to_slicing(self) -> None:
        regex = cmake_dialect.compile("x(^|y)z")
        self.assertEqual(regex.matchall("xz"), "")
        self.assertEqual(regex.matchall("xyzxyz"), "xyz;xyz")


if __name__ == "__main__":
    unittest.main()
