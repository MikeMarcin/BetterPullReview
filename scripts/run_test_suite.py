#!/usr/bin/env python3
"""Run explicit qualification or early risk-preflight CTest checks with honest coverage."""
from __future__ import annotations

import argparse
from collections import Counter
from contextlib import contextmanager
from datetime import datetime, timezone
import errno
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import uuid
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
ROW = re.compile(r"\d+/\d+ Test\s+#\d+: (\S+)\s+\.{2,}(.*?)\s*([\d.]+) sec")
TOOLING_PREFLIGHT = frozenset({
    "documentation_structure", "documentation_issue_graph_contract", "issue_id_allocation_contract",
})


def read_log(path: Path) -> dict:
    """Read retained CTest console output, including failures without a space."""
    content = path.read_text(encoding="utf-8", errors="replace")
    rows = []
    for match in ROW.finditer(content):
        name, result, elapsed = match.groups()
        status = "skipped" if "Skipped" in result else "passed" if "Passed" in result else "failed"
        rows.append({"name": name, "status": status, "seconds": float(elapsed)})
    wall = re.search(r"Total Test time \(real\)\s*=\s*([\d.]+) sec", content)
    if not rows:
        raise ValueError(f"No completed CTest rows in {path}")
    return summarize(rows, float(wall.group(1)) if wall else None)


def read_junit(path: Path, wall: float) -> dict:
    rows = []
    for case in ET.parse(path).getroot().iter("testcase"):
        failed = case.find("failure") is not None or case.find("error") is not None
        skipped = case.find("skipped") is not None or case.get("status") in {"notrun", "disabled"}
        rows.append({"name": case.attrib["name"], "seconds": float(case.get("time", "0")),
                     "status": "failed" if failed else "skipped" if skipped else "passed"})
    return summarize(rows, wall)


def summarize(rows: list[dict], wall: float | None) -> dict:
    return {"schema": "bpr.test-timings.v1", "wall_seconds": wall,
            "summed_test_seconds": sum(row["seconds"] for row in rows),
            "counts": dict(Counter(row["status"] for row in rows)),
            "tests": sorted(rows, key=lambda row: (-row["seconds"], row["name"]))}


def print_report(report: dict) -> None:
    selection = report.get("profile_selection")
    if selection:
        print(f"Profile: {selection['requested']} -> {selection['effective']}; selected {len(selection['selected'])}/{selection['configured_count']} configured rows")
        print("Declared change scopes: " + ", ".join(selection["change_scopes"]))
        for name in selection.get("omitted_debug_timings", []):
            print(f"Dedicated Debug timing omitted: {name}")
        for group in selection.get("omitted_heavy", []):
            print(f"Heavy obligation NOT RUN: {group['id']} ({len(group['tests'])} rows): {group['claim']}")
        for blocker in selection.get("known_release_blockers", []):
            print(f"Known release blocker {blocker['id']}: {blocker['claim']}")
    wall = report["wall_seconds"]
    print(f"\nCTest wall time: {wall / 60:.2f} min" if wall is not None else "\nCTest wall time: incomplete run")
    print(f"Summed test time: {report['summed_test_seconds'] / 60:.2f} min (overlapping tests count separately)")
    print("Results: " + ", ".join(f"{count} {status}" for status, count in sorted(report["counts"].items())))
    print("Slowest tests:")
    for row in report["tests"][:20]:
        print(f"  {row['seconds']:7.2f}s  {row['status']:7}  {row['name']}")
    for status in ("failed", "skipped"):
        names = [row["name"] for row in report["tests"] if row["status"] == status]
        if names:
            print(f"{status.capitalize()}: " + ", ".join(names))


def validate_command_owned_row(row: dict, props: dict, root: Path = ROOT) -> None:
    registry = json.loads((root / "tests/command_correctness_registry.json").read_text(encoding="utf-8"))
    if registry["schema"] != "bpr.command-correctness.v1":
        raise ValueError("Unknown command correctness registry schema")
    matches = [(family, candidate) for family in registry["families"] for candidate in family["rows"]
               if candidate["name"] == row["name"]]
    if len(matches) != 1:
        raise ValueError(f"Unknown or duplicate command ownership: {row['name']}")
    family, candidate = matches[0]
    if family["configurations"] not in (["Debug"], ["Debug", "Release"]) or row.get("config", "Debug") not in family["configurations"]:
        raise ValueError("Unaudited command correctness configuration")
    source = root / family["source"]
    directory = Path(props["WORKING_DIRECTORY"])
    replacements = {"{binary_dir}": directory.as_posix(), "{build_dir}": directory.parents[1].as_posix(),
                    "{source_dir}": root.as_posix(), "{configuration}": row.get("config", "Debug")}
    expected_arguments = []
    for argument in candidate["arguments"]:
        for token, value in replacements.items():
            argument = argument.replace(token, value)
        expected_arguments.append(argument)
    command = row.get("command", [])
    tail = len(expected_arguments) + 1
    actual = command[-tail:]
    valid_command = (len(actual) == tail
                     and Path(actual[0]).name.removesuffix(".exe") == candidate["executable"]
                     and actual[1:] == expected_arguments)
    expected_environment = [item.replace("{binary_dir}", directory.as_posix()).replace("{build_dir}", directory.parents[1].as_posix())
                            for item in candidate["environment"]]
    environment = props.get("ENVIRONMENT", [])
    valid_environment = all(item in environment for item in expected_environment)
    modifications = props.get("ENVIRONMENT_MODIFICATION", [])
    if family["source"].endswith("/workbench_window_tests.cpp") and not any(item.startswith("BPR_QT_RENDER_PATH=") for item in expected_environment):
        valid_environment = valid_environment and modifications.count("BPR_QT_RENDER_PATH=unset:") == 1
    for item in expected_environment:
        variable = item.split("=", 1)[0].upper()
        valid_environment = (valid_environment
                             and sum(entry.split("=", 1)[0].upper() == variable for entry in environment) == 1
                             and not any(entry.split("=", 1)[0].upper() == variable for entry in modifications))
    valid_unsets = all(modifications.count(f"{variable}=unset:") == 1
                       and sum(item.split("=", 1)[0].upper() == variable.upper() for item in modifications) == 1
                       for variable in family["unset_environment"])
    valid_inputs = all(hashlib.sha256((root / item["path"]).read_bytes()).hexdigest() == item["sha256"]
                       for item in family["inputs"])
    if (candidate["scheduling"] != "correctness" or not valid_command or not valid_unsets or not valid_environment or not valid_inputs
            or hashlib.sha256(source.read_bytes()).hexdigest() != family["sha256"]):
        raise ValueError(f"Invalid command ownership declaration: {row['name']}")


