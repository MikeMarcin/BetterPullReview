#!/usr/bin/env python3
"""Exercise complete-suite verdicts, timing interpretation and GUI scheduling."""
from __future__ import annotations

from contextlib import redirect_stdout
import io
from datetime import timedelta
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from contained_temporary_support import ContainedTemporaryDirectory
import run_test_suite as suite
import release_phase_ledger as ledger
from skip_report import SkipReportingTestRunner

class SuiteRunnerTests(unittest.TestCase):
    def setUp(self):
        # Mocked CTest tests exercise admission independently of filesystem sealing.
        self.inputs = patch.object(suite, "bootstrap_inputs", return_value="fixture-identity")
        self.inputs.start()
        self.addCleanup(self.inputs.stop)

    @unittest.skipIf(sys.platform == "win32", "the dev jobserver uses Unix file locks")
    def test_inherited_jobserver_still_locks_the_tree_and_drops_jobs(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary).resolve()
            ninja = root / "ninja"
            ninja.write_text(f"""#!{sys.executable}
import fcntl, os, sys
from pathlib import Path
assert sys.argv[1:] == ["-C", str(Path.cwd()), "target"]
assert os.environ["BPR_BUILD_LOCK_HELD"] == str(Path.cwd())
assert os.environ["MAKEFLAGS"] == "--jobserver-auth=fifo:parent"
with open(".bpr-build.lock", "a") as lock:
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit(0)
    sys.exit("the build ran without holding the lock")
""")
            ninja.chmod(0o755)
            env = {**os.environ, "MAKEFLAGS": "--jobserver-auth=fifo:parent", "BPR_NINJA": str(ninja)}
            env.pop("BPR_BUILD_LOCK_HELD", None)
            command = [sys.executable, str(ROOT / "scripts/jobserver_ninja.py"), "-C", str(root), "-j", "8", "-j4", "target"]
            subprocess.run(command, cwd=root, env=env, check=True, timeout=10)
            import fcntl
            with (root / ".bpr-build.lock").open("a") as held:
                fcntl.flock(held, fcntl.LOCK_EX)
                subprocess.run(command, cwd=root, env={**env, "BPR_BUILD_LOCK_HELD": str(root)}, check=True, timeout=10)

    def test_source_only_request_validation_never_invokes_native_work(self):
        with patch.object(suite, "run_suite", side_effect=AssertionError("native work started")), \
             patch.object(suite.subprocess, "run", side_effect=AssertionError("child started")):
            for profile, scopes in (("normal", ["routine"]), ("debug-residual", ["incremental"]), ("comprehensive", ["broad"])):
                with self.subTest(profile=profile):
                    arguments = ["run_test_suite.py", "--validate-request", "--profile", profile,
                                 "--change-scope", scopes[0], "--include-tests-regex", "^patch$"]
                    with patch.object(sys, "argv", arguments), redirect_stdout(io.StringIO()) as output:
                        self.assertEqual(suite.main(), 0)
                    result = json.loads(output.getvalue())
                    self.assertFalse(result["qualification_started"])
                    self.assertNotIn("selected", result)
            for groups, scopes, expression in ((["typo"], ["routine"], None), ([], ["routine", "ui"], None),
                                               ([], ["incremental"], None), ([], ["routine"], "[")):
                with self.subTest(groups=groups, scopes=scopes, expression=expression):
                    with self.assertRaises(ValueError):
                        suite.validate_request("normal", groups, scopes, expression)
        with ContainedTemporaryDirectory() as temporary:
            output = Path(temporary) / "not-created"
            arguments = ["run_test_suite.py", "--validate-request", "--output-dir", str(output)]
            with patch.object(sys, "argv", arguments), patch.object(sys, "stderr", io.StringIO()), self.assertRaises(SystemExit):
                suite.main()
            self.assertFalse(output.exists())

    def test_failure_priority_preserves_normal_order_and_dependency_fixture_closure(self):
        with ContainedTemporaryDirectory() as temporary:
            previous = Path(temporary) / "previous.json"
            names = ["earlier_pass", "setup", "failed", "cleanup", "dependent", "later_pass"]
            manifest = {"tests": [{"name": name} for name in names]}
            for index, key in ((1, "FIXTURES_SETUP"), (2, "FIXTURES_REQUIRED"), (3, "FIXTURES_CLEANUP")):
                manifest["tests"][index]["properties"] = [{"name": key, "value": ["native-state"]}]
            manifest["tests"][4]["properties"] = [{"name": "DEPENDS", "value": ["failed"]}]
            previous.write_text(json.dumps({"schema": "bpr.test-timings.v1", "preset": "fixture", "tests": [
                {"name": name, "status": "failed" if name == "failed" else "passed"} for name in reversed(names)]}))
            plan = suite.failure_priority(manifest, names, "fixture", previous)
            self.assertEqual(plan["previous_failures"], ["failed"])
            self.assertEqual(plan["first"], names[1:5])
            self.assertEqual(plan["remaining"], ["earlier_pass", "later_pass"])
            self.assertEqual(len(plan["previous_sha256"]), 64)
            with self.assertRaisesRegex(ValueError, "split"):
                suite.failure_priority(manifest, [name for name in names if name != "cleanup"], "fixture", previous)
            with self.assertRaisesRegex(ValueError, "not selected"):
                suite.failure_priority(manifest, [name for name in names if name != "failed"], "fixture", previous)
            with self.assertRaisesRegex(ValueError, "same preset"):
                suite.failure_priority(manifest, names, "other", previous)
            previous.write_text(json.dumps({"schema": "bpr.test-timings.v1", "preset": "fixture", "tests": [
                {"name": name, "status": "failed" if name in {"failed", "later_pass"} else "passed"} for name in reversed(names)]}))
            multiple = suite.failure_priority(manifest, names, "fixture", previous)
            self.assertEqual(multiple["previous_failures"], ["failed", "later_pass"])
            self.assertEqual(multiple["first"], names[1:])
            self.assertEqual(multiple["remaining"], ["earlier_pass"])
            previous.write_text(json.dumps({"schema": "bpr.test-timings.v1", "preset": "fixture", "tests": [
                {"name": name, "status": "passed"} for name in names]}))
            no_failures = suite.failure_priority(manifest, names, "fixture", previous)
            self.assertEqual(no_failures["first"], [])
            self.assertEqual(no_failures["remaining"], names)
            previous.write_text(json.dumps({"schema": "bpr.test-timings.v1", "preset": "fixture", "tests": [
                {"name": "failed", "status": "failed"}, {"name": "failed", "status": "passed"}]}))
            with self.assertRaisesRegex(ValueError, "Duplicate"):
                suite.failure_priority(manifest, names, "fixture", previous)

    def test_real_failure_first_keeps_collect_all_coverage_and_native_cleanup(self):
        for repaired in (False, True):
            with self.subTest(repaired=repaired), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                worker = root / "worker.py"
                worker.write_text('''from pathlib import Path
import sys
root=Path(__file__).parent
name=sys.argv[1]
with (root/'order').open('a') as output: output.write(name+'\\n')
if name == 'setup': (root/'fixture').write_text('ready')
if name == 'failed':
    assert (root/'fixture').read_text() == 'ready'
    if (root/'fail').exists(): raise SystemExit(3)
if name == 'cleanup': (root/'fixture').unlink()
''')
                names = ["earlier_pass", "setup", "failed", "cleanup", "later_pass"]
                cmake = ['cmake_minimum_required(VERSION 3.24)', 'project(FailurePriority NONE)', 'enable_testing()']
                for name in names:
                    cmake.append(f'add_test(NAME {name} COMMAND "{Path(sys.executable).as_posix()}" "{worker.as_posix()}" {name})')
                cmake += ['set_tests_properties(setup PROPERTIES FIXTURES_SETUP state)',
                          'set_tests_properties(failed PROPERTIES FIXTURES_REQUIRED state)',
                          'set_tests_properties(cleanup PROPERTIES FIXTURES_CLEANUP state)']
                (root / "CMakeLists.txt").write_text("\n".join(cmake) + "\n")
                (root / "CMakePresets.json").write_text(json.dumps({"version": 3,
                    "configurePresets": [{"name": "fixture", "generator": "Ninja", "binaryDir": "${sourceDir}/build"}],
                    "testPresets": [{"name": "fixture", "configurePreset": "fixture"}]}))
                subprocess.run(["cmake", "--preset", "fixture"], cwd=root, check=True, capture_output=True)
                previous = root / "previous.json"
                previous.write_text(json.dumps({"schema": "bpr.test-timings.v1", "preset": "fixture", "tests": [
                    {"name": name, "status": "failed" if name == "failed" else "passed"} for name in names]}))
                if not repaired:
                    (root / "fail").touch()
                output = root / "results"
                with redirect_stdout(io.StringIO()):
                    code = suite.run_suite("fixture", 4, output, root=root, failures_first=previous)
                order = (root / "order").read_text().splitlines()
                self.assertEqual(order[:3], ["setup", "failed", "cleanup"])
                self.assertCountEqual(order[3:], ["earlier_pass", "later_pass"])
                self.assertCountEqual(order, names)
                self.assertFalse((root / "fixture").exists())
                self.assertEqual(code == 0, repaired)
                report = json.loads((output / "timings.json").read_text())
                self.assertTrue(report["complete"])
                self.assertTrue(report["full_graph_selected"])
                self.assertEqual(report["counts"], {"passed": 5} if repaired else {"passed": 4, "failed": 1})
                self.assertEqual([b["name"] for b in report["batches"]], ["previous-failures", "remaining"])
                for batch in report["batches"]:
                    self.assertIn("--tests-from-file", batch["command"])
                    self.assertNotIn("--tests-regex", batch["command"])
                    self.assertEqual(Path(batch["selection_file"]).read_text().splitlines(), batch["selected"])
                self.assertEqual(len(suite.read_junit(output / "junit.xml", 0)["tests"]), 5)
                self.assertEqual(report["missing"], [])
                self.assertTrue((output / "previous-failures-ctest.log").is_file())
                self.assertTrue((output / "remaining-ctest.log").is_file())

    def test_failure_first_continues_after_missing_batch_report_but_never_passes(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            calls = []
            def run(command, **kwargs):
                calls.append(command)
                if len(calls) == 2:
                    Path(command[command.index("--output-junit") + 1]).write_text('<testsuite><testcase name="rest"/></testsuite>')
                return subprocess.CompletedProcess(command, 0)
            with patch.object(suite.subprocess, "run", side_effect=run):
                report, code = suite.run_failure_first_batches("ctest", "fixture", 4, root, root,
                    {"first": ["failed"], "remaining": ["rest"]}, [])
            self.assertNotEqual(code, 0)
            self.assertEqual(len(calls), 2)
            self.assertFalse(report["batches"][0]["complete"])
            self.assertIn("diagnostic_error", report["batches"][0])
            self.assertEqual([row["name"] for row in report["tests"]], ["rest"])

    def test_bootstrap_reuse_rejects_stale_missing_failed_and_interrupted_proof(self):
        names = sorted(suite.TOOLING_PREFLIGHT)
        valid = dict(invocation_id="live", input_identity="same", expected=names,
                     passed=True, complete=True, ctest_exit_code=0,
                     results={"counts": {"passed": len(names)}, "tests": [{"name": n, "status": "passed"} for n in names]})
        self.assertEqual(suite.reusable_bootstrap(valid, "live", "same"), names)
        for changed in ({"invocation_id": "previous"}, {"input_identity": "changed"},
                        {"passed": False}, {"complete": False}, {"ctest_exit_code": 8},
                        {"expected": names + ["unknown"]}, {"expected": names + names},
                        {"results": {"counts": {"skipped": 3}, "tests": []}}):
            with self.subTest(changed=changed):
                self.assertEqual(suite.reusable_bootstrap({**valid, **changed}, "live", "same"), [])
        self.assertEqual(suite.reusable_bootstrap(None, "live", "same"), [])
        self.assertEqual(suite.reusable_bootstrap(valid, "live", None), [])

    def test_profiles_preserve_heavy_claims_and_escalate_unclassified_risk(self):
        definition = json.loads((ROOT / "tests/release_test_profiles.json").read_text())
        heavy = [name for group in definition["groups"] for name in group["tests"]]
        names = ["new_unclassified_row", "application_device_authorization_refresh", *heavy]
        normal = suite.select_profile(names, "normal", [], ["routine"])
        self.assertEqual(normal["selected"], names[:2])
        self.assertEqual(set(normal["selected"]) | {name for group in normal["omitted_heavy"] for name in group["tests"]}, set(names))
        self.assertIn("diagnostic_context_age", next(group for group in normal["omitted_heavy"] if group["id"] == "diagnostic-age")["tests"])
        device = suite.select_profile(names, "normal", [], ["device"])
        self.assertIn("application_device_binding_launch_renewal", device["selected"])
        self.assertNotIn("diagnostic_context_age", device["selected"])
        for scope in ("qt", "toolchain", "platform", "ownership", "broad", "unknown"):
            selected = suite.select_profile(names, "normal", [], [scope])
            self.assertEqual(selected["effective"], "comprehensive")
            self.assertEqual(selected["selected"], names)
        for profile, groups, scopes in (("normal", [], []), ("heavy", [], []),
                                       ("normal", ["typo"], ["routine"]), ("normal", [], ["typo"]),
                                       ("normal", [], ["routine", "device"])):
            with self.subTest(profile=profile, groups=groups, scopes=scopes), self.assertRaises(ValueError):
                suite.select_profile(names, profile, groups, scopes)

    def test_debug_release_filters_after_scope_expansion_and_focused_inclusion(self):
        definition = json.loads((ROOT / "tests/release_test_profiles.json").read_text())
        names = list(dict.fromkeys(definition["debug_baseline"] + [name for group in definition["groups"] for name in group["tests"]]))
        manifest = {"tests": [{"name": name} for name in names]}
        self.assertEqual(len(suite.DEBUG_TIMINGS), 8)
        for profile, scope in (("debug-residual", "storage"), ("debug-residual", "broad"), ("comprehensive", "routine")):
            with self.subTest(profile=profile, scope=scope):
                selected = suite.select_profile(names, profile, [], [scope])
                original = set(selected["selected"])
                rows = suite.final_selection(selected, manifest, "^core_diff_compute_benchmark$", None, profile == "comprehensive", ROOT)
                self.assertEqual(set(rows), original - suite.DEBUG_TIMINGS)
                self.assertEqual(set(selected["omitted_debug_timings"]), suite.DEBUG_TIMINGS)
                self.assertEqual(selected["focused_regressions"], [])
                self.assertTrue(set(definition["debug_baseline"]).issubset(rows))
                self.assertTrue(suite.DEBUG_TIMINGS.issubset({name for group in selected["omitted_heavy"] for name in group["tests"]}))
        release = suite.select_profile(names, "comprehensive", [], [])
        self.assertEqual(suite.final_selection(release, manifest, None, None, False, ROOT), names)

    def test_hostile_conditions_are_explicit_bounded_and_never_shorten_a_wait(self):
        # RFC-BPR-0136 ([[BPR-2538]], [[BPR-2541]]).
        defaults = {"jitter": "run-seed", "time_scale": 3, "contend": 2, "font_stretch": 125}
        drawn = suite.stress_conditions(defaults=defaults)
        self.assertEqual((drawn["time_scale"], drawn["contend"], drawn["font_stretch"]), (3.0, 2, 125))
        self.assertGreater(drawn["jitter_seed"], 0)
        self.assertEqual(drawn["environment"], {"BPR_TEST_TIME_SCALE": "3", "BPR_TEST_JITTER_SEED": str(drawn["jitter_seed"]),
                                                "BPR_TEST_FONT_STRETCH": "125"})
        given = suite.stress_conditions(time_scale=1.5, contend=0, jitter_seed=7, font_stretch=150, defaults=defaults)
        self.assertEqual((given["time_scale"], given["contend"], given["jitter_seed"], given["font_stretch"]), (1.5, 0, 7, 150))
        plain = suite.stress_conditions()
        self.assertEqual(plain["environment"], {})
        self.assertIsNone(plain["jitter_seed"])
        for arguments in ({"time_scale": 0.5}, {"contend": -1}, {"contend": suite.MAXIMUM_CONTENTION_WORKERS + 1},
                          {"jitter_seed": 0}, {"font_stretch": 100}, {"font_stretch": 201}):
            with self.subTest(arguments=arguments), self.assertRaises(ValueError):
                suite.stress_conditions(**arguments)

    def test_hostile_profile_selects_public_paths_and_layout_rows_and_classifies_nothing(self):
        names = ["application_home_filter_public_path", "qt_workbench_window_scale_100", "qt_workbench_window_scale_100_wide",
                 "core_diff_compute", "application_diff_host"]
        hostile = suite.select_profile(names, "hostile", [], [])
        self.assertEqual(hostile["selected"], names[:3])
        self.assertFalse(hostile["release_gate_substitution"])
        self.assertEqual(hostile["conditions"], {"jitter": "run-seed", "time_scale": 3, "contend": 2})
        for groups, scopes in ((["resource-budget"], []), ([], ["routine"])):
            with self.subTest(groups=groups, scopes=scopes), self.assertRaises(ValueError):
                suite.select_profile(names, "hostile", groups, scopes)
            with self.subTest(request=True, groups=groups, scopes=scopes), self.assertRaises(ValueError):
                suite.validate_request("hostile", groups, scopes)
        with self.assertRaises(ValueError):
            suite.select_profile(["core_diff_compute"], "hostile", [], [])
        self.assertEqual(suite.validate_request("hostile", [], [])["requested"], "hostile")

    def test_hostile_profile_leaves_out_disabled_classified_rows(self):
        manifest = {"tests": [
            {"name": "qt_a_scale_100", "properties": [{"name": "TIMEOUT", "value": 120}]},
            {"name": "qt_a_scale_100_wide", "properties": [{"name": "DISABLED", "value": True}]},
            {"name": "application_b_public_path"},
        ]}
        self.assertEqual(suite.disabled_rows(manifest), {"qt_a_scale_100_wide"})

    def test_stressed_run_sets_its_environment_and_stops_only_its_own_workers(self):
        conditions = suite.stress_conditions(time_scale=2, contend=2, jitter_seed=11)
        before = os.environ.get("BPR_TEST_JITTER_SEED")
        with suite.stressed(conditions) as pids:
            self.assertEqual(len(pids), 2)
            self.assertEqual(os.environ["BPR_TEST_JITTER_SEED"], "11")
            self.assertEqual(os.environ["BPR_TEST_TIME_SCALE"], "2")
            if os.name != "nt":  # signal 0 probes on POSIX; Windows would terminate
                for pid in pids:
                    os.kill(pid, 0)
        self.assertEqual(os.environ.get("BPR_TEST_JITTER_SEED"), before)
        if os.name != "nt":
            for pid in pids:
                with self.assertRaises(ProcessLookupError):
                    os.kill(pid, 0)
        with suite.stressed(None) as none:
            self.assertEqual(none, [])

    def test_risk_preflight_requires_exact_baseline_and_does_not_classify_qualification(self):
        definition = json.loads((ROOT / "tests/release_test_profiles.json").read_text())
        baseline = definition["risk_preflight"]["tests"]
        self.assertEqual(len(baseline), 9)
        for name in ("git_cache_contract", "application_profile_data_reset_public_path",
                     "sqlite_epoch_catalog_behavior_contract", "test_network_isolation_manifest"):
            self.assertIn(name, baseline)
        names = ["not_early", *reversed(baseline)]
        selection = suite.select_profile(names, "risk-preflight", [], [])
        self.assertEqual(selection["selected"], names[1:])
        self.assertFalse(selection["release_gate_substitution"])
        self.assertIn("final qualification runs fresh", selection["note"])
        for missing in baseline:
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "missing required"):
                suite.select_profile([name for name in names if name != missing], "risk-preflight", [], [])
        for groups, scopes in ((["device-lifecycle"], []), ([], ["routine"]), ([], ["unknown"])):
            with self.assertRaisesRegex(ValueError, "does not classify"):
                suite.select_profile(names, "risk-preflight", groups, scopes)
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            for extra in ({"tests_regex": ".*"}, {"failures_first": root / "previous.json"}):
                with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, "cannot be narrowed"):
                    suite.run_suite("fixture", 4, root / "results", root=root, profile="risk-preflight", **extra)

    def test_real_risk_preflight_is_native_collect_all_and_final_rows_run_fresh(self):
        for mode in ("Release", "Debug"):
            with self.subTest(mode=mode), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                (root / "tests").mkdir()
                (root / "tests/release_test_profiles.json").write_bytes((ROOT / "tests/release_test_profiles.json").read_bytes())
                baseline = json.loads((root / "tests/release_test_profiles.json").read_text())["risk_preflight"]["tests"]
                names = [*baseline, "long_suite_sentinel"]
                worker = root / "worker.py"
                worker.write_text("from pathlib import Path\nimport sys\nroot=Path(__file__).parent\n"
                    "name=sys.argv[1]\np=root/(name+'.runs')\np.write_text(p.read_text()+'run\\n' if p.exists() else 'run\\n')\n"
                    "if (root/'fail').exists() and name=='git_cache_contract': raise SystemExit(3)\n"
                    "if (root/'skip').exists() and name=='git_cache_contract': raise SystemExit(77)\n")
                cmake = ['cmake_minimum_required(VERSION 3.24)', 'project(Preflight NONE)', 'enable_testing()']
                for name in names:
                    cmake.append(f'add_test(NAME {name} COMMAND "{Path(sys.executable).as_posix()}" "{worker.as_posix()}" {name})')
                    cmake.append(f'set_tests_properties({name} PROPERTIES SKIP_RETURN_CODE 77 WORKING_DIRECTORY "${{CMAKE_BINARY_DIR}}")')
                (root / "CMakeLists.txt").write_text("\n".join(cmake) + "\n")
                (root / "CMakePresets.json").write_text(json.dumps({"version": 3,
                    "configurePresets": [{"name": "fixture", "generator": "Ninja", "binaryDir": "${sourceDir}/build",
                                          "cacheVariables": {"CMAKE_BUILD_TYPE": mode}}],
                    "testPresets": [{"name": "fixture", "configurePreset": "fixture", "configuration": mode}]}))
                subprocess.run(["cmake", "--preset", "fixture"], cwd=root, check=True, capture_output=True)
                for attempt, marker in (("passed", None), ("failed", "fail"), ("skipped", "skip")):
                    if marker:
                        (root / marker).touch()
                    output = root / attempt
                    with redirect_stdout(io.StringIO()):
                        code = suite.run_suite("fixture", 4, output, root=root, profile="risk-preflight")
                    self.assertEqual(code == 0, marker is None)
                    report = json.loads((output / "timings.json").read_text())
                    self.assertTrue(report["complete"])
                    self.assertCountEqual([row["name"] for row in report["tests"]], baseline)
                    self.assertEqual(report["profile_selection"]["omitted"], ["long_suite_sentinel"])
                    self.assertFalse(report["qualification_scope"]["release_gate_substitution"])
                    if marker:
                        self.assertEqual(report["counts"][attempt], 1)
                        (root / marker).unlink()
                self.assertFalse((root / "long_suite_sentinel.runs").exists())
                with redirect_stdout(io.StringIO()):
                    self.assertEqual(suite.run_suite("fixture", 4, root / "included", root=root,
                        profile="risk-preflight", include_tests_regex="^long_suite_sentinel$"), 0)
                included = json.loads((root / "included/selection.json").read_text())
                self.assertCountEqual(included["selected"], names)
                self.assertEqual(included["focused_regressions"], ["long_suite_sentinel"])
                with redirect_stdout(io.StringIO()):
                    self.assertEqual(suite.run_suite("fixture", 4, root / "final", root=root), 0)
                for name in baseline:
                    self.assertEqual((root / (name + ".runs")).read_text(), "run\n" * 5)
                self.assertEqual((root / "long_suite_sentinel.runs").read_text(), "run\n" * 2)

    def test_real_normal_profile_omits_waiting_sentinel_and_heavy_executes_it_fresh(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "tests").mkdir()
            (root / "tests/release_test_profiles.json").write_bytes((ROOT / "tests/release_test_profiles.json").read_bytes())
            worker = root / "worker.py"
            worker.write_text('from pathlib import Path\nimport sys\np=Path(__file__).parent/(sys.argv[1]+".runs")\np.write_text(p.read_text()+"run\\n" if p.exists() else "run\\n")\n')
            (root / "CMakeLists.txt").write_text('cmake_minimum_required(VERSION 3.24)\nproject(Profiles NONE)\nenable_testing()\n' + ''.join(
                f'add_test(NAME {name} COMMAND "{Path(sys.executable).as_posix()}" "{worker.as_posix()}" {name})\n'
                for name in ("new_unclassified_row", "diagnostic_context_age")))
            (root / "CMakePresets.json").write_text(json.dumps({"version": 3,
                "configurePresets": [{"name": "fixture", "generator": "Ninja", "binaryDir": "${sourceDir}/build"}],
                "testPresets": [{"name": "fixture", "configurePreset": "fixture"}]}))
            subprocess.run(["cmake", "--preset", "fixture"], cwd=root, check=True, capture_output=True)
            with redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("fixture", 1, root / "normal", root=root, profile="normal", change_scopes=["routine"]), 0)
            report = json.loads((root / "normal/timings.json").read_text())
            self.assertTrue(report["complete"])
            self.assertFalse(report["full_graph_selected"])
            self.assertEqual(report["profile_selection"]["omitted"], ["diagnostic_context_age"])
            self.assertFalse((root / "diagnostic_context_age.runs").exists())
            with redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("fixture", 1, root / "heavy", root=root, profile="heavy", heavy_groups=["diagnostic-age"]), 0)
            self.assertEqual((root / "diagnostic_context_age.runs").read_text(), "run\n")
            self.assertEqual((root / "new_unclassified_row.runs").read_text(), "run\n")
            with redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("fixture", 1, root / "incremental", root=root, profile="normal", change_scopes=["incremental"], include_tests_regex="^diagnostic_context_age$"), 0)
            self.assertEqual((root / "diagnostic_context_age.runs").read_text(), "run\nrun\n")
            self.assertEqual((root / "new_unclassified_row.runs").read_text(), "run\nrun\n")
            for index, included in enumerate(("^diagnostic_context_age$", ".*")):
                with self.subTest(included=included), self.assertRaisesRegex(ValueError, "drops required regressions"):
                    suite.run_suite("fixture", 1, root / f"filtered-{index}", root=root, profile="normal",
                                    change_scopes=["incremental"], include_tests_regex=included, tests_regex="^new_unclassified_row$")
            with redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("fixture", 1, root / "narrowed", root=root, profile="normal",
                    change_scopes=["routine"], include_tests_regex=".*", tests_regex="^new_unclassified_row$"), 0)
            narrowed = json.loads((root / "narrowed/selection.json").read_text())
            self.assertEqual(narrowed["focused_regressions"], ["new_unclassified_row"])
            self.assertEqual(narrowed["omitted_heavy"][0]["tests"], ["diagnostic_context_age"])
            for inclusion in (None, "^missing$"):
                with self.subTest(inclusion=inclusion), self.assertRaises(ValueError):
                    suite.run_suite("fixture", 1, root / ("refused-" + str(inclusion is None)), root=root,
                                    profile="normal", change_scopes=["incremental"], include_tests_regex=inclusion)

    def test_debug_residual_checks_generated_cache_not_only_ctest_label(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            working = root / "tests/adapters_qt"
            working.mkdir(parents=True)
            row = {"name": "qt_workbench_window_scale_100", "config": "Debug", "properties": [
                {"name": "WORKING_DIRECTORY", "value": str(working)}]}
            manifest = {"tests": [row]}
            cache = root / "CMakeCache.txt"
            with self.assertRaisesRegex(ValueError, "unavailable"):
                suite.validate_native_configuration(manifest)
            for value in ("CMAKE_BUILD_TYPE:STRING=Debug\n", "CMAKE_CONFIGURATION_TYPES:STRING=Debug;Release\n"):
                cache.write_text(value)
                suite.validate_native_configuration(manifest)
            for value in ("", "CMAKE_BUILD_TYPE:STRING=Release\n", "CMAKE_CONFIGURATION_TYPES:STRING=Release\n"):
                cache.write_text(value)
                with self.assertRaisesRegex(ValueError, "does not build Debug"):
                    suite.validate_native_configuration(manifest)
            cache.write_text("CMAKE_BUILD_TYPE:STRING=Debug\n")
            for label in (None, "Release"):
                row["config"] = label
                with self.assertRaisesRegex(ValueError, "actual Debug preset"):
                    suite.validate_native_configuration(manifest)

    def test_risk_preflight_configuration_cache_is_checked_in_both_modes(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            row = {"name": "qt_workbench_overview", "properties": [
                {"name": "WORKING_DIRECTORY", "value": str(root)}]}
            manifest = {"tests": [row]}
            cache = root / "CMakeCache.txt"
            for mode, wrong in (("Release", "Debug"), ("Debug", "Release")):
                row["config"] = mode
                cache.write_text("CMAKE_BUILD_TYPE:STRING=" + wrong + "\n")
                with self.subTest(mode=mode), self.assertRaisesRegex(ValueError, "does not build " + mode):
                    suite.validate_native_configuration(manifest, mode, "Risk preflight")
                cache.write_text("CMAKE_BUILD_TYPE:STRING=" + mode + "\n")
                suite.validate_native_configuration(manifest, mode, "Risk preflight")

    def test_bounded_selection_keeps_preflight_fresh_and_never_credits_other_rows(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            calls = []
            names = sorted(suite.TOOLING_PREFLIGHT)
            def run(command, **kwargs):
                calls.append(command)
                if "--show-only=json-v1" in command:
                    return subprocess.CompletedProcess(command, 0, json.dumps({"tests": [{"name": n} for n in names + ["selected", "omitted"]]}))
                output = root / "results"
                preflight = "preflight-junit.xml" in str(command)
                actual = names if preflight else ["selected"]
                (output / ("preflight-junit.xml" if preflight else "junit.xml")).write_text(
                    '<testsuite>' + ''.join(f'<testcase name="{n}"/>' for n in actual) + '</testsuite>')
                return subprocess.CompletedProcess(command, 0)
            with patch.object(suite, "committed_tooling_pin", return_value={"fixture": "pin"}), patch.object(suite.subprocess, "run", side_effect=run), redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("fixture", 1, root / "results", root=root, tests_regex="^selected$"), 0)
            report = json.loads((root / "results/timings.json").read_text())
            self.assertFalse(report["full_graph_selected"])
            self.assertEqual([row["name"] for row in report["tests"]], ["selected"])
            self.assertEqual(report["qualification_scope"]["fresh"], ["selected"])
            self.assertEqual(len(calls), 3)

    def test_large_filtered_debug_selection_fits_windows_command_line(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            output = root / "results"
            bootstrap = sorted(suite.TOOLING_PREFLIGHT)
            fresh = [f"windows_debug_storage_and_application_contract_{number:04d}" for number in range(1098 - len(bootstrap))]
            expected = bootstrap + fresh
            omitted = [f"omitted_perf_{number}" for number in range(8)]
            configured = omitted[:4] + bootstrap + fresh[:500] + omitted[4:] + fresh[500:]

            def run(command, **kwargs):
                units = len(subprocess.list2cmdline(command).encode("utf-16-le")) // 2 + 1
                if units > 32767:
                    raise OSError(206, f"Windows command line has {units} UTF-16 code units")
                if "--show-only=json-v1" in command:
                    manifest = {"tests": [{"name": name, "config": "Debug"} for name in configured]}
                    return subprocess.CompletedProcess(command, 0, json.dumps(manifest))
                junit = Path(command[command.index("--output-junit") + 1])
                if junit.name == "preflight-junit.xml":
                    executed = bootstrap
                else:
                    self.assertIn("--tests-from-file", command)
                    self.assertNotIn("--tests-regex", command)
                    self.assertEqual(command[command.index("--parallel") + 1], "4")
                    self.assertEqual(command[command.index("--preset") + 1], "windows-dev")
                    selection_file = Path(command[command.index("--tests-from-file") + 1])
                    selected = selection_file.read_text(encoding="utf-8").splitlines()
                    self.assertEqual(selected, expected)
                    exclusion = command[command.index("--exclude-regex") + 1]
                    self.assertEqual(exclusion, "^(" + "|".join(bootstrap) + ")$")
                    executed = [name for name in selected if name not in bootstrap]
                junit.write_text('<testsuite>' + ''.join(f'<testcase name="{name}"/>' for name in executed)
                                 + '</testsuite>', encoding="utf-8")
                return subprocess.CompletedProcess(command, 0)

            with patch.object(suite, "committed_tooling_pin", return_value={"fixture": "pin"}), \
                 patch.object(suite.subprocess, "run", side_effect=run), redirect_stdout(io.StringIO()):
                self.assertEqual(suite.run_suite("windows-dev", 4, output, root=root,
                                                 tests_regex="^(?!omitted_perf_)"), 0)

            report = json.loads((output / "timings.json").read_text(encoding="utf-8"))
            self.assertTrue(report["complete"])
            self.assertFalse(report["full_graph_selected"])
            self.assertEqual(report["profile_selection"]["selected"], expected)
            self.assertEqual(report["profile_selection"]["omitted"], sorted(omitted))
            self.assertEqual(report["qualification_scope"]["fresh"], fresh)
            self.assertEqual(report["qualification_scope"]["reused"], bootstrap)
            self.assertEqual(report["counts"], {"passed": 1098})
            self.assertEqual(report["missing"], [])
            self.assertEqual(report["unexpected"], [])

    def test_actual_source_helper_tool_environment_and_manifest_identity_changes(self):
        # Exercise the real seal; no prior whole-source receipt is promoted.
        self.inputs.stop()
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            # Exercise Git's real read inventory without asking AppContainer
            # to initialize HEAD (a separately measured Windows refusal).
            # This empty version-0 repository has the same absent index and
            # untracked inputs as git init; its directories inherit the root.
            (root / ".git/objects").mkdir(parents=True)
            (root / ".git/refs").mkdir()
            (root / ".git/HEAD").write_text("ref: refs/heads/main\n")
            (root / ".git/config").write_text("[core]\nrepositoryformatversion=0\nbare=false\n")
            helper = root / ".agents/skills/implement-rfc/scripts"
            helper.mkdir(parents=True)
            (helper / "gate.py").write_text("gate-one")
            source = root / "source.py"
            source.write_text("source-one")
            tool = root / "tool"
            tool.write_text("tool-one")
            with patch.object(suite.shutil, "which", return_value=str(tool)):
                initial = suite.bootstrap_inputs(root, {"tests": []}, "ctest")
                for path in (source, helper / "gate.py", tool):
                    original = path.read_text()
                    path.write_text(original + "changed")
                    self.assertNotEqual(suite.bootstrap_inputs(root, {"tests": []}, "ctest"), initial)
                    path.write_text(original)
                self.assertNotEqual(suite.bootstrap_inputs(root, {"tests": [{"name": "changed"}]}, "ctest"), initial)
                with patch.dict(os.environ, {"BPR_QUALIFICATION_TEST_TRIGGER": "changed"}):
                    self.assertNotEqual(suite.bootstrap_inputs(root, {"tests": []}, "ctest"), initial)
                self.assertEqual(suite.bootstrap_inputs(root, {"tests": []}, "ctest"), initial)
        self.inputs.start()

    def test_python_optimization_is_refused_before_selection(self):
        # A full runner legitimately owns the real checkout lock while this
        # contract executes; this control owns a separate fixture checkout.
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            with patch.dict(os.environ, {"PYTHONOPTIMIZE": "1"}), self.assertRaisesRegex(ValueError, "Python assertions"):
                suite.run_suite("fixture", 1, root / "unused", root=root)

    def test_real_preflight_stops_failed_candidate_and_retains_accepted_full_inventory(self):
        for failed in (True, False):
            with self.subTest(failed=failed), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                names = sorted(suite.TOOLING_PREFLIGHT)
                worker = root / "worker.py"
                worker.write_text('''from pathlib import Path
import sys
root = Path(__file__).parent
name = sys.argv[1]
with (root / (name + ".runs")).open("a") as output:
    output.write("run\\n")
if name == "documentation_structure" and (root / "fail").exists():
    sys.exit(3)
''')
                cmake = ['cmake_minimum_required(VERSION 3.24)', 'project(Readiness NONE)', 'enable_testing()']
                for name in names + ["expensive_sentinel"]:
                    cmake.append(f'add_test(NAME {name} COMMAND "{Path(sys.executable).as_posix()}" "{worker.as_posix()}" {name})')
                (root / "CMakeLists.txt").write_text("\n".join(cmake) + "\n")
                (root / "CMakePresets.json").write_text(json.dumps({
                    "version": 3,
                    "configurePresets": [{"name": "fixture", "generator": "Ninja", "binaryDir": "${sourceDir}/build"}],
                    "testPresets": [{"name": "fixture", "configurePreset": "fixture"}],
                }))
                subprocess.run(["cmake", "--preset", "fixture"], cwd=root, check=True, capture_output=True)
                if failed:
                    (root / "fail").touch()
                output = root / "results"
                with patch.object(suite, "committed_tooling_pin", return_value={"fixture": "declared-pin"}), redirect_stdout(io.StringIO()):
                    result = suite.run_suite("fixture", 4, output, root=root)
                preflight = json.loads((output / "preflight.json").read_text())
                report = json.loads((output / "timings.json").read_text())
                self.assertEqual(preflight["passed"], not failed)
                self.assertEqual(preflight["results"]["counts"], {"failed": 1, "passed": 2} if failed else {"passed": 3})
                self.assertEqual(report["full_graph_started"], not failed)
                self.assertEqual(result == 0, not failed)
                self.assertEqual((root / "expensive_sentinel.runs").exists(), not failed)
                for name in names:
                    self.assertEqual((root / (name + ".runs")).read_text().splitlines(), ["run"])
                if failed:
                    self.assertFalse(report["complete"])
                    self.assertEqual(report["counts"], {})
                    self.assertEqual(set(report["not_run"]), set(names + ["expensive_sentinel"]))
                    self.assertFalse((output / "junit.xml").exists())
                else:
                    self.assertTrue(report["complete"])
                    self.assertEqual(report["counts"], {"passed": 4})
                    self.assertEqual(set(report["qualification_scope"]["reused"]), set(names))
                    self.assertEqual({row["name"] for row in report["tests"]}, set(names + ["expensive_sentinel"]))
                    self.assertGreaterEqual(report["total_runner_wall_seconds"], report["wall_seconds"] + preflight["wall_seconds"])

    def test_missing_or_invalid_committed_tooling_pin_stops_before_ctest(self):
        valid = {"source": "agentskills", "id": "implement-rfc", "commit": "a" * 40,
                 "payload_digest": "sha256:" + "b" * 64}
        for locked in ({"packages": []}, {"packages": [valid, valid]}, {"packages": [{}]},
                       {"packages": [{**valid, "payload_digest": "invalid"}]}, {"packages": "invalid"}):
            with self.subTest(locked=locked), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                output = root / "results"
                calls = []
                def run(command, **kwargs):
                    calls.append(command)
                    if "--show-only=json-v1" in command:
                        return subprocess.CompletedProcess(command, 0, json.dumps({"tests": [{"name": "documentation_structure"}, {"name": "expensive"}]}))
                    self.assertEqual(command, ["git", "show", "HEAD:.mask.lock.json"])
                    return subprocess.CompletedProcess(command, 0, json.dumps(locked).encode())
                with patch.object(suite.subprocess, "run", side_effect=run), redirect_stdout(io.StringIO()):
                    self.assertNotEqual(suite.run_suite("fixture", 4, output, root=root), 0)
                self.assertEqual(len(calls), 2)
                self.assertFalse(json.loads((output / "timings.json").read_text())["full_graph_started"])
                self.assertIn("error", json.loads((output / "preflight.json").read_text()))
        with patch.object(suite.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, json.dumps({"packages": [valid]}).encode())):
            declared = suite.committed_tooling_pin(ROOT)
        self.assertEqual(declared["commit"], valid["commit"])
        self.assertEqual(declared["payload_digest"], valid["payload_digest"])
        self.assertEqual(len(declared["lock_sha256"]), 64)

    def test_failed_skipped_or_incomplete_preflight_cannot_start_full_graph(self):
        names = sorted(suite.TOOLING_PREFLIGHT)
        passing = ''.join(f'<testcase name="{name}"/>' for name in names)
        cases = ((passing, 8), (passing.replace('/>', '><failure/></testcase>', 1), 0),
                 (passing.replace('/>', '><skipped/></testcase>', 1), 0),
                 (f'<testcase name="{names[0]}"/>', 0), (passing + '<testcase name="unexpected"/>', 0))
        for xml, code in cases:
            with self.subTest(xml=xml, code=code), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                output = root / "results"
                calls = []
                def ctest(command, **kwargs):
                    calls.append(command)
                    if "--show-only=json-v1" in command:
                        return subprocess.CompletedProcess(command, 0, json.dumps({"tests": [{"name": name} for name in names + ["expensive"]]}))
                    self.assertIn("--tests-regex", command)
                    (output / "preflight-junit.xml").write_text('<testsuite>' + xml + '</testsuite>')
                    return subprocess.CompletedProcess(command, code)
                with patch.object(suite, "committed_tooling_pin", return_value={"fixture": "pin"}), \
                        patch.object(suite.subprocess, "run", side_effect=ctest), redirect_stdout(io.StringIO()):
                    self.assertNotEqual(suite.run_suite("fixture", 4, output, root=root), 0)
                self.assertEqual(len(calls), 2)
                self.assertFalse(json.loads((output / "timings.json").read_text())["full_graph_started"])

    def test_composition_build_uses_bounded_producer_parallelism(self):
        script = ROOT / "tests/end_to_end/composition_contract_tests.py"
        with patch.object(sys, "argv", [str(script)]):
            composition = runpy.run_path(str(script), run_name="composition_build_control")
        for configured, expected in ((None, 2), ("", 2), ("1", 1), ("4", 4), ("8", 8), ("32", 8)):
            with self.subTest(configured=configured), patch.dict(os.environ):
                os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
                os.environ.pop("BPR_EXCLUSIVE_ROW_BUILD_JOBS", None)
                if configured is not None:
                    os.environ["CMAKE_BUILD_PARALLEL_LEVEL"] = configured
                self.assertEqual(composition["composition_build_jobs"](), expected)
        # The suite runner's width applies only when the producer set none.
        for producer, runner, expected in ((None, "8", 8), ("", "6", 6), ("3", "8", 3), (None, "32", 8), (None, "", 2)):
            with self.subTest(producer=producer, runner=runner), patch.dict(os.environ):
                os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
                if producer is not None:
                    os.environ["CMAKE_BUILD_PARALLEL_LEVEL"] = producer
                os.environ["BPR_EXCLUSIVE_ROW_BUILD_JOBS"] = runner
                self.assertEqual(composition["composition_build_jobs"](), expected)
        for variable in ("CMAKE_BUILD_PARALLEL_LEVEL", "BPR_EXCLUSIVE_ROW_BUILD_JOBS"):
            for configured in ("0", "-1", "invalid", " ", "1.5"):
                with self.subTest(variable=variable, configured=configured), patch.dict(os.environ):
                    os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
                    os.environ.pop("BPR_EXCLUSIVE_ROW_BUILD_JOBS", None)
                    os.environ[variable] = configured
                    with self.assertRaisesRegex(ValueError, "positive integer"):
                        composition["composition_build_jobs"]()

    def test_historical_log_keeps_failure_skip_and_wall_time_distinct(self):
        with ContainedTemporaryDirectory() as temporary:
            path = Path(temporary) / "ctest.log"
            path.write_text("1/3 Test #1: slow .....***Failed Error regex found503.31 sec\n"
                            "2/3 Test #2: quick ..... Passed 0.20 sec\n"
                            "3/3 Test #3: unavailable .....***Skipped 0.01 sec\n"
                            "Total Test time (real) = 504.12 sec\n")
            report = suite.read_log(path)
            self.assertEqual(report["counts"], {"failed": 1, "passed": 1, "skipped": 1})
            self.assertAlmostEqual(report["summed_test_seconds"], 503.52)
            self.assertEqual(report["wall_seconds"], 504.12)
            self.assertEqual(report["tests"][0]["name"], "slow")
            with patch.object(sys, "argv", ["run_test_suite.py", "--report-log", str(path)]), \
                    patch.object(suite.subprocess, "run", side_effect=AssertionError("report-only invoked prerequisites")), \
                    redirect_stdout(io.StringIO()):
                self.assertEqual(suite.main(), 0)

    def verdict(self, xml: str, code: int = 0):
        calls = []
        with ContainedTemporaryDirectory() as temporary:
            output = Path(temporary) / "results"
            def ctest(command, **kwargs):
                calls.append(command)
                if "--show-only=json-v1" in command:
                    return subprocess.CompletedProcess(command, 0, json.dumps({"tests": [{"name": "one"}, {"name": "two"}]}))
                (output / "junit.xml").write_text(xml)
                return subprocess.CompletedProcess(command, code)
            with patch.object(suite.subprocess, "run", side_effect=ctest), redirect_stdout(io.StringIO()):
                result = suite.run_suite("dev", 4, output, root=Path(temporary))
            report = json.loads((output / "timings.json").read_text())
            self.assertEqual(calls[1][0:5], ["ctest", "--preset", "dev", "--parallel", "4"])
            self.assertIn("--no-tests=error", calls[1])
            self.assertNotIn("--rerun-failed", calls[1])
            return result, report

    def test_failure_and_nonzero_exit_cannot_become_success(self):
        failing = '<testsuite><testcase name="one" time="8"><failure/></testcase><testcase name="two" time="3"/></testsuite>'
        self.assertNotEqual(self.verdict(failing)[0], 0)
        passing = failing.replace("<failure/>", "")
        self.assertEqual(self.verdict(passing, 8)[0], 8)

    def test_complete_coverage_and_overlapping_durations(self):
        xml = '<testsuite><testcase name="one" time="8"/><testcase name="two" time="3"><skipped/></testcase></testsuite>'
        result, report = self.verdict(xml)
        self.assertEqual(result, 0)
        self.assertEqual(report["counts"], {"passed": 1, "skipped": 1})
        self.assertEqual(report["summed_test_seconds"], 11)
        self.assertTrue(report["complete"])
        self.assertNotEqual(self.verdict('<testsuite><testcase name="one"/></testsuite>')[0], 0)
        self.assertNotEqual(self.verdict('<testsuite><testcase name="one"/><testcase name="one"/></testsuite>')[0], 0)

    def test_gui_and_performance_courses_cannot_run_concurrently(self):
        for prop in ({"name": "ENVIRONMENT", "value": ["QT_QPA_PLATFORM=offscreen"]},
                     {"name": "WORKING_DIRECTORY", "value": "C:\\build\\tests\\end_to_end"},
                     {"name": "LABELS", "value": ["bpr_serial_gui"]}):
            row = {"name": "interactive", "properties": [prop]}
            with self.assertRaisesRegex(ValueError, "not serial"):
                suite.validate_schedule({"tests": [row]})
            row["properties"].append({"name": "RUN_SERIAL", "value": True})
            suite.validate_schedule({"tests": [row]})
        suite.validate_schedule({"tests": [{"name": "core"}]})

    def test_measured_overlap_admits_only_a_release_offscreen_row_that_is_not_exclusive(self):
        def row(**changes):
            properties = {"WORKING_DIRECTORY": "C:/build/tests/end_to_end", "ENVIRONMENT": ["QT_QPA_PLATFORM=offscreen"],
                          "LABELS": ["bpr_serial_gui", "bpr_measured_overlap"]}
            config = changes.pop("config", "Release")
            properties.update(changes)
            return {"name": "measured", "config": config, "properties": [
                {"name": name, "value": value} for name, value in properties.items() if value is not None]}
        suite.validate_schedule({"tests": [row()]})
        suite.validate_schedule({"tests": [row(ENVIRONMENT=None)]})
        for label, changes in (("debug", {"config": "Debug"}), ("unknown configuration", {"config": "RelWithDebInfo"}),
                               ("still serial", {"RUN_SERIAL": True}),
                               ("explicit", {"LABELS": ["bpr_serial_gui", "bpr_explicit_serial", "bpr_measured_overlap"]}),
                               ("native desktop", {"ENVIRONMENT": ["QT_QPA_PLATFORM=windows"]}),
                               ("platform override", {"ENVIRONMENT_MODIFICATION": ["QT_QPA_PLATFORM=set:windows"]})):
            with self.subTest(case=label), self.assertRaisesRegex(ValueError, "Invalid measured overlap"):
                suite.validate_schedule({"tests": [row(**changes)]})
        # A row an audited declaration admits is judged by that declaration, never by both.
        audited = self.isolated_row()
        audited["config"] = "Debug"
        suite.validate_schedule({"tests": [audited]})
        audited["properties"][1]["value"].append("bpr_measured_overlap")
        with self.assertRaisesRegex(ValueError, "Invalid measured overlap"):
            suite.validate_schedule({"tests": [audited]})
        # Without the label the same row is still refused for not being serial.
        with self.assertRaisesRegex(ValueError, "not serial"):
            suite.validate_schedule({"tests": [row(LABELS=["bpr_serial_gui"])]})

    def isolated_row(self, mode="offscreen"):
        properties = {
            "WORKING_DIRECTORY": "/build/tests/end_to_end",
            "LABELS": ["bpr_isolated_correctness", f"bpr_correctness_{mode}", "bpr_correctness_config_Debug"],
            "RESOURCE_LOCK": ["bpr_isolated_correctness_fixture"],
        }
        if mode == "offscreen":
            properties["ENVIRONMENT"] = ["QT_QPA_PLATFORM=offscreen"]
        return {"name": "isolated", "properties": [
            {"name": name, "value": value} for name, value in properties.items()]}

    def test_only_complete_isolated_correctness_declarations_admit_concurrency(self):
        for mode in ("headless", "offscreen"):
            suite.validate_schedule({"tests": [self.isolated_row(mode)]})
        corruptions = [
            ("RESOURCE_LOCK", []),
            ("RESOURCE_LOCK", ["some_unrelated_lock"]),
            ("ENVIRONMENT", ["QT_QPA_PLATFORM=cocoa"]),
            ("ENVIRONMENT", ["qt_qpa_platform=offscreen"]),
            ("ENVIRONMENT", ["QT_QPA_PLATFORM=offscreen", "QT_QPA_PLATFORM=windows"]),
            ("ENVIRONMENT", ["QT_QPA_PLATFORM=offscreen", "qt_qpa_platform=windows"]),
            ("ENVIRONMENT_MODIFICATION", ["QT_QPA_PLATFORM=set:windows"]),
            ("ENVIRONMENT_MODIFICATION", ["qt_qpa_platform=set:windows"]),
            ("RUN_SERIAL", True),
            ("LABELS", ["bpr_isolated_correctness", "bpr_correctness_offscreen", "bpr_correctness_config_Release"]),
            ("LABELS", ["bpr_correctness_offscreen"]),
            ("LABELS", ["bpr_isolated_correctness", "bpr_correctness_native"]),
            ("LABELS", ["bpr_isolated_correctness", "bpr_correctness_offscreen", "bpr_correctness_headless"]),
            ("LABELS", ["bpr_isolated_correctness", "bpr_correctness_offscreen", "bpr_explicit_serial"]),
            ("LABELS", ["bpr_isolated_correctness", "bpr_correctness_offscreen", "bpr_serial_gui"]),
        ]
        for name, value in corruptions:
            with self.subTest(property=name, value=value):
                row = self.isolated_row()
                row["properties"] = [prop for prop in row["properties"] if prop["name"] != name]
                row["properties"].append({"name": name, "value": value})
                with self.assertRaisesRegex(ValueError, "Invalid isolated correctness"):
                    suite.validate_schedule({"tests": [row]})
        for argument in ("-platform", "-platform=windows", "--platform", "--platform=cocoa"):
            row = self.isolated_row()
            row["command"] = ["application", argument]
            with self.assertRaisesRegex(ValueError, "Invalid isolated correctness"):
                suite.validate_schedule({"tests": [row]})
        row = self.isolated_row("headless")
        row["properties"].append({"name": "ENVIRONMENT", "value": ["QT_QPA_PLATFORM=offscreen"]})
        with self.assertRaisesRegex(ValueError, "Invalid isolated correctness"):
            suite.validate_schedule({"tests": [row]})

    def configure_schedule(self, declaration, *, environment="QT_QPA_PLATFORM=offscreen", before_default="", configuration="Debug", generator="Ninja"):
        with ContainedTemporaryDirectory() as temporary:
            source = Path(temporary) / "tests/end_to_end"
            source.mkdir(parents=True)
            build = Path(temporary) / "build"
            module = (ROOT / "cmake/BprTestScheduling.cmake").as_posix()
            (source / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.24)
project(Scheduling NONE)
enable_testing()
include("{module}")
add_test(NAME one COMMAND "${{CMAKE_COMMAND}}" -E true)
add_test(NAME untouched COMMAND "${{CMAKE_COMMAND}}" -E true)
add_test(NAME explicit COMMAND "${{CMAKE_COMMAND}}" -E true)
add_test(NAME seed COMMAND "${{CMAKE_COMMAND}}" -E true)
set_tests_properties(seed PROPERTIES FIXTURES_SETUP seed_fixture)
set_tests_properties(one PROPERTIES ENVIRONMENT "{environment}"
    LABELS maintained_label RESOURCE_LOCK retained_lock FIXTURES_REQUIRED seed_fixture TIMEOUT 17)
set_tests_properties(explicit PROPERTIES RUN_SERIAL TRUE)
{before_default}
bpr_schedule_test_directory("${{CMAKE_CURRENT_SOURCE_DIR}}")
{declaration}
''')
            result = subprocess.run(["cmake", "-G", generator, f"-DCMAKE_BUILD_TYPE={configuration}", "-S", str(source), "-B", str(build)],
                                    capture_output=True, text=True, check=False)
            if result.returncode:
                return result, None
            manifest = subprocess.run(["ctest", "--test-dir", str(build), "-C", configuration, "--show-only=json-v1"],
                                      capture_output=True, text=True, check=True)
            return result, json.loads(manifest.stdout)

    def test_cmake_opt_in_preserves_locks_fixtures_timeout_and_unclassified_exclusivity(self):
        for mode, environment in (("offscreen", "QT_QPA_PLATFORM=offscreen"), ("headless", "")):
            result, manifest = self.configure_schedule(
                f'bpr_allow_isolated_correctness(DIRECTORY "${{CMAKE_CURRENT_SOURCE_DIR}}" MODE {mode} RESOURCE fixture CONFIGURATIONS Debug TESTS one)',
                environment=environment)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            rows = {row["name"]: {prop["name"]: prop["value"] for prop in row["properties"]}
                    for row in manifest["tests"]}
            self.assertFalse(rows["one"].get("RUN_SERIAL", False))
            self.assertEqual(set(rows["one"]["RESOURCE_LOCK"]), {"retained_lock", "bpr_isolated_correctness_fixture"})
            self.assertEqual(rows["one"]["FIXTURES_REQUIRED"], ["seed_fixture"])
            self.assertEqual(rows["one"]["TIMEOUT"], 17)
            self.assertIn("maintained_label", rows["one"]["LABELS"])
            self.assertTrue(rows["untouched"]["RUN_SERIAL"])
            self.assertTrue(rows["explicit"]["RUN_SERIAL"])
            self.assertIn("bpr_explicit_serial", rows["explicit"]["LABELS"])
            suite.validate_schedule(manifest)

    def test_configuration_specific_timing_claims_cannot_inherit_debug_concurrency(self):
        declaration = 'bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" MODE offscreen RESOURCE fixture CONFIGURATIONS Debug TESTS one)'
        for generator in ("Ninja", "Ninja Multi-Config"):
            for configuration in ("Debug", "Release", "RelWithDebInfo", "Unknown"):
                with self.subTest(generator=generator, configuration=configuration):
                    result, manifest = self.configure_schedule(declaration, configuration=configuration, generator=generator)
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    if not manifest["tests"]:  # Multi-config generators reject undeclared configurations.
                        self.assertNotEqual(configuration, "Debug")
                        continue
                    row = next(row for row in manifest["tests"] if row["name"] == "one")
                    properties = {prop["name"]: prop["value"] for prop in row["properties"]}
                    self.assertEqual(bool(properties.get("RUN_SERIAL")), configuration != "Debug")
                    self.assertEqual("bpr_isolated_correctness" in properties["LABELS"], configuration == "Debug")
                    suite.validate_schedule(manifest)
        row = self.isolated_row()
        row["config"] = "Release"
        with self.assertRaisesRegex(ValueError, "Invalid isolated correctness"):
            suite.validate_schedule({"tests": [row]})

    def test_cmake_refuses_unsafe_or_incomplete_opt_ins(self):
        declaration = 'bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" MODE offscreen RESOURCE fixture CONFIGURATIONS Debug TESTS one)'
        cases = [
            (declaration.replace("CONFIGURATIONS Debug", ""), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration.replace("RESOURCE fixture", ""), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration.replace("MODE offscreen", "MODE native"), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration.replace("TESTS one", "TESTS missing"), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration.replace("TESTS one", "TESTS explicit"), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration, "QT_QPA_PLATFORM=cocoa", ""),
            (declaration, "qt_qpa_platform=offscreen", ""),
            (declaration, "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORM=windows", ""),
            (declaration, "QT_QPA_PLATFORM=offscreen;qt_qpa_platform=windows", ""),
            (declaration, "QT_QPA_PLATFORM=offscreen", 'set_tests_properties(one PROPERTIES ENVIRONMENT_MODIFICATION "QT_QPA_PLATFORM=set:windows")'),
            (declaration, "QT_QPA_PLATFORM=offscreen", 'set_tests_properties(one PROPERTIES ENVIRONMENT_MODIFICATION "qt_qpa_platform=set:windows")'),
            (declaration.replace("MODE offscreen", "MODE headless"), "QT_QPA_PLATFORM=offscreen", ""),
            (declaration.replace("MODE offscreen", "MODE headless"), "qt_qpa_platform=offscreen", ""),
        ]
        for expression, environment, before in cases:
            with self.subTest(declaration=expression, environment=environment, before=before):
                result, _ = self.configure_schedule(expression, environment=environment, before_default=before)
                self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_full_suite_lock_refuses_overlap_and_releases_on_failure(self):
        with ContainedTemporaryDirectory() as temporary:
            path = Path(temporary) / "suite.lock"
            with self.assertRaisesRegex(ValueError, "test failure"):
                with suite.suite_lock(path):
                    with self.assertRaisesRegex(RuntimeError, "Another full-suite runner"):
                        with suite.suite_lock(path):
                            self.fail("overlapping gate acquired the lock")
                    raise ValueError("test failure")
            with suite.suite_lock(path):
                pass



class PhaseLedgerTests(unittest.TestCase):
    def test_overlap_accounting_separates_recorded_work_waits_and_unknown_time(self):
        def at(seconds):
            return ledger.instant("2026-01-01T00:00:00Z") + timedelta(seconds=seconds)
        def phase(left, right):
            return {"started_utc": at(left).isoformat(), "terminal": {"ended_utc": at(right).isoformat()} if right is not None else None}
        phases = [phase(10, 40), phase(20, 50), phase(80, None)]
        waits = [{**phase(30, 70), "kind": "human"}, {**phase(60, 90), "kind": "service"},
                 {**phase(85, None), "kind": "capacity"}]
        report = ledger.elapsed_accounting({"request_start_utc": at(0).isoformat()}, phases, waits, at(100), 90)
        self.assertEqual(report["machine_recorded_wall_seconds"], 40)
        self.assertEqual(report["wait_recorded_wall_seconds"], 70)
        self.assertEqual(report["machine_and_wait_overlap_seconds"], 20)
        self.assertEqual(report["unattributed_wall_seconds"], 10)
        self.assertEqual(report["wait_by_kind_wall_seconds"], {"human": 40, "service": 30, "capacity": 15})
        self.assertEqual(report["open_phase_window_seconds"], 20)
        self.assertEqual((report["pending_phase_count"], report["pending_wait_count"]), (1, 1))
        self.assertEqual(report["target"]["overrun_seconds"], 10)
        self.assertFalse(report["target"]["qualification_credit"])
        empty = ledger.elapsed_accounting({"request_start_utc": at(0).isoformat()}, [], [], at(100), None)
        self.assertEqual(empty["unattributed_wall_seconds"], 100)
        self.assertEqual(empty["wait_recorded_wall_seconds"], 0)
        for target in (0, -1, float("nan"), float("inf")):
            with self.assertRaisesRegex(ValueError, "finite and positive"):
                ledger.elapsed_accounting({"request_start_utc": at(0).isoformat()}, [], [], at(100), target)
        for invalid in ([phase(50, 40)], [phase(-1, 10)], [phase(50, 101)]):
            with self.assertRaises(ValueError):
                ledger.elapsed_accounting({"request_start_utc": at(0).isoformat()}, invalid, [], at(100), None)

    def test_explicit_wait_cli_retains_pending_and_closed_wait_without_acceptance(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path, context = root / "ledger.jsonl", root / "context.json"
            ledger.initialize(path, "2026-01-01T00:00:00Z", {})
            context.write_text('{"candidate":"fixture"}')
            command = [sys.executable, str(ROOT / "scripts/release_phase_ledger.py"), "--ledger", str(path)]
            begin = subprocess.run(command + ["begin-wait", "--phase", "owner-look", "--kind", "human", "--context", str(context)], capture_output=True, text=True)
            self.assertEqual(begin.returncode, 0, begin.stderr)
            identity = begin.stdout.strip()
            pending = ledger.summary(path, 7200)
            self.assertEqual(pending["pending_waits"], [identity])
            self.assertEqual(pending["pending"], [])
            self.assertEqual(pending["accounting"]["machine_recorded_wall_seconds"], 0)
            end = subprocess.run(command + ["end-wait", "--wait-id", identity], capture_output=True, text=True)
            self.assertEqual(end.returncode, 0, end.stderr)
            closed = ledger.summary(path)
            self.assertEqual(closed["pending_waits"], [])
            self.assertEqual(closed["failed"], [])
            self.assertNotIn("outcome", closed["waits"][0]["terminal"])
            with self.assertRaisesRegex(ValueError, "cannot be rewritten"):
                ledger.end_wait(path, identity)
            with self.assertRaisesRegex(ValueError, "Unknown wait"):
                ledger.end_wait(path, "unknown")
            with self.assertRaises(ValueError):
                ledger.begin_wait(path, "wait", "inferred", {})
            result = subprocess.run(command + ["summary", "--target-seconds", "7200", "--accounting-only"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            summary = json.loads(result.stdout)
            self.assertEqual(summary["target"]["seconds"], 7200)
            self.assertNotIn("phases", summary)

    def test_init_build_cli_writes_observed_context_and_never_replaces_it(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path, context = root / "phases.jsonl", root / "context.json"
            command = [sys.executable, str(ROOT / "scripts/release_phase_ledger.py"), "--ledger", str(path),
                       "init-build", "--request-start", "2026-01-01T00:00:00Z", "--context", str(context),
                       "--source-root", str(ROOT), "--version", "1.2.3", "--candidate", "1.2.3-build.4",
                       "--producer", "fixture", "--variant", ""]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            original = path.read_bytes(), context.read_bytes()
            self.assertEqual(json.loads(context.read_text())["candidate"], "1.2.3-build.4")
            self.assertEqual(ledger.summary(path)["request"]["context"], json.loads(context.read_text()))
            self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
            self.assertEqual((path.read_bytes(), context.read_bytes()), original)

    def test_refused_existing_output_is_not_attributed_to_a_new_attempt(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path, context, output = root / "phases.jsonl", root / "context.json", root / "old-output"
            ledger.initialize(path, "2026-01-01T00:00:00Z", {})
            context.write_text("{}")
            output.mkdir()
            (output / "timings.json").write_text('{"complete": true, "counts": {"passed": 99}}')
            argv = ["run_test_suite.py", "--phase-ledger", str(path), "--phase-context", str(context), "--output-dir", str(output)]
            with patch.object(sys, "argv", argv), patch.object(suite, "run_suite", side_effect=FileExistsError("already exists")):
                with self.assertRaises(FileExistsError):
                    suite.main()
            terminal = ledger.summary(path)["phases"][0]["terminal"]
            self.assertEqual(terminal["outcome"], "refused")
            self.assertEqual(terminal["results"]["reports"], {})
            self.assertNotIn("timings.json", terminal["results"])

    def test_pipe_read_and_close_failures_are_recorded(self):
        class BrokenPipe(io.BytesIO):
            def read1(self, count):
                raise OSError("pipe read unavailable")
        class BrokenClose(io.BytesIO):
            def close(self):
                super().close()
                raise OSError("pipe close unavailable")
        for source, message in ((BrokenPipe(), "pipe read unavailable"), (BrokenClose(), "pipe close unavailable")):
            with self.subTest(message=message):
                errors = []
                ledger.drain_stream(source, io.BytesIO(), io.StringIO(), errors)
                self.assertEqual(errors, [message])
                self.assertTrue(source.closed)

    def test_observed_build_context_has_identity_without_environment_secrets(self):
        with patch.dict(os.environ, {"BPR_PRIVATE_SENTINEL": "never-record-this"}):
            context = ledger.build_context(ROOT, version="1.2.3", candidate="1.2.3-build.4", producer="mac", variant="")
        self.assertEqual(context["source_root"], str(ROOT.resolve()))
        self.assertEqual(len(context["source_commit"]), 40)
        self.assertEqual(context["candidate"], "1.2.3-build.4")
        self.assertEqual(context["variant"], "full")
        self.assertNotIn("never-record-this", json.dumps(context))

    def test_raw_logs_drain_both_streams_preserve_exit_and_attempt_identity(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path = root / "phases.jsonl"
            ledger.initialize(path, "2026-01-01T00:00:00Z", {})
            command = [sys.executable, "-c", "import os; os.write(1,b'o'*200000); os.write(2,b'e'*200000); raise SystemExit(7)"]
            with redirect_stdout(io.StringIO()), patch.object(sys, "stderr", io.StringIO()):
                self.assertEqual(ledger.run(path, "build", {}, command, root / "logs"), 7)
                self.assertEqual(ledger.run(path, "build", {}, [sys.executable, "-c", "pass"], root / "logs"), 0)
            result = ledger.summary(path)
            failed, passed = result["phases"]
            self.assertEqual(result["failed"], [failed["phase_id"]])
            self.assertGreater(failed["child_pid"], 0)
            self.assertEqual(failed["terminal"]["exit_code"], 7)
            self.assertEqual(Path(failed["logs"]["stdout"]).read_bytes(), b'o' * 200000)
            self.assertEqual(Path(failed["logs"]["stderr"]).read_bytes(), b'e' * 200000)
            self.assertNotEqual(failed["logs"], passed["logs"])

    def test_collection_failure_keeps_actual_successful_child_exit(self):
        class BrokenConsole(io.StringIO):
            def write(self, value):
                raise OSError("collector unavailable")
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path = root / "phases.jsonl"
            ledger.initialize(path, "2026-01-01T00:00:00Z", {})
            with redirect_stdout(BrokenConsole()):
                self.assertEqual(ledger.run(path, "build", {}, [sys.executable, "-c", "print('raw')"], root / "logs"), 1)
            phase = ledger.summary(path)["phases"][0]
            self.assertEqual(phase["terminal"]["exit_code"], 0)
            self.assertEqual(phase["terminal"]["outcome"], "collection-failed")
            self.assertEqual(Path(phase["logs"]["stdout"]).read_text(), "raw\n")

    def test_qualification_diagnostics_keep_preflight_failures_and_not_run(self):
        with ContainedTemporaryDirectory() as temporary:
            output = Path(temporary)
            self.assertEqual(suite.phase_results(output), {"reports": {}})
            (output / "timings.json").write_text(json.dumps({"complete": False, "not_run": ["native"], "missing": ["native"]}))
            (output / "preflight.json").write_text(json.dumps({"complete": True, "results": {"tests": [
                {"name": "tooling", "status": "failed"}, {"name": "optional", "status": "skipped"}]}}))
            result = suite.phase_results(output)
            self.assertEqual(result["preflight.json"]["failed"], ["tooling"])
            self.assertEqual(result["preflight.json"]["skipped"], ["optional"])
            self.assertEqual(result["timings.json"]["not_run"], ["native"])
            (output / "timings.json").write_text("partial json")
            self.assertIn("diagnostic_error", suite.phase_results(output)["timings.json"])

    @unittest.skipIf(sys.platform == "win32", "POSIX signal exit convention")
    def test_signaled_child_records_native_status_and_returns_shell_status(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            path, context = root / "phases.jsonl", root / "context.json"
            ledger.initialize(path, "2026-01-01T00:00:00Z", {})
            context.write_text("{}")
            result = subprocess.run([sys.executable, str(ROOT / "scripts/release_phase_ledger.py"), "--ledger", str(path),
                "run", "--phase", "build", "--context", str(context), "--", sys.executable,
                "-c", "import os,signal; os.kill(os.getpid(),signal.SIGTERM)"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 143, result.stderr)
            self.assertEqual(ledger.summary(path)["phases"][0]["terminal"]["exit_code"], -15)

    def test_first_request_failures_and_interrupted_phases_survive_resume(self):
        with ContainedTemporaryDirectory() as temporary:
            path = Path(temporary) / "ledger.jsonl"
            start = "2026-01-01T00:00:00Z"
            ledger.initialize(path, start, {"scope": "control"})
            with self.assertRaises(FileExistsError):
                ledger.initialize(path, start, {})
            for code in (0, 7):
                self.assertEqual(ledger.run(path, "control", {}, [sys.executable, "-c", f"import sys; print('stdout'); print('stderr',file=sys.stderr); sys.exit({code})"]), code)
            self.assertNotEqual(ledger.run(path, "launch", {}, [str(Path(temporary) / "missing")]), 0)
            interrupted = ledger.begin(path, "interrupted", {}, [])
            result = ledger.summary(path)
            self.assertEqual(result["request"]["request_start_utc"], start)
            self.assertEqual(result["pending"], [interrupted])
            self.assertEqual([p["terminal"]["outcome"] for p in result["phases"][:-1]], ["passed", "failed", "launch-failed"])
            done = result["phases"][0]["phase_id"]
            with self.assertRaisesRegex(ValueError, "cannot be rewritten"):
                ledger.finish(path, done, outcome="passed", seconds=0, exit_code=0)
            with path.open("a") as output:
                output.write('{"sequence":999,"request_id":"wrong"}\n')
            with self.assertRaisesRegex(ValueError, "sequence/request"):
                ledger.summary(path)

if __name__ == "__main__":
    unittest.main(testRunner=SkipReportingTestRunner)
