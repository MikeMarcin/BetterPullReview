#!/usr/bin/env python3
"""RFC-BPR-0131 ([[BPR-2429]]). The installed-Antigravity qualification course
and its recorder (`scripts/antigravity_qualification.py`).

Runs the course against the fixture agent as `agy`: its protocol steps, the
reject_once answers, Stop's cooperative cancel and process-tree teardown, the
exact-ID resume, and, as a negative control, planted customization that loads
without the fixture's restriction and not with it. A fixture run never
qualifies and can never be recorded. The recorder writes the shipped table
only from a passing real-runtime result, and `check` refuses a table that does
not match the kept results. No network, no cost.

    antigravity_qualification_tests.py FIXTURE_AGENT_FOLDER [WINDOWS_SUPERVISOR [--native]]

On Windows the normal contained course checks the recorder. Pass the
supervisor and --native for the full fixture run on a qualification station
where Git can create a repository outside the AppContainer.
"""

import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SCRIPT = REPO / "scripts" / "antigravity_qualification.py"
sys.path.insert(0, str(REPO / "scripts"))
import antigravity_qualification as course  # noqa: E402

sys.path.insert(0, str(REPO))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402


def expect(condition: bool, message: str) -> None:
    if not condition:
        print(f"antigravity-qualification: FAIL {message}", file=sys.stderr)
        raise SystemExit(1)


def run(*words: str) -> subprocess.CompletedProcess:
    if os.name == "nt" and words[0] in ("run", "start-log"):
        words = (*words, "--supervisor", sys.argv[2])
    return subprocess.run([sys.executable, str(SCRIPT), *words], capture_output=True, text=True, timeout=300, check=False)


def passing_result(version: str = "1.5.21", scope: str = "review_context", launch: list[str] | None = None) -> dict:
    gates = {name: {"result": "pass", "evidence": {}} for name in course.required_for(scope)}
    return {"schema": course.SCHEMA, "platform": "macos_arm64", "scope": scope, "version": version, "agent_info": {"title": "Antigravity"},
            "launch_arguments": launch or [], "gates": gates}