# How wide a build nested in an exclusive row may run under this runner.
EXCLUSIVE_ROW_BUILD_JOBS = 8


def disabled_rows(manifest: dict) -> set[str]:
    """The manifest's rows carrying CTest's DISABLED property."""
    return {row["name"] for row in manifest["tests"]
            if any(prop["name"] == "DISABLED" and prop["value"] for prop in row.get("properties", []))}


def validate_schedule(manifest: dict) -> None:
    """Keep exclusive courses alone; admit only declared isolated correctness."""
    for row in manifest["tests"]:
        props = {prop["name"]: prop["value"] for prop in row.get("properties", [])}
        directory = props.get("WORKING_DIRECTORY", "").replace("\\", "/")
        platforms = [item for item in props.get("ENVIRONMENT", []) if item.upper().startswith("QT_QPA_PLATFORM=")]
        labels = props.get("LABELS", [])
        course = "/tests/end_to_end" in directory or "/tests/adapters_qt" in directory
        declared = "bpr_isolated_correctness" in labels
        config_labels = [label for label in labels if label.startswith("bpr_correctness_config_")]
        mode_labels = [label for label in labels if label.startswith("bpr_correctness_") and label not in config_labels]
        if (mode_labels or config_labels) and not declared:
            raise ValueError(f"Invalid isolated correctness scheduling declaration: {row['name']}")
        if declared:
            locks = props.get("RESOURCE_LOCK", [])
            valid_platform = (
                mode_labels == ["bpr_correctness_headless"] and not platforms
                or mode_labels == ["bpr_correctness_offscreen"] and platforms == ["QT_QPA_PLATFORM=offscreen"]
            )
            configuration = row.get("config", "Debug")
            valid_configuration = (configuration in {"Debug", "Release"}
                                   and config_labels == [f"bpr_correctness_config_{configuration}"]
                                   and (configuration == "Debug" or "bpr_command_owned" in labels))
            valid_lock = any(re.fullmatch(r"bpr_isolated_correctness_[a-z0-9_]+", lock) for lock in locks)
            platform_override = any(item.upper().startswith("QT_QPA_PLATFORM=") for item in props.get("ENVIRONMENT_MODIFICATION", []))
            platform_argument = any(
                item in {"-platform", "--platform"} or item.startswith(("-platform=", "--platform="))
                for item in row.get("command", [])
            )
            exclusive = props.get("RUN_SERIAL") or "bpr_explicit_serial" in labels or "bpr_serial_gui" in labels
            if not valid_platform or not valid_lock or not valid_configuration or platform_override or platform_argument or exclusive:
                raise ValueError(f"Invalid isolated correctness scheduling declaration: {row['name']}")
        if "bpr_command_owned" in labels:
            if not declared:
                raise ValueError(f"Invalid command ownership declaration: {row['name']}")
            validate_command_owned_row(row, props)
        # Measured overlap: only the Release graph, only a headless or offscreen
        # row, and never one that is exclusive or audited in its own right.
        measured = "bpr_measured_overlap" in labels
        if measured and (row.get("config") != "Release" or declared or props.get("RUN_SERIAL")
                         or "bpr_explicit_serial" in labels
                         or any(item != "QT_QPA_PLATFORM=offscreen" for item in platforms)
                         or any(item.upper().startswith("QT_QPA_PLATFORM=") for item in props.get("ENVIRONMENT_MODIFICATION", []))):
            raise ValueError(f"Invalid measured overlap scheduling declaration: {row['name']}")
        if (platforms or course or "bpr_serial_gui" in labels) and not props.get("RUN_SERIAL") and not declared and not measured:
            raise ValueError(f"Interactive/performance test is not serial: {row['name']}")


PROFILES = ("normal", "debug-residual", "heavy", "comprehensive", "risk-preflight", "hostile")
MAXIMUM_CONTENTION_WORKERS = 8


def stress_conditions(time_scale: float | None = None, contend: int | None = None, jitter_seed: int | None = None,
                      font_stretch: int | None = None, defaults: dict | None = None) -> dict:
    """RFC-BPR-0136. The run's hostile conditions: what is set, never inferred.

    An explicit value wins over the profile's default. The time scale never
    shortens a wait; no jitter seed means jitter is off.
    """
    defaults = defaults or {}
    scale = float(time_scale if time_scale is not None else defaults.get("time_scale", 1))
    workers = int(contend if contend is not None else defaults.get("contend", 0))
    stretch = font_stretch if font_stretch is not None else defaults.get("font_stretch")
    seed = jitter_seed
    if seed is None and defaults.get("jitter") == "run-seed":
        seed = int.from_bytes(os.urandom(4), "big") or 1
    if scale < 1:
        raise ValueError("--time-scale never shortens a wait: it must be 1 or more")
    if not 0 <= workers <= MAXIMUM_CONTENTION_WORKERS:
        raise ValueError(f"--contend takes 0 to {MAXIMUM_CONTENTION_WORKERS} workers")
    if seed is not None and not 0 < int(seed) < 2 ** 64:
        raise ValueError("--jitter-seed must be a positive 64-bit integer")
    if stretch is not None and not 101 <= int(stretch) <= 200:
        raise ValueError("--font-stretch takes 101 to 200 (percent of the platform font's width)")
    environment = {"BPR_TEST_TIME_SCALE": f"{scale:g}"} if scale != 1 else {}
    if seed is not None:
        environment["BPR_TEST_JITTER_SEED"] = str(int(seed))
    if stretch is not None:
        environment["BPR_TEST_FONT_STRETCH"] = str(int(stretch))
    return dict(time_scale=scale, contend=workers, jitter_seed=None if seed is None else int(seed),
                font_stretch=None if stretch is None else int(stretch), environment=environment)


