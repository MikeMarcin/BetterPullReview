#!/usr/bin/env python3
"""Falsify source/command/configuration/occurrence and output-ownership declarations."""
from __future__ import annotations

import copy
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from contained_temporary_support import ContainedTemporaryDirectory
import run_test_suite as suite
import workbench_case_inventory as inventory

# The fixture projects only configure, but CMake's Ninja generator still
# resolves its build program at configure time. The registration names the
# build's own CMake, CTest and a Ninja it found, so the course does not depend
# on what PATH holds: a Windows shell without the Visual Studio environment has
# no ninja on PATH, and the configure failed before the fixture was read.
TOOLS = {"--cmake": "cmake", "--ctest": "ctest", "--ninja": None}
for _flag in list(TOOLS):
    if _flag in sys.argv:
        _at = sys.argv.index(_flag)
        TOOLS[_flag] = sys.argv[_at + 1]
        del sys.argv[_at : _at + 2]


def configure_command(root, build, configuration):
    command = [TOOLS["--cmake"], "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={configuration}"]
    if TOOLS["--ninja"]:
        command.append(f"-DCMAKE_MAKE_PROGRAM={TOOLS['--ninja']}")
    return [*command, "-S", str(root), "-B", str(build)]


class RegistryTests(unittest.TestCase):
    def current_workbench_fixture(self):
        # Positive declaration tests need current private inputs. Updating these
        # copies grants no production scheduling seal or native execution credit.
        temporary = ContainedTemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        root = Path(temporary.name)
        registry = json.loads((ROOT / "tests/command_correctness_registry.json").read_text(encoding="utf-8"))
        family = next(item for item in registry["families"] if item["source"].endswith("/workbench_window_tests.cpp"))
        for item in [{"path": family["source"]}, *family["inputs"]]:
            target = root / item["path"]
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes((ROOT / item["path"]).read_bytes())
            digest = hashlib.sha256(target.read_bytes()).hexdigest()
            if "sha256" in item:
                item["sha256"] = digest
            else:
                family["sha256"] = digest
        data = json.loads((ROOT / "tests/workbench_case_inventory.json").read_text(encoding="utf-8"))
        data["source_sha256"] = family["sha256"]
        (root / "tests/workbench_case_inventory.json").write_text(json.dumps(data))
        (root / "tests/command_correctness_registry.json").write_text(json.dumps(registry))
        return root, registry, family

    def test_named_occurrences_retain_original_default_and_selector_order(self):
        data = json.loads((ROOT / "tests/workbench_case_inventory.json").read_text(encoding="utf-8"))
        text = (ROOT / "tests/adapters_qt/workbench_window_tests.cpp").read_text(encoding="utf-8")
        main = text[text.index("auto main(int argc,"):]
        selected = None
        actual = {}
        for line in main.splitlines():
            match = re.search(r'arguments\(\)\.contains\(QStringLiteral\("(--[^\"]+)"', line)
            if match:
                selected = match[1]
            case = re.search(r'runCase\("([^\"]+)"', line)
            if case:
                actual.setdefault(selected or "<default>", []).append(case[1])
            if line == '\t}':
                selected = None
        for name, called in re.findall(r'runCase\("([^\"]+)", &([A-Za-z0-9_]+)\)', main):
            self.assertEqual(name, called, "an inventory label must name the function actually called")
        self.assertEqual(actual, data["selector_cases"])
        self.assertEqual(len(actual["<default>"]), 138)
        root, _, _ = self.current_workbench_fixture()
        for platform, count in (("Windows", 47), ("Darwin", 46), ("Linux", 46)):
            self.assertEqual(len(inventory.expected_rows(platform, root)), count)

    def test_missing_duplicate_extra_reordered_and_zero_cases_are_not_credit(self):
        expected = ["first", "second"]
        inventory.validate_cases(expected, 'WORKBENCH_CASE:first\nWORKBENCH_CASE:second\n')
        for actual in ([], ["first"], ["first", "first"], ["first", "second", "extra"], ["second", "first"]):
            with self.subTest(actual=actual), self.assertRaises(ValueError):
                inventory.validate_cases(expected, ''.join(f'WORKBENCH_CASE:{name}\n' for name in actual))
        with self.assertRaises(ValueError):
            inventory.validate_cases(expected, 'WORKBENCH_CASE:first\nWORKBENCH_CASE:second\nworkbench:pass\n')

    def test_real_registry_invocations_require_exact_manifest_coverage(self):
        root, _, family = self.current_workbench_fixture()
        rows = []
        directory = Path("/build/tests/adapters_qt").as_posix()
        for declaration in family["rows"]:
            rows.append({"name": declaration["name"],
                         "command": [directory + "/" + declaration["executable"] + ".exe", *declaration["arguments"]],
                         "properties": [{"name": "WORKING_DIRECTORY", "value": directory},
                                        {"name": "ENVIRONMENT", "value": [item.replace("{binary_dir}", directory) for item in declaration["environment"]]}]})
        self.assertEqual(len(inventory.validate_manifest({"tests": rows}, "Windows", root)), 47)
        for changed in (rows[:-1], rows + [rows[0]], rows + [{**rows[0], "name": "unknown"}]):
            with self.subTest(count=len(changed)), self.assertRaisesRegex(ValueError, "Missing, duplicate or unknown"):
                inventory.validate_manifest({"tests": changed}, "Windows", root)

    def test_registry_command_scale_output_source_and_unset_mutations_fail_closed(self):
        root, registry, family = self.current_workbench_fixture()
        for current in registry["families"]:
            for row in current["rows"]:
                self.assertRegex(row["resource"], r"^[a-z0-9_]+$")
        candidate = next(row for row in family["rows"] if row["name"] == "qt_workbench_window_scale_100")
        directory = Path("/build/tests/adapters_qt")
        props = {"WORKING_DIRECTORY": directory.as_posix(),
                 "ENVIRONMENT": [item.replace("{binary_dir}", directory.as_posix()) for item in candidate["environment"]],
                 "ENVIRONMENT_MODIFICATION": [f'{key}=unset:' for key in family["unset_environment"]]}
        row = {"name": candidate["name"], "command": ["/build/app/" + candidate["executable"]]}
        suite.validate_command_owned_row(row, props, root)
        for kind in ("unknown", "selector", "output", "scale", "unset", "override"):
            bad_row, bad_props = copy.deepcopy(row), copy.deepcopy(props)
            if kind == "unknown": bad_row["name"] = "unknown"
            if kind == "selector": bad_row["command"].append("--conversation-reveal")
            if kind == "output": bad_props["ENVIRONMENT"] = [entry.replace("workbench-window-100", "workbench-window-200") for entry in bad_props["ENVIRONMENT"]]
            if kind == "scale": bad_props["ENVIRONMENT"] = [entry.replace("QT_SCALE_FACTOR=1.0", "QT_SCALE_FACTOR=2.0") for entry in bad_props["ENVIRONMENT"]]
            if kind == "unset": bad_props["ENVIRONMENT_MODIFICATION"].pop()
            if kind == "override": bad_props["ENVIRONMENT_MODIFICATION"].append(f'{family["unset_environment"][0].lower()}=set:/shared')
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                suite.validate_command_owned_row(bad_row, bad_props, root)

        # A changed source or transitive input still invalidates the declaration.
        # Keep the production registry/inventory untouched and restrictive.
        for relative in [family["source"], *(item["path"] for item in family["inputs"])]:
            path = root / relative
            original = path.read_bytes()
            with self.subTest(changed=relative):
                try:
                    path.write_bytes(original + b"\nchanged identity\n")
                    with self.assertRaisesRegex(ValueError, "Invalid command ownership"):
                        suite.validate_command_owned_row(row, props, root)
                    if relative == family["source"]:
                        with self.assertRaisesRegex(ValueError, "source identity is stale"):
                            inventory.expected_rows("Windows", root)
                finally:
                    path.write_bytes(original)
        suite.validate_command_owned_row(row, props, root)

    def configure_registry(self, mutation=None, features=None, configuration="Debug"):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            directory = root / "tests/adapters_qt"
            directory.mkdir(parents=True)
            source = directory / "case.cpp"
            source.write_text("original\n")
            family = {"source": "tests/adapters_qt/case.cpp", "sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
                      "directory": "tests/adapters_qt", "configurations": ["Debug"], "inputs": [], "unset_environment": ["BPR_OPTIONAL_RENDER_ROOT"], "rows": [
                          {"name": "one", "command": "worker;--correctness", "scheduling": "correctness", "resource": "one",
                           "platforms": ["Darwin", "Linux", "Windows"], "environment": ["QT_SCALE_FACTOR=1.0"]}]}
            if mutation:
                mutation(family, source)
            registry = root / "registry.json"
            registry.write_text(json.dumps({"schema": "bpr.command-correctness.v1", "features": features or {}, "families": [family]}))
            module = (ROOT / "cmake/BprTestScheduling.cmake").as_posix()
            (root / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.24)