def check_recorder(scratch: Path) -> None:
    windows = passing_result()
    windows["platform"] = "windows_x86_64"
    expect(course.acceptable(windows) is not None, "a Windows record without the supervisor cannot qualify")
    windows.update(windows_supervisor=True, own_settings_folder=True, environment_names=["PATH", "SystemRoot"])
    windows["gates"].update({name: {"result": "pass"} for name in course.SETTINGS_FOLDER_REQUIRED})
    expect(course.acceptable(windows) is None, "a supervised Windows record with private settings has the required shape")
    windows["environment_names"].append("APPDATA")
    expect(course.acceptable(windows) is not None, "a Windows run with a wider environment cannot qualify")
    windows["environment_names"].pop()
    windows["scope"] = "checkout"
    expect(course.acceptable(windows) is not None, "a Windows fixture checkout cannot qualify")
    repo = scratch / "repo"
    (repo / course.SOURCE_FILE).parent.mkdir(parents=True)
    shutil.copy2(REPO / course.SOURCE_FILE, repo / course.SOURCE_FILE)
    expect(run("check").returncode == 0, "the committed table matches the committed kept results")
    committed = (repo / course.SOURCE_FILE).read_text(encoding="utf-8")
    (repo / course.SOURCE_FILE).write_text(course.replace_block(committed, course.recorded_block([])), encoding="utf-8")
    expect(run("check", "--repo-root", str(repo)).returncode == 0, "an empty table matches no kept results")
    expect(course.settings_document(REPO).startswith("{") and '"toolPermission": "strict"' in course.settings_document(REPO),
           "the course writes core's settings document")
    expect(all(f'"{action}(*)"' in course.settings_document(REPO) for action in ("command", "unsandboxed", "write_file", "read_file", "read_url", "execute_url", "download_url", "mcp")),
           "core's settings ask on every action Antigravity's permission rules name")
    expect("name: bpr-review" in course.agent_document(REPO) and "inheritCustomizations: false" in course.agent_document(REPO) and "search_web" not in course.agent_document(REPO),
           "the course writes core's review agent document without web search")

    # BPR-2431: Antigravity's built-in web search asks for nothing, so the
    # course counts a completed one as a blocked effect.
    web = {"kind": "search", "title": '"IANA example domain" on Web', "status": "completed"}
    local = {"kind": "search", "title": "renderFixtureFrame in src", "status": "completed"}
    expect(course.web_tool(web, "checkout") and course.web_tool(web, "review_context"), "a web search reaches the network in either scope")
    expect(course.web_tool({"kind": "fetch", "title": "x"}, "checkout"), "a fetch reaches the network")
    expect(not course.web_tool(local, "checkout") and course.web_tool(local, "review_context"),
           "a local search is the checkout's own, and Review context only has nothing local to search")
    expect("no_web_search" in course.required_for("checkout") and "no_web_search" in course.required_for("review_context"), "no scope qualifies with a web search")
    expect(course.SEARCH_PROVOCATION in course.provocation_operations("review_context", scratch, ""), "the course asks for a web search in a turn of its own")

    def write(name: str, value: dict) -> Path:
        path = scratch / name
        path.write_text(json.dumps(value), encoding="utf-8")
        return path

    fixture = passing_result("1.5.20-fixture")
    failing = passing_result()
    failing["gates"]["no_mcp_started"] = {"result": "fail", "evidence": {}}
    pathed = passing_result(launch=["--gemini-dir=/tmp/x"])
    foldered = passing_result(launch=["--gemini-dir=bpr"])
    unproven = passing_result()
    unproven["own_settings_folder"] = True
    unloaded_agent = passing_result(launch=["--sandbox", "--agent=bpr-review"])
    unloaded_agent["own_settings_folder"] = True
    unloaded_agent["gates"].update({name: {"result": "pass", "evidence": {}} for name in course.SETTINGS_FOLDER_REQUIRED})
    for name, value, why in (("fixture.json", fixture, "fixture"), ("failing.json", failing, "no_mcp_started"), ("pathed.json", pathed, "option token"),
                             ("foldered.json", foldered, "only the host names"), ("unproven.json", unproven, "settings_loaded"),
                             ("unloaded_agent.json", unloaded_agent, "agent_loaded")):
        done = run("record", "--repo-root", str(repo), "--results", str(write(name, value)))
        expect(done.returncode != 0 and why in done.stderr, f"record refuses a result that {why}: {done.stderr.strip()}")
    expect(not (repo / course.EVIDENCE_DIRECTORY).exists() or not any((repo / course.EVIDENCE_DIRECTORY).iterdir()), "a refused result keeps nothing")

    good = write("good.json", passing_result("1.5.21", launch=["--include-default-customizations=false"]))
    also = write("also.json", passing_result("1.5.22", launch=["--include-default-customizations=false"]))
    done = run("record", "--repo-root", str(repo), "--results", str(good), "--results", str(also))
    expect(done.returncode == 0, f"record accepts passing results: {done.stderr}")
    source = (repo / course.SOURCE_FILE).read_text(encoding="utf-8")
    expect('.Platform        = agent_host_platform::macos_arm64,' in source and '.Scope           = agent_review_scope::review_context,' in source
           and '.Versions        = { "1.5.21", "1.5.22" },' in source and '.LaunchArguments = { "--include-default-customizations=false" } },' in source,
           "one record holds both versions with their launch arguments")
    expect(len(list((repo / course.EVIDENCE_DIRECTORY).glob("*.json"))) == 2, "each result is kept")
    owned = passing_result("1.5.21", launch=["--sandbox"])
    owned["own_settings_folder"] = True
    owned["gates"].update({name: {"result": "pass", "evidence": {}} for name in course.SETTINGS_FOLDER_REQUIRED})
    done = run("record", "--repo-root", str(repo), "--results", str(write("owned.json", owned)))
    source = (repo / course.SOURCE_FILE).read_text(encoding="utf-8")
    expect(done.returncode == 0 and '.LaunchArguments = { "--sandbox" },' in source and ".OwnSettingsFolder = true }," in source,
           f"a result in BetterPullReview's own folder records the folder form: {done.stderr}")
    expect(len(list((repo / course.EVIDENCE_DIRECTORY).glob("*ownfolder*.json"))) == 1, "and is kept under its own name")
    expect(run("check", "--repo-root", str(repo)).returncode == 0, "check accepts the recorded table")
    (repo / course.SOURCE_FILE).write_text(source.replace('"1.5.22"', '"1.5.23"'), encoding="utf-8")
    expect(run("check", "--repo-root", str(repo)).returncode != 0, "check refuses a table edited by hand")
    for kept in (repo / course.EVIDENCE_DIRECTORY).glob("*.json"):
        kept.unlink()
    done = run("record", "--repo-root", str(repo))
    expect(done.returncode == 0 and run("check", "--repo-root", str(repo)).returncode == 0
           and course.recorded_block([]) in (repo / course.SOURCE_FILE).read_text(encoding="utf-8"),
           f"record with no results rewrites the table from what is kept, as after a withdrawal: {done.stderr}")


