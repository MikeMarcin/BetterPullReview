#!/usr/bin/env python3
"""The Python boundary gate's entry point (RFC-BPR-0135, BPR-2516).

Covers what holds whether or not the cpp-architecture-rules engine is
deployed: without the engine the gate exits 2, names the skill and says to
run `mask repair`, and neither passes nor reports violations. The rules
themselves are covered by the boundary contracts.
"""

from __future__ import annotations

import sys

# The tree's Python floor (BPR_PYTHON_MINIMUM_VERSION, RFC-BPR-0135). Keep this
# block free of syntax newer than the version it refuses, so an older
# interpreter reports the floor instead of failing partway through.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "verify_architecture_boundaries_tests.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import shutil
import subprocess
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

ENTRY = REPOSITORY_ROOT / "scripts" / "verify_architecture_boundaries.py"
RULES = REPOSITORY_ROOT / "scripts" / "architecture_boundaries"


class MissingEngineTests(unittest.TestCase):
    def test_missing_engine_exits_2_naming_the_skill_and_mask_repair(self):
        with contained_temporary_directory() as directory:
            root = Path(directory)
            (root / "scripts").mkdir()
            shutil.copy2(ENTRY, root / "scripts" / ENTRY.name)
            shutil.copytree(RULES, root / "scripts" / RULES.name, ignore=shutil.ignore_patterns("__pycache__"))
            (root / "src" / "core").mkdir(parents=True)
            for gate in ("architecture", "core"):
                with self.subTest(gate):
                    outcome = subprocess.run(
                        [sys.executable, "-B", str(root / "scripts" / ENTRY.name), "--root", str(root), "--gate", gate],
                        capture_output=True,
                        text=True,
                    )
                    self.assertEqual(outcome.returncode, 2, outcome.stderr)
                    self.assertIn("the cpp-architecture-rules skill is not deployed", outcome.stderr)
                    self.assertIn("run `mask repair`", outcome.stderr)
                    self.assertNotIn("violation", outcome.stderr)
                    self.assertEqual(outcome.stdout, "")


if __name__ == "__main__":
    unittest.main()
