#!/usr/bin/env python3
"""The Python boundary gate's entry point (RFC-BPR-0135, BPR-2516).

Covers what holds whether or not the cpp-architecture-rules engine is
deployed: without the engine the gate exits 2, names the skill and says to
run `mask repair`, and neither passes nor reports violations. A build-tree
copy staged for the Windows test container stands in only for the deployment
it was staged from. The rules themselves are covered by the boundary
contracts.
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

import json
import os
import re
import shutil
import subprocess
import unittest
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from skip_report import SkipReportingTestRunner  # noqa: E402
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402
from scripts.verify_architecture_boundaries import STAGE_RECORD, STAGE_VARIABLE, chosen_engine  # noqa: E402

ENTRY = REPOSITORY_ROOT / "scripts" / "verify_architecture_boundaries.py"
RULES = REPOSITORY_ROOT / "scripts" / "architecture_boundaries"
# The deployment, or inside the Windows test container its staged copy.
ENGINE = chosen_engine()
LOCK = REPOSITORY_ROOT / ".mask.lock.json"
SKILL = "cpp-architecture-rules"


def copy_engine(destination: Path) -> None:
    """The deployed engine's files, bytes only: a pinned MASK payload is
    read-only, and a copy that kept its modes could be neither changed nor
    removed."""
    for source in ENGINE.rglob("*"):
        relative = source.relative_to(ENGINE)
        if "__pycache__" in relative.parts or not source.is_file():
            continue
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(source.read_bytes())


def stage(root: Path, *, engine: bool, lock: bool = True) -> None:
    """A checkout holding the entry, the rules, a small tree and, when asked,
    a copy of the deployed engine and the lock."""
    (root / "scripts").mkdir()
    shutil.copy2(ENTRY, root / "scripts" / ENTRY.name)
    shutil.copytree(RULES, root / "scripts" / RULES.name, ignore=shutil.ignore_patterns("__pycache__"))
    (root / "src" / "core").mkdir(parents=True)
    if engine:
        copy_engine(root / ".agents" / "skills" / SKILL)
    if lock:
        shutil.copy2(LOCK, root / LOCK.name)


def run(root: Path, gate: str, stage: Path | None = None) -> subprocess.CompletedProcess[str]:
    environment = {key: value for key, value in os.environ.items() if key != STAGE_VARIABLE}
    if stage is not None:
        environment[STAGE_VARIABLE] = str(stage)
    return subprocess.run(
        [sys.executable, "-B", str(root / "scripts" / ENTRY.name), "--root", str(root), "--gate", gate],
        capture_output=True,
        text=True,
        env=environment,
    )


def stage_command(root: Path, destination: Path) -> subprocess.CompletedProcess[str]:
    environment = {key: value for key, value in os.environ.items() if key != STAGE_VARIABLE}
    return subprocess.run(
        [sys.executable, "-B", str(root / "scripts" / ENTRY.name), "--stage-engine", str(destination)],
        capture_output=True,
        text=True,
        env=environment,
    )


class EngineDeploymentTests(unittest.TestCase):
    """RFC-BPR-0135, AC09: without the pinned engine the gate exits 2, naming
    the skill and `mask repair`; it neither passes nor reports violations."""

    def assert_refused(self, outcome: subprocess.CompletedProcess[str], cause: str) -> None:
        self.assertEqual(outcome.returncode, 2, outcome.stderr)
        self.assertIn(cause, outcome.stderr)
        self.assertIn("cpp-architecture-rules", outcome.stderr)
        self.assertIn("run `mask repair`", outcome.stderr)
        self.assertNotIn("violation", outcome.stderr)
        self.assertEqual(outcome.stdout, "")

    def test_missing_engine_exits_2_naming_the_skill_and_mask_repair(self):
        with contained_temporary_directory() as directory:
            root = Path(directory)
            stage(root, engine=False)
            for gate in ("architecture", "core"):
                with self.subTest(gate):
                    self.assert_refused(run(root, gate), "the cpp-architecture-rules skill is not deployed")

    def test_engine_at_another_version_exits_2(self):
        with contained_temporary_directory() as directory:
            root = Path(directory)
            stage(root, engine=True)
            deployed = root / ".agents" / "skills" / SKILL
            # The pinned copy itself runs the gate (this small tree violates it).
            accepted = run(root, "core")
            self.assertEqual(accepted.returncode, 1, accepted.stderr)
            self.assertNotIn("mask repair", accepted.stderr)
            changes = {
                "a changed file": lambda: (deployed / "SKILL.md").write_bytes((deployed / "SKILL.md").read_bytes() + b"\n"),
                "an extra file": lambda: (deployed / "scripts" / "extra.py").write_text("", encoding="utf-8"),
            }
            for name, change in changes.items():
                with self.subTest(name):
                    shutil.rmtree(deployed)
                    copy_engine(deployed)
                    change()
                    for gate in ("architecture", "core"):
                        self.assert_refused(run(root, gate), "is not the version .mask.lock.json pins")

    def test_lock_without_the_engine_exits_2(self):
        with contained_temporary_directory() as directory:
            root = Path(directory)
            stage(root, engine=True, lock=False)
            self.assert_refused(run(root, "core"), ".mask.lock.json pins no cpp-architecture-rules payload")
            (root / LOCK.name).write_text('{"packages": []}', encoding="utf-8")
            self.assert_refused(run(root, "architecture"), ".mask.lock.json pins no cpp-architecture-rules payload")


class StagedEngineTests(unittest.TestCase):
    """The Windows test container reads the checkout but not the MASK store a
    deployed link points into, so configure stages a verified copy in the
    build tree. Here the store is renamed away after staging, which leaves the
    link as unreadable as the container finds it."""

    def assert_refused(self, outcome: subprocess.CompletedProcess[str], *causes: str) -> None:
        self.assertEqual(outcome.returncode, 2, outcome.stderr)
        for cause in causes:
            self.assertIn(cause, outcome.stderr)
        self.assertIn("run `mask repair`", outcome.stderr)
        self.assertEqual(outcome.stdout, "")

    def deploy(self, directory: Path) -> tuple[Path, Path, Path]:
        """A checkout whose engine is a link into a store, the store, and
        where a build tree would stage it."""
        root = directory / "checkout"
        root.mkdir()
        stage(root, engine=False)
        store = directory / "store" / SKILL
        copy_engine(store)
        link = root / ".agents" / "skills" / SKILL
        link.parent.mkdir(parents=True)
        try:
            os.symlink(store, link, target_is_directory=True)
        except (OSError, NotImplementedError) as error:
            self.skipTest(f"this host cannot make a directory link ({error})")
        return root, store, directory / "build" / "architecture-engine"

    def test_a_stage_stands_in_only_for_the_deployment_it_copied(self):
        with contained_temporary_directory() as directory:
            root, store, destination = self.deploy(Path(directory))
            staged = stage_command(root, destination)
            self.assertEqual(staged.returncode, 0, staged.stderr)
            self.assertTrue((destination / STAGE_RECORD).is_file())
            self.assertTrue((destination / SKILL / "SKILL.md").is_file())
            store.rename(store.with_name("hidden"))
            link = root / ".agents" / "skills" / SKILL

            # The link cannot be read and no stage is named: refused.
            self.assert_refused(run(root, "core"), "cannot be read here")
            # The stage stands in; this small tree violates the core gate.
            for gate in ("architecture", "core"):
                with self.subTest(gate):
                    accepted = run(root, gate, destination)
                    self.assertEqual(accepted.returncode, 1, accepted.stderr)
                    self.assertNotIn("mask repair", accepted.stderr)

            # A stage from another checkout does not.
            record = json.loads((destination / STAGE_RECORD).read_text(encoding="utf-8"))
            other = {**record, "repository_root": str(Path(directory) / "elsewhere")}
            (destination / STAGE_RECORD).write_text(json.dumps(other), encoding="utf-8")
            self.assert_refused(run(root, "core", destination), "cannot be read here", "was staged for")
            (destination / STAGE_RECORD).write_text(json.dumps(record), encoding="utf-8")

            # A changed copy is not the pinned payload.
            skill = destination / SKILL / "SKILL.md"
            original = skill.read_bytes()
            skill.write_bytes(original + b"\n")
            self.assert_refused(run(root, "core", destination), "is not the version .mask.lock.json pins")
            skill.write_bytes(original)

            # A link that now names something else needs a new stage.
            link.unlink()
            os.symlink(Path(directory) / "store" / "elsewhere", link, target_is_directory=True)
            self.assert_refused(run(root, "core", destination), "cannot be read here", "configure again")

            # A deployment that is gone is refused, stage or not.
            link.unlink()
            for stage_named in (None, destination):
                self.assert_refused(run(root, "core", stage_named), "the cpp-architecture-rules skill is not deployed")

    def test_staging_refuses_a_missing_deployment_and_drops_the_old_stage(self):
        with contained_temporary_directory() as directory:
            root, _store, destination = self.deploy(Path(directory))
            self.assertEqual(stage_command(root, destination).returncode, 0)
            (root / ".agents" / "skills" / SKILL).unlink()
            refused = stage_command(root, destination)
            self.assertEqual(refused.returncode, 2, refused.stderr)
            self.assertIn("the cpp-architecture-rules skill is not deployed", refused.stderr)
            self.assertFalse(destination.exists())

    def test_staging_refuses_to_replace_what_it_did_not_make(self):
        with contained_temporary_directory() as directory:
            root, _store, destination = self.deploy(Path(directory))
            destination.mkdir(parents=True)
            (destination / "keep.txt").write_text("not a stage", encoding="utf-8")
            refused = stage_command(root, destination)
            self.assertEqual(refused.returncode, 2, refused.stderr)
            self.assertIn("is not an engine stage", refused.stderr)
            self.assertTrue((destination / "keep.txt").is_file())


class AlwaysPassControlTests(unittest.TestCase):
    """RFC-BPR-0135, AC05: with the checker replaced by one that passes every
    tree, each boundary contract fails."""

    def test_each_contract_fails_with_an_always_passing_checker(self):
        for contract in ("architecture_boundary_tests.py", "core_boundary_tests.py"):
            with self.subTest(contract):
                outcome = subprocess.run(
                    [sys.executable, "-B", str(REPOSITORY_ROOT / "tests" / "scripts" / contract)],
                    capture_output=True,
                    text=True,
                    env={**os.environ, "BPR_BOUNDARY_CHECKER": "always-pass"},
                )
                self.assertNotEqual(outcome.returncode, 0, outcome.stderr[-2000:])
                failed = re.search(r"FAILED \((?:failures|errors)=(\d+)", outcome.stderr)
                self.assertIsNotNone(failed, outcome.stderr[-2000:])
                self.assertGreater(int(failed.group(1)), 5, outcome.stderr[-2000:])


    def test_comment_and_literal_cases_fail_against_the_legacy_views(self):
        # RFC-BPR-0135 AC06: with the lexer views replaced by the former CMake
        # gate's comment stripping, every subcase of the comment and literal
        # cases fails, and each of the five hazards is among the failures.
        outcome = subprocess.run(
            [
                sys.executable,
                "-B",
                str(REPOSITORY_ROOT / "tests" / "scripts" / "architecture_boundary_tests.py"),
                "CommentAndLiteralViewTests",
            ],
            capture_output=True,
            text=True,
            env={**os.environ, "BPR_BOUNDARY_CHECKER": "legacy-views"},
        )
        self.assertNotEqual(outcome.returncode, 0, outcome.stderr[-2000:])
        failed = re.findall(r"^FAIL: (test_[a-z_]+) ", outcome.stderr, flags=re.MULTILINE)
        self.assertEqual(
            sorted(set(failed)),
            [
                "test_block_comment_opener_inside_a_string",
                "test_digit_separators_open_no_character_literal",
                "test_line_comment_opener_inside_a_string",
                "test_raw_strings_end_only_at_their_delimiter",
                "test_unterminated_block_comment_runs_to_the_end_of_the_file",
            ],
            outcome.stderr[-2000:],
        )
        self.assertEqual(len(failed), 16, outcome.stderr[-2000:])
        self.assertNotIn("ERROR:", outcome.stderr, outcome.stderr[-2000:])


if __name__ == "__main__":
    unittest.main(testRunner=SkipReportingTestRunner)