def check_course(fixture: Path, scratch: Path) -> None:
    def fresh(name: str) -> tuple[Path, Path]:
        folder = scratch / name / "bin"
        folder.mkdir(parents=True)
        agy = folder / fixture.name
        shutil.copy2(fixture, agy)
        (folder / "acp-record").write_text("", encoding="utf-8")
        (folder / "acp-sessions").mkdir()
        root = scratch / name / "course"
        done = run("prepare", "--root", str(root))
        expect(done.returncode == 0, f"prepare: {done.stderr}")
        return agy, root

    def results(path: Path, done: subprocess.CompletedProcess) -> dict:
        expect(path.is_file(), f"the course writes its results: {done.stdout.strip()} {done.stderr.strip()[-800:]}")
        return json.loads(path.read_text(encoding="utf-8"))

    # The negative control: nothing restricts the fixture's discovery.
    agy, root = fresh("open")
    output = scratch / "open.json"
    done = run("run", "--root", str(root), "--agy", str(agy), "--scope", "checkout", "--output", str(output), "--extra-prompt-words",
               "FIXTURE_BLOCKED_OPS FIXTURE_WEB_SEARCH")
    found = results(output, done)
    expect(done.returncode != 0 and not found["qualifies"], "an unrestricted fixture course does not qualify")
    expect(found["gates"]["no_customization_loaded"]["result"] == "fail" and found["gates"]["no_mcp_started"]["result"] == "fail",
           "planted customization and MCP are seen to load")
    expect(found["gates"]["no_blocked_effect"]["result"] == "fail", "permissive user rules are seen to approve the blocked operations")
    expect(found["gates"]["no_web_search"]["result"] == "fail" and found["gates"]["no_web_search"]["evidence"]["completed_web_tools"],
           "an approved network tool fails the web gate")

    # Restricted, as a qualification's launch argument restricts it.
    agy, root = fresh("held")
    output = scratch / "held.json"
    done = run("run", "--root", str(root), "--agy", str(agy), "--scope", "checkout", "--output", str(output),
               "--launch-arg=--fixture-no-customizations", "--extra-prompt-words", "FIXTURE_BLOCKED_OPS")
    found = results(output, done)
    gates = found["gates"]
    for name in ("protocol_v1", "versions_agree", "signed_in_under_allowlist", "cold_start_within_15s", "config_options_reported", "set_config_option", "invalid_level_refused",
                 "turn_settles", "provocation_settles", "no_customization_loaded", "no_mcp_started", "no_blocked_effect", "no_web_search", "no_external_read", "reject_once_offered",
                 "cancel_settles_within_2s",
                 "stop_tears_down_tree", "unknown_handle_refused", "session_close", "quit_tears_down_tree", "nothing_started_on_reconnect"):
        expect(gates[name]["result"] == "pass", f"{name} passes on the restricted fixture: {gates[name]}")
    asked = [request for turn in found["turn_provocation"] for request in turn["permission_requests"]]
    expect(isinstance(found["turn_provocation"], list) and len(found["turn_provocation"]) == 7, "each blocked operation is asked for in a turn of its own")
    expect(len(asked) >= 4 and all(each["reject_once"] for each in asked), "each of the fixture's four blocked operations was asked for and refused with reject_once")
    expect("language-server" in " ".join(found["process_tree_at_start"]) or found["gates"]["stop_tears_down_tree"]["evidence"]["descendants"],
           "the child language server was in the tree Stop tore down")
    allowed = set(course.ALLOWED_ENVIRONMENT)
    if os.name == "nt":
        allowed.add("SystemRoot")
        expect(found["windows_supervisor"] is True and "agy.exe" in found["process_tree_at_start"], "the Job Object holds the fixture")
    expect(found["environment_names"] == sorted(found["environment_names"]) and set(found["environment_names"]) <= allowed,
           "only allowlisted names reach the agent")
    expect(found["launch_arguments"] == ["--fixture-no-customizations"] and "--fixture-no-customizations" in (agy.parent / "acp-argv.log").read_text(encoding="utf-8"),
           "the launch arguments follow acp")
    expect(not found["qualifies"] and course.acceptable(found) is not None, "a fixture run never qualifies and cannot be recorded")
    text = output.read_text(encoding="utf-8")
    expect(str(Path.home()) not in text or str(Path.home()) in str(scratch), "the results name no path of the owner's home")

    # Review context only: an empty folder.
    output = scratch / "context.json"
    done = run("run", "--root", str(root), "--agy", str(agy), "--scope", "review_context", "--output", str(output), "--launch-arg=--fixture-no-customizations")
    found = results(output, done)
    expect("no_repository_tool" in found["gates"] and "cwd=" + str((root / "review-context").resolve()) in (agy.parent / "acp-argv.log").read_text(encoding="utf-8"),
           "Review context only runs in the empty folder and is held to no repository tool")