@contextmanager
def stressed(conditions: dict | None, root: Path = ROOT):
    """Sets the conditions' environment and starts the contention workers for
    the block; stops only the workers it started, by their own process IDs."""
    if not conditions:
        yield []
        return
    saved = {name: os.environ.get(name) for name in conditions["environment"]}
    os.environ.update(conditions["environment"])
    workers: list[subprocess.Popen] = []
    try:
        for _ in range(conditions["contend"]):
            workers.append(subprocess.Popen([sys.executable, "-I", str(root / "tests/support/contention_worker.py")],
                                            cwd=root, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL))
        yield [worker.pid for worker in workers]
    finally:
        for worker in workers:
            if worker.poll() is None:
                worker.terminate()
        for worker in workers:
            try:
                worker.wait(timeout=30)
            except subprocess.TimeoutExpired:
                worker.kill()
                worker.wait()
        for name, value in saved.items():
            if value is None:
                os.environ.pop(name, None)
            else:
                os.environ[name] = value


@contextmanager
def suite_lock(path: Path):
    """Keep two full-gate invocations from sharing persistent fixture roots."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a+b") as handle:
        try:
            if os.name == "nt":
                import msvcrt
                if handle.tell() == 0:
                    handle.write(b"\0")
                    handle.flush()
                handle.seek(0)
                msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(handle.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            if error.errno not in {errno.EACCES, errno.EAGAIN, errno.EDEADLK}:
                raise
            raise RuntimeError(f"Another full-suite runner owns {path}; wait for it to finish") from error
        yield


def run_suite(preset: str, jobs: int, output: Path, ctest: str = "ctest", root: Path = ROOT, tests_regex: str | None = None,
              profile: str = "comprehensive", heavy_groups: list[str] | None = None, change_scopes: list[str] | None = None,
              include_tests_regex: str | None = None, failures_first: Path | None = None, stress: dict | None = None, omit_debug_timings: bool = False) -> int:
    with suite_lock(root / "build/.test-suite.lock"):
        return run_locked_suite(preset, jobs, output, ctest, root, tests_regex, profile, heavy_groups, change_scopes, include_tests_regex, failures_first,
                                stress, omit_debug_timings)


def select_profile(names: list[str], profile: str, heavy_groups: list[str] | None, change_scopes: list[str] | None, root: Path = ROOT) -> dict:
    """Select declared obligations, never infer acceptance or inherit old verdicts."""
    if len(names) != len(set(names)) or profile not in PROFILES:
        raise ValueError("Duplicate manifest rows or unknown test profile")
    requested_groups, scopes = set(heavy_groups or []), set(change_scopes or [])
    result = dict(requested=profile, effective=profile, change_scopes=sorted(scopes), configured_count=len(names),
                  selected=list(names), omitted_heavy=[], definition_sha256=None,
                  note="PASS covers selected rows only; omitted heavy obligations receive no pass credit. Known resource failures remain release blockers.")
    if profile == "comprehensive" and not requested_groups and not scopes:
        return result
    path = root / "tests/release_test_profiles.json"
    definition = json.loads(path.read_text(encoding="utf-8"))
    if definition.get("schema") != "bpr.release-test-profiles.v1":
        raise ValueError("Unknown release test profile schema")
    if profile == "hostile":
        # RFC-BPR-0136. A stress run of the public-path and layout rows; it
        # classifies nothing and substitutes for no qualification.
        hostile = definition["hostile"]
        if requested_groups or scopes:
            raise ValueError("The hostile profile is a stress run, not a qualification scope")
        chosen = re.compile(hostile["tests_regex"])
        rows = [name for name in names if chosen.search(name)]
        if not rows:
            raise ValueError("The hostile profile selects no rows in this preset")
        result.update(selected=rows, definition_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                      note=hostile["purpose"], conditions=hostile["conditions"], release_gate_substitution=False)
        return result
    if profile == "risk-preflight":
        required = definition["risk_preflight"]["tests"]
        if (not required or not all(isinstance(name, str) and name for name in required)
                or len(required) != len(set(required))):
            raise ValueError("Invalid risk preflight row inventory")
        if requested_groups or scopes:
            raise ValueError("Risk preflight does not classify or replace final qualification scope")
        missing = sorted(set(required) - set(names))
        if missing:
            raise ValueError("Risk preflight is missing required rows: " + ", ".join(missing))
        result.update(selected=[name for name in names if name in required],
                      definition_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                      note=definition["risk_preflight"]["purpose"], release_gate_substitution=False)
        return result
    groups = {group["id"]: group for group in definition["groups"]}
    declared = [name for group in definition["groups"] for name in group["tests"]]
    if len(groups) != len(definition["groups"]) or len(declared) != len(set(declared)):
        raise ValueError("Duplicate heavy group or row")
    known_scopes = set(definition["scope_groups"]) | set(definition["comprehensive_scopes"])
    if requested_groups - groups.keys() or scopes - known_scopes:
        raise ValueError("Unknown heavy group or change scope")
    if profile in {"normal", "debug-residual"} and not scopes:
        raise ValueError("Normal qualification requires explicit --change-scope; unknown risk requires comprehensive")
    if profile == "heavy" and not requested_groups:
        raise ValueError("Heavy qualification requires explicit --heavy-group")
    if profile == "debug-residual" and set(definition["debug_baseline"]) - set(names):
        raise ValueError("The preset is missing required Debug residual commands")
    if "routine" in scopes and len(scopes) != 1:
        raise ValueError("Routine cannot hide another declared change scope")
    effective_groups = set(requested_groups)
    for scope in scopes:
        effective_groups.update(definition["scope_groups"].get(scope, []))
    if profile == "comprehensive" or scopes.intersection(definition["comprehensive_scopes"]):
        result["effective"] = "comprehensive"
        effective_groups = set(groups)
        selected = set(names)
    else:
        heavy_names = set(declared)
        selected = set(names) - heavy_names if profile == "normal" else set(definition["debug_baseline"]).intersection(names) if profile == "debug-residual" else set()
        selected.update(name for group in effective_groups for name in groups[group]["tests"] if name in names)
    if not selected:
        raise ValueError("The selected profile has no rows on this platform")
    result.update(selected=[name for name in names if name in selected], requested_heavy_groups=sorted(requested_groups),
                  effective_heavy_groups=sorted(effective_groups), definition_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                  debug_policy=definition["debug_policy"], routine_scope=definition["routine_scope"],
                  known_release_blockers=definition["known_release_blockers"],
                  omitted_heavy=[{**group, "tests": [name for name in group["tests"] if name in names and name not in selected]}
                                 for group in groups.values() if any(name in names and name not in selected for name in group["tests"])])
    return result


def validate_request(profile: str, heavy_groups: list[str], change_scopes: list[str],
                     include_tests_regex: str | None = None, tests_regex: str | None = None,
                     failures_first: Path | None = None, root: Path = ROOT) -> dict:
    """Refuse invalid source-only requests before costly native work, not qualify rows."""
    if profile not in PROFILES:
        raise ValueError("Unknown test profile")
    for expression in (include_tests_regex, tests_regex):
        if expression is not None:
            try:
                re.compile(expression)
            except re.error as error:
                raise ValueError(f"Invalid test selection regular expression: {error}") from error
    if profile == "risk-preflight" and (tests_regex is not None or failures_first is not None):
        raise ValueError("Risk preflight cannot be narrowed or use prior failure ordering; run final qualification separately")
    definition = json.loads((root / "tests/release_test_profiles.json").read_text(encoding="utf-8"))
    if definition.get("schema") != "bpr.release-test-profiles.v1":
        raise ValueError("Unknown release test profile schema")
    groups, scopes = set(heavy_groups), set(change_scopes)
    known_groups = {group["id"] for group in definition["groups"]}
    known_scopes = set(definition["scope_groups"]) | set(definition["comprehensive_scopes"])
    if groups - known_groups or scopes - known_scopes:
        raise ValueError("Unknown heavy group or change scope")
    if profile in {"normal", "debug-residual"} and not scopes:
        raise ValueError("Normal qualification requires explicit --change-scope; unknown risk requires comprehensive")
    if profile == "heavy" and not groups:
        raise ValueError("Heavy qualification requires explicit --heavy-group")
    if profile == "risk-preflight" and (groups or scopes):
        raise ValueError("Risk preflight does not classify or replace final qualification scope")
    if profile == "hostile" and (groups or scopes):
        raise ValueError("The hostile profile is a stress run, not a qualification scope")
    if "routine" in scopes and len(scopes) != 1:
        raise ValueError("Routine cannot hide another declared change scope")
    if "incremental" in scopes and not include_tests_regex:
        raise ValueError("Incremental qualification requires explicit --include-tests-regex patch regressions")
    return dict(schema="bpr.test-request.v1", requested=profile,
                effective="comprehensive" if profile == "comprehensive" or scopes.intersection(definition["comprehensive_scopes"]) else profile,
                change_scopes=sorted(scopes), heavy_groups=sorted(groups), focused_regression_regex=include_tests_regex,
                qualification_started=False,
                note="Source-only request validation; native inventory, matches, configuration, scheduling and all qualification remain required.")


def validate_native_configuration(manifest: dict, configuration: str = "Debug", label: str = "Debug residual") -> None:
    """Require the requested CTest mode and its actual generated build cache."""
    if any(row.get("config") != configuration for row in manifest["tests"]):
        raise ValueError(f"{label} requires an actual {configuration} preset")
    row = next((row for row in manifest["tests"]
                if row["name"] in {"qt_workbench_window_scale_100", "qt_workbench_overview"}), None)
    properties = {prop["name"]: prop["value"] for prop in row.get("properties", [])} if row else {}
    directory = Path(properties.get("WORKING_DIRECTORY", ""))
    cache = next((parent / "CMakeCache.txt" for parent in (directory, *directory.parents)
                  if directory.is_absolute() and (parent / "CMakeCache.txt").is_file()), None)
    if cache is None:
        raise ValueError(f"{label} build cache is unavailable")
    values = dict(re.findall(r"(?m)^([^/#:=]+):[^=]*=(.*)$", cache.read_text(encoding="utf-8")))
    configurations = values.get("CMAKE_CONFIGURATION_TYPES", "")
    if (configuration not in configurations.split(";") if configurations else values.get("CMAKE_BUILD_TYPE") != configuration):
        raise ValueError(f"{label} cache does not build {configuration}")


def committed_tooling_pin(root: Path) -> dict:
    """Bind the declared test dependency; MASK owns deployment verification."""
    locked = subprocess.run(["git", "show", "HEAD:.mask.lock.json"], cwd=root,
                            check=True, capture_output=True).stdout
    value = json.loads(locked)
    if (not isinstance(value, dict) or not isinstance(value.get("packages"), list)
            or not all(isinstance(row, dict) for row in value["packages"])):
        raise ValueError("Committed MASK lock has an invalid package inventory")
    rows = [row for row in value["packages"]
            if row.get("source") == "agentskills" and row.get("id") == "spec-toolkit-core"]
    if len(rows) != 1:
        raise ValueError("Committed MASK lock must select exactly one spec-toolkit-core test dependency")
    row = rows[0]
    if (not re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", row.get("commit", ""))
            or not re.fullmatch(r"sha256:[0-9a-f]{64}", row.get("payload_digest", ""))):
        raise ValueError("Committed spec-toolkit-core test dependency has an invalid pin")
    return {"lock_source": "HEAD:.mask.lock.json", "lock_sha256": hashlib.sha256(locked).hexdigest(),
            "source": row["source"], "id": row["id"], "commit": row["commit"],
            "payload_digest": row["payload_digest"]}


def tooling_preflight(expected: list[str], preset: str, jobs: int, output: Path, ctest: str, root: Path) -> dict | None:
    names = [name for name in expected if name in TOOLING_PREFLIGHT]
    if not names:
        return None
    report = {"schema": "bpr.test-preflight.v1", "expected": names, "passed": False}
    started = time.monotonic()
    try:
        report["declared_dependency"] = committed_tooling_pin(root)
        expression = "^(" + "|".join(re.escape(name) for name in names) + ")$"
        command = [ctest, "--preset", preset, "--parallel", str(jobs), "--output-on-failure",
                   "--no-tests=error", "--tests-regex", expression,
                   "--output-log", str(output / "preflight.log"),
                   "--output-junit", str(output / "preflight-junit.xml")]
        report["command"] = command
        completed = subprocess.run(command, cwd=root, check=False)
        report["ctest_exit_code"] = completed.returncode
        results = read_junit(output / "preflight-junit.xml", time.monotonic() - started)
        report["results"] = results
        actual = [row["name"] for row in results["tests"]]
        report["complete"] = Counter(actual) == Counter(names)
        report["passed"] = (report["complete"] and completed.returncode == 0
                            and results["counts"].get("passed", 0) == len(names))
    except (OSError, ValueError, KeyError, TypeError, ET.ParseError, subprocess.CalledProcessError) as error:
        report["error"] = str(error)
    report["wall_seconds"] = time.monotonic() - started
    (output / "preflight.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


def bootstrap_inputs(root: Path, manifest: dict, ctest: str) -> str:
    """Seal same-invocation source/bootstrap inputs; never authorize native reuse."""
    names = subprocess.check_output(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"], cwd=root).decode().split("\0")
    files = {root / name for name in names if name}
    # The three source gates import the actual pinned deployment, outside Git.
    helper = root / ".agents/skills/spec-toolkit-core"
    if not helper.is_dir():
        raise ValueError("Pinned bootstrap deployment is unavailable")
    files.update(path for path in helper.resolve().rglob("*")
                 if path.is_file() and "__pycache__" not in path.parts and path.suffix != ".pyc")
    for tool in (ctest, "cmake", "git", sys.executable):
        found = shutil.which(tool)
        if found is None:
            raise ValueError(f"Unknown bootstrap tool: {tool}")
        files.add(Path(found).resolve())
    digest = hashlib.sha256()
    for path in sorted(files, key=str):
        if not path.is_file():
            raise ValueError("Unknown bootstrap input type")
        digest.update(str(path).encode())
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    digest.update(json.dumps(manifest, sort_keys=True).encode())
    # Values stay private; their digest detects changed tool/native path options.
    digest.update(json.dumps(dict(os.environ), sort_keys=True).encode())
    digest.update(repr((sys.version, sys.flags, sys.platform, os.name)).encode())
    return digest.hexdigest()


def reusable_bootstrap(report: dict | None, invocation: str, identity: str | None) -> list[str]:
    """Only complete passing proof produced by this live invocation can be reused."""
    if not isinstance(report, dict) or identity is None:
        return []
    names = report.get("expected", [])
    results = report.get("results", {})
    if not isinstance(names, list) or not all(isinstance(name, str) for name in names) or not isinstance(results, dict):
        return []
    rows = results.get("tests", [])
    if not isinstance(rows, list) or not all(isinstance(row, dict) and isinstance(row.get("name"), str) and row.get("status") == "passed" for row in rows):
        return []
    if (report.get("invocation_id") != invocation or report.get("input_identity") != identity
            or not report.get("passed") or not report.get("complete")
            or report.get("ctest_exit_code") != 0 or set(names) - TOOLING_PREFLIGHT
            or len(names) != len(set(names)) or not names
            or results.get("counts") != {"passed": len(names)}
            or Counter(row["name"] for row in rows) != Counter(names)):
        return []
    return names


def failure_priority(manifest: dict, expected: list[str], preset: str, previous: Path) -> dict:
    """Use prior failures only as ordering hints; preserve current fixture/dependency groups."""
    content = previous.read_bytes()
    report = json.loads(content)
    if not isinstance(report, dict) or report.get("schema") != "bpr.test-timings.v1" or report.get("preset") != preset:
        raise ValueError("Failure-first ordering needs a timing report from the same preset")
    tests = report.get("tests")
    if not isinstance(tests, list) or any(not isinstance(row, dict) or not isinstance(row.get("name"), str)
                                         or row.get("status") not in {"passed", "failed", "skipped"} for row in tests):
        raise ValueError("Invalid previous test results for failure-first ordering")
    names = [row["name"] for row in tests]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate previous test results for failure-first ordering")
    failures = {row["name"] for row in tests if row["status"] == "failed"}
    absent = failures - set(expected)
    if absent:
        raise ValueError("Previous failures are not selected; reconcile removed/renamed rows or include their current obligations: "
                         + ", ".join(sorted(absent)))
    graph = {row["name"]: set() for row in manifest["tests"]}
    fixtures = {}
    def values(value):
        return value.split(";") if isinstance(value, str) else value
    for row in manifest["tests"]:
        name = row["name"]
        props = {item["name"]: item["value"] for item in row.get("properties", [])}
        for dependency in values(props.get("DEPENDS", [])):
            if dependency not in graph:
                raise ValueError("Unknown CTest dependency: " + dependency)
            graph[name].add(dependency)
            graph[dependency].add(name)
        for property_name in ("FIXTURES_SETUP", "FIXTURES_REQUIRED", "FIXTURES_CLEANUP"):
            for fixture in values(props.get(property_name, [])):
                fixtures.setdefault(fixture, set()).add(name)
    for members in fixtures.values():
        for name in members:
            graph[name].update(members - {name})
    priority = set(failures)
    pending = list(failures)
    while pending:
        for name in graph[pending.pop()] - priority:
            priority.add(name)
            pending.append(name)
    if priority - set(expected):
        raise ValueError("Failure-first ordering would split a selected fixture/dependency group; include: "
                         + ", ".join(sorted(priority - set(expected))))
    return dict(previous_report=str(previous.resolve()), previous_sha256=hashlib.sha256(content).hexdigest(),
                previous_failures=[name for name in expected if name in failures],
                first=[name for name in expected if name in priority],
                remaining=[name for name in expected if name not in priority],
                policy="Collect all selected results, failures first then normal remainder; no prior verdict reuse")


def write_ctest_selection(path: Path, names: list[str]) -> None:
    """Write exact CTest names in manifest order without expanding the command line."""
    if any("\n" in name or "\r" in name for name in names):
        raise ValueError("CTest selection names must fit one line")
    path.write_text("\n".join(names) + "\n", encoding="utf-8")


def run_failure_first_batches(ctest: str, preset: str, jobs: int, root: Path, output: Path,
                              priority: dict, reused: list[str]) -> tuple[dict, int]:
    """Keep CTest's locks, native ordering and cleanup; collect both batches even on failure."""
    rows, batches = [], []
    combined = ET.Element("testsuite")
    code = 0
    started = time.monotonic()
    for label, names in (("previous-failures", priority["first"]), ("remaining", priority["remaining"])):
        names = [name for name in names if name not in reused]
        if not names:
            continue
        junit, log = output / (label + "-junit.xml"), output / (label + "-ctest.log")
        selection_file = output / (label + "-tests.txt")
        write_ctest_selection(selection_file, names)
        command = [ctest, "--preset", preset, "--parallel", str(jobs), "--output-on-failure", "--no-tests=error",
                   "--tests-from-file", str(selection_file),
                   "--output-log", str(log), "--output-junit", str(junit)]
        print(f"Failure-first batch {label}: {len(names)} selected rows; collect-all", flush=True)
        before = time.monotonic()
        completed = subprocess.run(command, cwd=root, check=False)
        code = code or completed.returncode
        batch = dict(name=label, selected=names, command=command, ctest_exit_code=completed.returncode,
                     seconds=time.monotonic() - before, junit=str(junit), log=str(log), selection_file=str(selection_file))
        try:
            result = read_junit(junit, batch["seconds"])
            batch["complete"] = Counter(row["name"] for row in result["tests"]) == Counter(names)
            rows.extend(result["tests"])
            combined.extend(ET.parse(junit).getroot().iter("testcase"))
            if not batch["complete"] or result["counts"].get("failed", 0):
                code = code or 1
        except (OSError, ValueError, KeyError, ET.ParseError) as error:
            batch.update(complete=False, diagnostic_error=str(error))
            code = code or 1
        batches.append(batch)
        # Keep an incremental structured receipt if a later invocation is interrupted.
        (output / "batches.json").write_text(json.dumps(batches, indent=2) + "\n", encoding="utf-8")
    result = summarize(rows, time.monotonic() - started)
    combined.attrib.update(name=preset + ":failure-first", tests=str(len(rows)),
                           failures=str(result["counts"].get("failed", 0)),
                           skipped=str(result["counts"].get("skipped", 0)), time=str(result["wall_seconds"]))
    ET.ElementTree(combined).write(output / "junit.xml", encoding="utf-8", xml_declaration=True)
    result["batches"] = batches
    return result, code