project(CommandRegistry NONE)
enable_testing()
include("{module}")
add_subdirectory(tests/adapters_qt)
bpr_schedule_test_directory("${{CMAKE_CURRENT_SOURCE_DIR}}")
bpr_apply_command_correctness_registry("{registry.as_posix()}")
''')
            (directory / "CMakeLists.txt").write_text('''add_test(NAME one COMMAND worker --correctness)
set_tests_properties(one PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
set_property(TEST one PROPERTY BPR_LOGICAL_COMMAND "worker;--correctness")
''')
            build = root / "build"
            configured = subprocess.run(configure_command(root, build, configuration), capture_output=True, text=True)
            if configured.returncode:
                return configured, None
            manifest = subprocess.run([TOOLS["--ctest"], "--test-dir", str(build), "--show-only=json-v1"], capture_output=True, text=True, check=True)
            return configured, json.loads(manifest.stdout)["tests"][0]

    def test_python_driver_binds_source_binary_configuration_and_private_output(self):
        registry = json.loads((ROOT / "tests/command_correctness_registry.json").read_text(encoding="utf-8"))
        family = next(item for item in registry["families"] if item["source"].endswith("/profile_window_review_restoration_public_path_tests.cpp"))
        # Exercise declaration semantics on a current, private fixture. A stale
        # production input must remain serial; this test does not renew its seal.
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            for item in [{"path": family["source"]}, *family["inputs"]]:
                target = root / item["path"]
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes((ROOT / item["path"]).read_bytes())
                digest = hashlib.sha256(target.read_bytes()).hexdigest()
                if "sha256" in item:
                    item["sha256"] = digest
                else:
                    family["sha256"] = digest
            (root / "tests/command_correctness_registry.json").write_text(json.dumps(registry))
            self.check_python_driver_declaration(root, family)

    def check_python_driver_declaration(self, root, family):
        candidate = family["rows"][0]
        directory = Path("/build/tests/end_to_end")
        props = {"WORKING_DIRECTORY": directory.as_posix(),
                 "ENVIRONMENT": ["QT_SCALE_FACTOR=1.0", "BPR_REVIEW_RESTORATION_ARTIFACT_ROOT=/build/bpr0710-restoration-artifacts"],
                 "ENVIRONMENT_MODIFICATION": [f"{key}=unset:" for key in family["unset_environment"]]}
        row = {"name": candidate["name"], "config": "Release", "command": ["/tools/python.exe",
               (root / "tests/end_to_end/profile_window_review_restoration_contract.py").as_posix(),
               "--application", "/build/tests/end_to_end/Release/profile_window_review_restoration_public_path.exe"]}
        suite.validate_command_owned_row(row, props, root)
        for kind in ("driver", "binary", "configuration", "output", "capture"):
            bad_row, bad_props = copy.deepcopy(row), copy.deepcopy(props)
            if kind == "driver": bad_row["command"][1] = "/other/driver.py"
            if kind == "binary": bad_row["command"][-1] = "/other/profile_window_review_restoration_public_path.exe"
            if kind == "configuration": bad_row["config"] = "Debug"
            if kind == "output": bad_props["ENVIRONMENT"][-1] += "-shared"
            if kind == "capture": bad_props["ENVIRONMENT_MODIFICATION"] = []
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                suite.validate_command_owned_row(bad_row, bad_props, root)

    def test_source_or_argv_drift_remains_serial_and_optional_output_is_unset(self):
        result, row = self.configure_registry()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        props = {prop["name"]: prop["value"] for prop in row["properties"]}
        self.assertFalse(props.get("RUN_SERIAL", False))
        self.assertIn("BPR_OPTIONAL_RENDER_ROOT=unset:", props["ENVIRONMENT_MODIFICATION"])
        for mutation in (lambda family, source: source.write_text("new timing assertion\n"),
                         lambda family, source: family["rows"][0].update(command="worker;--timed"),
                         lambda family, source: family["rows"][0].update(environment=["QT_SCALE_FACTOR=2.0"]),
                         lambda family, source: family.update(inputs=[{"path": "tests/adapters_qt/case.cpp", "sha256": "0" * 64}])):
            result, row = self.configure_registry(mutation)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            props = {prop["name"]: prop["value"] for prop in row["properties"]}
            self.assertTrue(props["RUN_SERIAL"])
            self.assertNotIn("bpr_command_owned", props["LABELS"])

    def test_measured_overlap_frees_only_default_serial_rows_in_its_configuration(self):
        for configuration, overlapped in (("Release", True), ("Debug", False), ("RelWithDebInfo", False)):
            with self.subTest(configuration=configuration), ContainedTemporaryDirectory() as temporary:
                root = Path(temporary)
                directory = root / "tests/end_to_end"
                directory.mkdir(parents=True)
                module = (ROOT / "cmake/BprTestScheduling.cmake").as_posix()
                (root / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.24)
project(MeasuredOverlap NONE)
enable_testing()
include("{module}")
add_subdirectory(tests/end_to_end)
add_test(NAME core COMMAND worker)
bpr_schedule_test_directory("${{CMAKE_CURRENT_SOURCE_DIR}}")
bpr_allow_isolated_correctness(DIRECTORY "${{CMAKE_CURRENT_SOURCE_DIR}}/tests/end_to_end"
    CONFIGURATIONS Debug MODE offscreen RESOURCE fixture TESTS audited_debug)
bpr_overlap_unclassified_gui_rows(DIRECTORY "${{CMAKE_CURRENT_SOURCE_DIR}}" CONFIGURATION Release
    KEEP_SERIAL kept gone)
''')
                (directory / "CMakeLists.txt").write_text('''foreach(name plain kept explicit audited_debug)
    add_test(NAME ${name} COMMAND worker)
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" RESOURCE_LOCK held)
endforeach()
set_tests_properties(explicit PROPERTIES RUN_SERIAL TRUE)
add_test(NAME native COMMAND worker)
set_tests_properties(native PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=windows")
add_test(NAME overridden COMMAND worker)
set_tests_properties(overridden PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" ENVIRONMENT_MODIFICATION "QT_QPA_PLATFORM=set:windows")
add_test(NAME headless COMMAND worker)
''')
                build = root / "build"
                configured = subprocess.run(configure_command(root, build, configuration), capture_output=True, text=True)
                self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)
                self.assertIn("not a default-serial test: gone", configured.stdout)
                manifest = json.loads(subprocess.run([TOOLS["--ctest"], "--test-dir", str(build), "--show-only=json-v1"], capture_output=True, text=True, check=True).stdout)
                rows = {row["name"]: {prop["name"]: prop["value"] for prop in row["properties"]} for row in manifest["tests"]}
                def serial(name): return bool(rows[name].get("RUN_SERIAL", False))
                def labels(name): return rows[name].get("LABELS", [])
                # Only the row that is serial by nothing but the default is freed, and only in Release.
                self.assertEqual(serial("plain"), not overlapped)
                self.assertEqual("bpr_measured_overlap" in labels("plain"), overlapped)
                self.assertIn("held", rows["plain"]["RESOURCE_LOCK"])
                self.assertEqual(serial("headless"), not overlapped)
                for name in ("kept", "explicit", "native", "overridden"):
                    self.assertTrue(serial(name), name)
                    self.assertNotIn("bpr_measured_overlap", labels(name))
                self.assertFalse(serial("core"))
                self.assertNotIn("bpr_measured_overlap", labels("core"))
                # An audited Debug row keeps its own admission in Debug and is measured in Release.
                self.assertEqual(serial("audited_debug"), configuration == "RelWithDebInfo")
                self.assertEqual("bpr_isolated_correctness" in labels("audited_debug"), configuration == "Debug")
                self.assertEqual("bpr_measured_overlap" in labels("audited_debug"), overlapped)
                self.assertIn("bpr_isolated_correctness_fixture", rows["audited_debug"]["RESOURCE_LOCK"])
                if configuration != "RelWithDebInfo":
                    suite_manifest = {"tests": [dict(row, config=configuration) for row in manifest["tests"]]}
                    for row in suite_manifest["tests"]:
                        for prop in row["properties"]:
                            if prop["name"] == "LABELS": prop["value"] = [item for item in prop["value"] if item]
                    suite.validate_schedule(suite_manifest)

    def test_release_requires_explicit_audited_configuration(self):
        for configuration, audited, serial in (("Release", ["Debug"], True), ("Release", ["Debug", "Release"], False), ("RelWithDebInfo", ["Debug", "Release"], True)):
            result, row = self.configure_registry(lambda family, source: family.update(configurations=audited), configuration=configuration)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            props = {prop["name"]: prop["value"] for prop in row["properties"]}
            self.assertEqual(props.get("RUN_SERIAL", False), serial)

    def test_unknown_feature_inputs_keep_the_command_exclusive(self):
        result, row = self.configure_registry(features={"UNKNOWN_FEATURE": "ON"})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        properties = {prop["name"]: prop["value"] for prop in row["properties"]}
        self.assertTrue(properties["RUN_SERIAL"])
        self.assertNotIn("bpr_command_owned", properties["LABELS"])

    def test_duplicate_unknown_registry_rows_and_unknown_policy_refuse_configuration(self):
        for mutation in (lambda family, source: family["rows"].append(copy.deepcopy(family["rows"][0])),
                         lambda family, source: family["rows"][0].update(name="missing"),
                         lambda family, source: family["rows"][0].update(scheduling="guess")):
            result, _ = self.configure_registry(mutation)
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