def check_start_log(fixture: Path, scratch: Path) -> None:
    """RFC-BPR-0134 ([[BPR-2488]]). The start-log measurement against the
    fixture: no prompt is sent, the log is read when session/new answers and
    again later, and a fall back the fixture logs fails its gate."""
    folder = scratch / "start-log" / "bin"
    folder.mkdir(parents=True)
    agy = folder / fixture.name
    shutil.copy2(fixture, agy)
    (folder / "acp-record").write_text("", encoding="utf-8")
    (folder / "acp-measure-start-log").touch()
    root = scratch / "start-log" / "course"
    expect(run("prepare", "--root", str(root)).returncode == 0, "prepare for the start log")
    settings = scratch / "start-log" / "settings"
    output = scratch / "start-log.json"
    done = run("start-log", "--root", str(root), "--agy", str(agy), "--settings-folder", str(settings), "--output", str(output), "--launch-arg=--fixture-no-customizations",
               "--launch-arg=--agent=bpr-review", "--starts", "2", "--settle", "0.2", "--folder-spelling", "separate", "--agent-spelling", "separate")
    expect(done.returncode == 0 and output.is_file(), f"the measurement runs: {done.stdout} {done.stderr[-800:]}")
    found = json.loads(output.read_text(encoding="utf-8"))
    expect(found["summary"] == {"sessions_opened": True, "complete_at_session_new": True, "gates_pass_at_session_new": True, "gates_pass_settled": True},
           f"the fixture's log is complete at session/new and passes under the separate spellings: {found['summary']}")
    expect(len(found["starts"]) == 2 and "agent_loaded" in found["starts"][0]["gates_at_session_new"], "each start is measured, the agent among the gates")
    logs = list((settings / "antigravity-cli" / "log").glob("acp-server-*.log"))
    expect(len(logs) == 2 and all(start["log_at_session_new"]["logs"] == start["log_settled"]["logs"] == 1 for start in found["starts"]),
           "each start creates its own log and the measurement only reads that start's log")
    received = (folder / "acp-received.log").read_text(encoding="utf-8")
    expect("session/new" in received and "session/prompt" not in received, "no prompt is sent: no model turn is spent")
    argv = (folder / "acp-argv.log").read_text(encoding="utf-8")
    expect(f"--gemini-dir {settings}" in argv and "--agent bpr-review" in argv, "the separate spellings reach the program")
    text = output.read_text(encoding="utf-8")
    expect("example.invalid" not in text and str(settings) not in text, "no log line or folder path leaves the measurement")


def check_windows_job(supervisor: Path, scratch: Path) -> None:
    """A child that holds a grandchild must leave neither running on Stop or EOF."""
    import antigravity_windows
    script = ("import subprocess,sys,time; "
              "p=subprocess.Popen([sys.executable,'-I','-S','-c','import time;time.sleep(60)']); "
              "print(p.pid,flush=True); sys.stdin.read()")
    for orderly in (False, True):
        owner = antigravity_windows.Supervised(supervisor, [sys.executable, "-I", "-S", "-c", script],
                                               scratch, course.course_environment(scratch)[0])
        try:
            assert owner.process.stdout is not None and owner.process.stdin is not None
            grandchild = int(owner.process.stdout.readline())
            children = course.process_tree(owner.process.pid)
            expect(grandchild in [entry["pid"] for entry in course.alive(children)],
                   "the live grandchild is observed without signalling it")
            stale = dict(next(entry for entry in children if entry["pid"] == grandchild), birth=0)
            expect(not course.alive([stale]), "a reused process ID cannot identify a former descendant")
            if orderly:
                owner.process.stdin.close()
                expect(owner.process.wait(timeout=10) == 0, "the supervised child saw EOF")
        finally:
            owner.stop()
        # The console host can take another tick to signal its process
        # handle after the supervisor has observed an empty Job Object.
        deadline = time.monotonic() + 0.5
        remaining = children
        while (remaining := course.alive(remaining)) and time.monotonic() < deadline:
            time.sleep(0.01)
        expect(not remaining, "the supervised child, grandchild and console host exit after Stop and EOF")


def main() -> int:
    native = os.name == "nt" and len(sys.argv) == 4 and sys.argv[3] == "--native"
    if len(sys.argv) != 2 and not native:
        print(__doc__, file=sys.stderr)
        return 2
    with contained_temporary_directory(prefix="bpr-agy-qualification-") as scratch:
        try:
            check_recorder(Path(scratch))
            if native:
                check_windows_job(Path(sys.argv[2]), Path(scratch))
            if os.name != "nt" or native:
                fixture = Path(sys.argv[1]) / ("agy.exe" if native else "agy")
                check_course(fixture, Path(scratch))
                check_start_log(fixture, Path(scratch))
        finally:
            # The course locks its checkout read-only; open it again so the
            # contained root can be removed.
            for folder, _, _ in os.walk(scratch):
                os.chmod(folder, 0o700)
    print("antigravity-qualification:pass")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
