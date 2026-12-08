#!/usr/bin/env python3
"""Controls for scripts/verify_test_waits.py (RFC-BPR-0136 AC04, BPR-2536)."""

from __future__ import annotations

import contextlib
import io
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from scripts import verify_test_waits  # noqa: E402
from scripts.contained_temporary_support import ContainedTemporaryDirectory  # noqa: E402

WAITS = 'void course()\n{\n\twait_for_state([&] { return done; }, "done");\n}\n'


class TestWaits(unittest.TestCase):
    def setUp(self) -> None:
        # Contained on Windows: mkdtemp's owner-only root is refused there (BPR-0350).
        temporary = ContainedTemporaryDirectory(prefix="bpr-test-waits-")
        self.addCleanup(temporary.cleanup)
        self.root = temporary.path
        (self.root / "tests/end_to_end").mkdir(parents=True)
        (self.root / "tests/support").mkdir(parents=True)
        self.write("tests/end_to_end/good_course.cpp", WAITS)
        # The helper's own 1 ms pause is the one exempt sleep.
        self.write("tests/support/wait_for_state.hpp", "QThread::msleep(1);\n")
        self.write("tests/end_to_end/old_course.cpp", "QThread::msleep(5);\nvoid wait_for(const std::function<bool()>& a)\n{\n}\n")
        verify_test_waits.write_ratchet(self.root, verify_test_waits.scan(self.root))

    def write(self, relative: str, text: str) -> None:
        (self.root / relative).write_text(text, encoding="utf-8")

    def run_check(self, *extra: str) -> tuple[int, str]:
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = verify_test_waits.main(["--root", str(self.root), *extra])
        return code, out.getvalue()

    def test_accepts_the_tree_with_its_ratchet(self) -> None:
        code, out = self.run_check()
        self.assertEqual(code, 0, out)
        self.assertIn("TEST_WAITS_OK", out)

    def test_refuses_a_write_lock_without_busy_timeout(self) -> None:
        self.write("tests/end_to_end/new_course.cpp", 'sqlite3_exec(raw, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);\n')
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("new_course.cpp: lock_without_timeout 1 > ratchet 0", out)

    def test_accepts_a_write_lock_with_busy_timeout(self) -> None:
        self.write("tests/end_to_end/new_course.cpp", 'sqlite3_busy_timeout(raw, 5000);\nsqlite3_exec(raw, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr);\n')
        code, out = self.run_check()
        self.assertEqual(code, 0, out)

    def test_refuses_a_new_fixed_sleep_wait(self) -> None:
        for sleep in ("std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });", "QThread::msleep(50);", "QTest::qWait(50);"):
            with self.subTest(sleep=sleep):
                self.write("tests/end_to_end/good_course.cpp", WAITS + sleep + "\n")
                code, out = self.run_check()
                self.assertEqual(code, 1, out)
                self.assertIn("good_course.cpp: fixed_sleep 1 > ratchet 0", out)

    def test_refuses_a_new_sleep_in_a_ratcheted_file(self) -> None:
        self.write("tests/end_to_end/old_course.cpp", "QThread::msleep(5);\nQThread::msleep(6);\nvoid wait_for(const std::function<bool()>& a)\n{\n}\n")
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("old_course.cpp: fixed_sleep 2 > ratchet 1", out)

    def test_refuses_a_new_local_wait_for(self) -> None:
        for helper in ("void wait_for(const std::function<bool()>& a, const char* m)\n{\n}\n", "const auto wait_for = [&](auto aCondition) {};\n"):
            with self.subTest(helper=helper):
                self.write("tests/end_to_end/good_course.cpp", WAITS + helper)
                code, out = self.run_check()
                self.assertEqual(code, 1, out)
                self.assertIn("good_course.cpp: local_wait_for 1 > ratchet 0", out)

    def test_a_ratchet_that_shrank_below_its_entry_must_be_lowered(self) -> None:
        self.write("tests/end_to_end/old_course.cpp", WAITS)
        code, out = self.run_check()
        self.assertEqual(code, 1, out)
        self.assertIn("lower the ratchet", out)
        code, out = self.run_check("--update")
        self.assertEqual(code, 0, out)
        self.assertNotIn("old_course.cpp", (self.root / verify_test_waits.RATCHET).read_text(encoding="utf-8"))

    def test_update_never_raises_or_adds(self) -> None:
        self.write("tests/end_to_end/good_course.cpp", WAITS + "QThread::msleep(5);\n")
        code, out = self.run_check("--update")
        self.assertEqual(code, 1, out)
        self.assertNotIn("good_course.cpp", (self.root / verify_test_waits.RATCHET).read_text(encoding="utf-8"))

    def test_the_tree_matches_its_ratchet(self) -> None:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = verify_test_waits.main(["--root", str(ROOT)])
        self.assertEqual(code, 0, out.getvalue())


if __name__ == "__main__":
    unittest.main()