# Only dedicated timing courses. Mixed functional and resource courses stay.
DEBUG_TIMINGS = frozenset({
    "application_large_review_history", "application_large_review_launch",
    "application_large_review_responsiveness", "application_large_review_active_work",
    "application_large_review_pathological", "application_large_review_prepared_open",
    "core_diff_compute_benchmark", "application_source_pr_search_performance",
})


def final_selection(selection: dict, manifest: dict, include_tests_regex: str | None, tests_regex: str | None,
                    omit_debug_timings: bool, root: Path) -> list[str]:
    """Apply all filters before accounting for focused and heavy obligations."""
    all_names = [test["name"] for test in manifest["tests"]]
    included = [name for name in all_names if include_tests_regex is not None and re.search(include_tests_regex, name)]
    if include_tests_regex is not None and not included:
        raise ValueError("The requested focused regression inclusion matched no tests")
    if "incremental" in selection["change_scopes"] and not included:
        raise ValueError("Incremental qualification requires explicit --include-tests-regex patch regressions")
    included_names = set(selection["selected"]) | set(included)
    selection["selected"] = [name for name in all_names if name in included_names]
    expected = [name for name in selection["selected"] if tests_regex is None or re.search(tests_regex, name)]
    if selection["requested"] == "hostile":
        # RFC-BPR-0136. A row DISABLED as a classified defect (each names its
        # remedy card in tests/) is left out and listed, not run as a skip.
        disabled = disabled_rows(manifest)
        selection["excluded_disabled"] = [name for name in expected if name in disabled]
        expected = [name for name in expected if name not in disabled]
    if omit_debug_timings or selection["requested"] == "debug-residual":
        selection["omitted_debug_timings"] = [name for name in all_names if name in DEBUG_TIMINGS]
        expected = [name for name in expected if name not in DEBUG_TIMINGS]
    executed = set(expected)
    missing = set(included) - executed
    if "incremental" in selection["change_scopes"] and missing:
        raise ValueError("Incremental selection drops required regressions: " + ", ".join(sorted(missing)))
    selection["focused_regressions"] = [name for name in included if name in executed]
    if selection["requested"] in {"normal", "heavy", "debug-residual", "comprehensive"} and selection["definition_sha256"]:
        groups = json.loads((root / "tests/release_test_profiles.json").read_text())["groups"]
        omitted = set(all_names) - executed
        selection["omitted_heavy"] = [{**group, "tests": [name for name in group["tests"] if name in omitted]}
                                      for group in groups if omitted.intersection(group["tests"])]
    if not expected:
        raise ValueError("The selected CTest preset contains no tests")
    selection["selected"] = expected
    return expected


def run_locked_suite(preset: str, jobs: int, output: Path, ctest: str, root: Path, tests_regex: str | None = None,
                     profile: str = "comprehensive", heavy_groups: list[str] | None = None, change_scopes: list[str] | None = None,
                     include_tests_regex: str | None = None, failures_first: Path | None = None, stress: dict | None = None, omit_debug_timings: bool = False) -> int:
    if sys.flags.optimize or os.environ.get("PYTHONOPTIMIZE"):
        raise ValueError("Qualification requires Python assertions enabled (no -O/PYTHONOPTIMIZE)")
    if profile == "risk-preflight" and (tests_regex is not None or failures_first is not None):
        raise ValueError("Risk preflight cannot be narrowed or use prior failure ordering; run final qualification separately")
    runner_started = time.monotonic()
    output.mkdir(parents=True, exist_ok=False)
    manifest = subprocess.run([ctest, "--preset", preset, "--show-only=json-v1"], cwd=root,
                              check=True, text=True, capture_output=True)
    selected = json.loads(manifest.stdout)
    validate_schedule(selected)
    if profile == "debug-residual" or omit_debug_timings:
        validate_native_configuration(selected)
    if profile == "risk-preflight":
        modes = {row.get("config") for row in selected["tests"]}
        if len(modes) != 1 or not modes.issubset({"Release", "Debug"}):
            raise ValueError("Risk preflight requires a native Release or Debug graph")
        validate_native_configuration(selected, next(iter(modes)), "Risk preflight")
    all_names = [test["name"] for test in selected["tests"]]
    selection = select_profile(all_names, profile, heavy_groups, change_scopes, root)
    expected = final_selection(selection, selected, include_tests_regex, tests_regex, omit_debug_timings, root)
    priority = failure_priority(selected, expected, preset, failures_first) if failures_first is not None else None
    if priority is not None:
        selection["failure_priority"] = priority
    (output / "manifest.json").write_text(manifest.stdout, encoding="utf-8")
    # RFC-BPR-0136. The hostile conditions are the profile's unless given;
    # any run may ask for them, and the reports record them.
    given = stress or {}
    conditions = None
    if profile == "hostile" or any(value is not None for value in given.values()):
        conditions = stress_conditions(given.get("time_scale"), given.get("contend"), given.get("jitter_seed"), given.get("font_stretch"),
                                       selection.get("conditions") if profile == "hostile" else None)
        selection["stress"] = {key: value for key, value in conditions.items() if key != "environment"}
    selection.update(selected=expected, selection_regex=tests_regex, focused_regression_regex=include_tests_regex,
                     omitted=sorted(set(all_names) - set(expected)), manifest_sha256=hashlib.sha256(manifest.stdout.encode()).hexdigest())
    (output / "selection.json").write_text(json.dumps(selection, indent=2) + "\n", encoding="utf-8")
    print(f"Admitted profile {selection['requested']} -> {selection['effective']}: {len(expected)}/{len(all_names)} rows; {len(selection['omitted'])} omitted (not qualified)", flush=True)
    if profile == "risk-preflight":
        print(selection["note"], flush=True)
    invocation = uuid.uuid4().hex
    identity = None
    identity_error = None
    if TOOLING_PREFLIGHT.intersection(all_names):
        try:
            identity = bootstrap_inputs(root, selected, ctest)
        except (OSError, ValueError, subprocess.CalledProcessError) as error:
            identity_error = str(error)
    preflight = tooling_preflight(all_names, preset, jobs, output, ctest, root)
    if preflight is not None:
        preflight.update(invocation_id=invocation, input_identity=identity, input_error=identity_error,
                         scope="same-invocation-bootstrap; no cross-request or native qualification reuse")
        (output / "preflight.json").write_text(json.dumps(preflight, indent=2) + "\n", encoding="utf-8")
    if preflight is not None and not preflight["passed"]:
        report = summarize([], 0.0)
        report.update(preset=preset, jobs=jobs, full_graph_started=False, complete=False,
                      missing=expected, unexpected=[], not_run=expected,
                      preflight_wall_seconds=preflight["wall_seconds"],
                      total_runner_wall_seconds=time.monotonic() - runner_started,
                      reason="tooling prerequisite preflight failed", profile_selection=selection)
        (output / "timings.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(f"Full graph not started: tooling prerequisite preflight failed; {len(expected)} tests not run", file=sys.stderr)
        print(f"Preflight report: {output / 'preflight.json'}", file=sys.stderr)
        return preflight.get("ctest_exit_code", 1) or 1
    current_identity = None
    if identity is not None:
        try:
            current_identity = bootstrap_inputs(root, selected, ctest)
        except (OSError, ValueError, subprocess.CalledProcessError):
            pass
    reused = sorted(set(reusable_bootstrap(preflight, invocation, current_identity)).intersection(expected))
    if priority is not None:
        # Connected bootstrap rows cannot be removed from a fixture/dependency group.
        reused = [name for name in reused if name not in priority["first"]]
    fresh = [name for name in expected if name not in reused]
    command = [ctest, "--preset", preset, "--parallel", str(jobs), "--output-on-failure",
               "--no-tests=error", "--output-log", str(output / "ctest.log"),
               "--output-junit", str(output / "junit.xml")]
    started = time.monotonic()
    if conditions is not None:
        print("Hostile conditions: " + json.dumps(selection["stress"]), flush=True)
    with stressed(conditions, root) as worker_pids:
        if priority is not None and priority["first"]:
            report, batch_code = run_failure_first_batches(ctest, preset, jobs, root, output, priority, reused)
            completed = subprocess.CompletedProcess(command, batch_code)
        elif fresh:
            if set(expected) != set(all_names):
                selection_file = output / "selected-tests.txt"
                write_ctest_selection(selection_file, expected)
                command.extend(["--tests-from-file", str(selection_file)])
            if reused:
                command.extend(["--exclude-regex", "^(" + "|".join(re.escape(name) for name in reused) + ")$"])
            completed = subprocess.run(command, cwd=root, check=False)
            report = read_junit(output / "junit.xml", time.monotonic() - started)
        else:
            completed = subprocess.CompletedProcess(command, 0)
            report = summarize([], 0.0)
    elapsed = time.monotonic() - started
    if reused:
        proof_rows = [row for row in preflight["results"]["tests"] if row["name"] in reused]
        report = {**report, **summarize(report["tests"] + [{**row, "evidence": "same-invocation-preflight"} for row in proof_rows], elapsed)}
    actual = [row["name"] for row in report["tests"]]
    complete = Counter(actual) == Counter(expected)
    final_identity = None
    if identity is not None:
        try:
            final_identity = bootstrap_inputs(root, selected, ctest)
        except (OSError, ValueError, subprocess.CalledProcessError):
            pass
        complete = complete and identity == current_identity == final_identity
    report.update(preset=preset, jobs=jobs, ctest_exit_code=completed.returncode,
                  qualification_scope={"fresh": fresh, "reused": reused,
                      "reuse_scope": "same-invocation-bootstrap", "cross_request_reuse": "unready", "native_reuse": False,
                      "input_identity": identity, "input_identity_after_preflight": current_identity, "input_identity_after_execution": final_identity,
                      "release_gate_substitution": False, "required_debug": selection.get("debug_policy", "comprehensive affected-native Debug")},
                  complete=complete, full_graph_started=True, full_graph_selected=set(expected) == set(all_names), selection_regex=tests_regex,
                  profile_selection=selection,
                  stress=None if conditions is None else {**selection["stress"], "worker_pids": worker_pids},
                  preflight_wall_seconds=preflight["wall_seconds"] if preflight else 0.0,
                  total_runner_wall_seconds=time.monotonic() - runner_started,
                  missing=sorted(set(expected) - set(actual)),
                  not_run=sorted(set(expected) - set(actual)),
                  unexpected=sorted(set(actual) - set(expected)))
    (output / "timings.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print_report(report)
    if preflight is not None:
        print(f"Prerequisite preflight: {preflight['wall_seconds']:.2f}s; total runner wall: {report['total_runner_wall_seconds'] / 60:.2f} min")
    print(f"Timing report: {output / 'timings.json'}")
    if not complete:
        print("CTest result inventory differs from the selected preset", file=sys.stderr)
    if profile == "risk-preflight" and report["counts"].get("skipped", 0):
        print("Risk preflight did not pass: required checks were skipped", file=sys.stderr)
    return completed.returncode or (1 if not complete or report["counts"].get("failed", 0)
                                   or profile == "risk-preflight" and report["counts"].get("skipped", 0) else 0)


def phase_results(output: Path) -> dict:
    """Link structured native evidence without scraping console output or granting pass credit."""
    result = {"reports": {name: str((output / name).resolve()) for name in
                          ("manifest.json", "selection.json", "preflight.json", "timings.json", "junit.xml", "ctest.log", "batches.json")
                          if (output / name).is_file()}}
    for name in ("timings.json", "preflight.json"):
        path = output / name
        if not path.is_file():
            continue
        try:
            report = json.loads(path.read_text(encoding="utf-8"))
            rows = report.get("results", report)
            result[name] = {"complete": report.get("complete"), "counts": rows.get("counts", {}),
                            "failed": [row["name"] for row in rows.get("tests", []) if row["status"] == "failed"],
                            "skipped": [row["name"] for row in rows.get("tests", []) if row["status"] == "skipped"],
                            "missing": report.get("missing", []), "unexpected": report.get("unexpected", []),
                            "not_run": report.get("not_run", [])}
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
            result[name] = {"diagnostic_error": str(error)}
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preset", default="dev")
    parser.add_argument("--jobs", type=int, default=4, help="Bounded CTest concurrency; exclusive courses stay serial; only audited correctness may overlap")
    parser.add_argument("--output-dir", type=Path, help="New directory for this run's log, JUnit and timing report")
    parser.add_argument("--omit-debug-timings", action="store_true", help="Apply the dedicated timing exclusions to native Debug release qualification")
    parser.add_argument("--tests-regex", help="Bounded selection from the validated preset; the existing tooling preflight still runs")
    parser.add_argument("--profile", choices=list(PROFILES), default="comprehensive",
                        help="Normal release checks, named heavy obligations, every configured row (default), early risk discovery only, "
                             "or the hostile stress run (RFC-BPR-0136)")
    parser.add_argument("--time-scale", type=float, help="BPR_TEST_TIME_SCALE for every row: state-wait ceilings and fixture start-up waits, never below 1")
    parser.add_argument("--contend", type=int, help="Start this many CPU- and fsync-heavy workers for the run, stopped by their own process IDs")
    parser.add_argument("--jitter-seed", type=int, help="BPR_TEST_JITTER_SEED for every row; the hostile profile draws one when none is given")
    parser.add_argument("--font-stretch", type=int, help="BPR_TEST_FONT_STRETCH (101-200) for the Qt rows: the platform font made wider")
    parser.add_argument("--heavy-group", action="append", default=[], help="Explicit heavy obligation group; repeat for several groups")
    parser.add_argument("--change-scope", action="append", default=[], help="Declared owning change scope; unknown/broad/toolchain/Qt/platform escalates to comprehensive")
    parser.add_argument("--include-tests-regex", help="Add named patch regressions to a normal profile without dropping its baseline")
    parser.add_argument("--failures-first", type=Path, help="Prior same-preset timings.json: run its failed fixture/dependency groups first, then collect all remaining selected rows")
    parser.add_argument("--phase-ledger", type=Path, help="Append this attempt to an existing request ledger, including refusal/failure")
    parser.add_argument("--phase-context", type=Path, help="Nonsecret JSON source/config/tools/cache/lease facts for --phase-ledger")
    parser.add_argument("--validate-request", action="store_true", help="Validate scope/group/regex syntax only; no configure, build, CTest or qualification")
    parser.add_argument("--report-log", type=Path, help="Only summarize an existing CTest console log")
    parser.add_argument("--json", action="store_true", help="Print a JSON report when reading --report-log")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.validate_request and (args.output_dir or args.phase_ledger or args.phase_context or args.report_log):
        parser.error("--validate-request cannot produce test outputs or phase receipts")
    if args.report_log:
        report = read_log(args.report_log)
        print(json.dumps(report, indent=2)) if args.json else print_report(report)
        return 0
    if args.validate_request:
        print(json.dumps(validate_request(args.profile, args.heavy_group, args.change_scope,
                                         args.include_tests_regex, args.tests_regex, args.failures_first), indent=2))
        return 0
    # CTest runs an exclusive row alone, so a build nested in one may use the
    # machine. A row reads this only when the producer set no
    # CMAKE_BUILD_PARALLEL_LEVEL; before this, the composition contract's
    # nested Release build ran two jobs wide on every producer that forgot to.
    if not os.environ.get("BPR_EXCLUSIVE_ROW_BUILD_JOBS"):
        os.environ["BPR_EXCLUSIVE_ROW_BUILD_JOBS"] = str(EXCLUSIVE_ROW_BUILD_JOBS)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")
    output = args.output_dir or ROOT / "build/test-results" / args.preset / stamp
    if bool(args.phase_ledger) != bool(args.phase_context):
        parser.error("--phase-ledger and --phase-context are required together")
    stress = dict(time_scale=args.time_scale, contend=args.contend, jitter_seed=args.jitter_seed, font_stretch=args.font_stretch)
    if not args.phase_ledger:
        return run_suite(args.preset, args.jobs, output.resolve(), tests_regex=args.tests_regex,
                         profile=args.profile, heavy_groups=args.heavy_group, change_scopes=args.change_scope, include_tests_regex=args.include_tests_regex, failures_first=args.failures_first,
                         stress=stress, omit_debug_timings=args.omit_debug_timings)
    import release_phase_ledger as ledger
    context = json.loads(args.phase_context.read_text(encoding="utf-8"))
    context.update(preset=args.preset, jobs=args.jobs, output=str(output.resolve()), selection_regex=args.tests_regex,
                   profile=args.profile, heavy_groups=args.heavy_group, change_scopes=args.change_scope, focused_regressions=args.include_tests_regex,
                   failures_first=str(args.failures_first.resolve()) if args.failures_first else None)
    identity = ledger.begin(args.phase_ledger, "qualification", context, sys.argv)
    started = time.monotonic()
    output_existed = output.exists()
    try:
        code = run_suite(args.preset, args.jobs, output.resolve(), tests_regex=args.tests_regex,
                         profile=args.profile, heavy_groups=args.heavy_group, change_scopes=args.change_scope, include_tests_regex=args.include_tests_regex, failures_first=args.failures_first,
                         stress=stress, omit_debug_timings=args.omit_debug_timings)
    except Exception as error:
        ledger.finish(args.phase_ledger, identity, outcome="refused", seconds=time.monotonic() - started, exit_code=None,
                      detail=str(error), results={"reports": {}, "diagnostic_note": "Output existed before this attempt; not attributed"}
                      if output_existed else phase_results(output))
        raise
    ledger.finish(args.phase_ledger, identity, outcome="passed" if code == 0 else "failed", seconds=time.monotonic() - started,
                  exit_code=code, results=phase_results(output))
    return code


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError, KeyError, ET.ParseError, subprocess.CalledProcessError) as error:
        print(f"Test suite failed: {error}", file=sys.stderr)
        sys.exit(1)
