#!/usr/bin/env python3
"""[[BPR-2177]]. The fixture agent's answers, streams and scripted failures.

Runs the built fixture agent as `claude` and as `codex` on a request of each
kind the window sends and checks it answers in kind, in more than one step,
and fails or hits a usage limit when asked to; and ([[BPR-2423]]) as `agy acp`
through an ACP v1 exchange. No network, no cost.

    fixture_agent_tests.py FIXTURE_AGENT_FOLDER
"""

import json
import os
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402


def run(program: Path, arguments: list[str], text: str, environment: dict[str, str] | None = None) -> subprocess.CompletedProcess:
    env = dict(os.environ)
    env.update(environment or {})
    return subprocess.run([str(program), *arguments], input=text, capture_output=True, text=True, timeout=30, env=env, check=False)


def frames(output: str) -> list[dict]:
    return [json.loads(line) for line in output.splitlines() if line.strip()]


def expect(condition: bool, message: str) -> None:
    if not condition:
        print(f"FAILED: {message}")
        sys.exit(1)


def claude_answer(output: str) -> str:
    results = [frame for frame in frames(output) if frame.get("type") == "result"]
    expect(len(results) == 1, f"one result frame:\n{output}")
    return results[0]["result"]


def check_steerable(claude: Path) -> None:
    """[[BPR-2153]]. `BPR_FIXTURE_AGENT_STEERABLE=1`: a kept connection that
    takes a priority-next correction after its current tool call and names
    it in the result's `user_message_uuids`, then answers a second turn."""
    env = dict(os.environ)
    env.update({"BPR_FIXTURE_AGENT_STEERABLE": "1", "BPR_FIXTURE_AGENT_SLOW_STEP_MS": "40", "BPR_FIXTURE_AGENT_PAUSE_MS": "1"})
    process = subprocess.Popen([str(claude), "-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"],
                               stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
    message = lambda text, uuid, priority=None: json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": text}]}, "uuid": uuid, **({"priority": priority} if priority else {})}, separators=(",", ":")) + "\n"
    first, correction, second = "aaaaaaaa-0000-4000-8000-000000000001", "b5ee7e00-0000-4000-8000-000002000000", "cccccccc-0000-4000-8000-000000000003"
    watchdog = threading.Timer(60, process.kill)
    watchdog.start()
    try:
        process.stdin.write(message("Take your time", first))
        process.stdin.flush()
        seen = []
        while True:
            line = process.stdout.readline()
            expect(line != "", f"the steerable fixture answers: {seen}")
            frame = json.loads(line)
            seen.append(frame)
            if frame.get("type") == "system":
                expect(frame.get("claude_code_version") == "2.1.319", "it reports the qualified version")
            if frame.get("type") == "assistant" and len(seen) == 2:
                process.stdin.write(message("Look at b.cpp instead", correction, "next"))
                process.stdin.flush()
            if frame.get("type") == "result":
                break
        result = seen[-1]
        expect(result["user_message_uuids"] == [first, correction] and result["queued_turn_count"] == 0, f"the result names both inputs: {result}")
        expect("Took your correction after step" in result["result"] and "Look at b.cpp instead" not in result["result"], "the correction was taken after a tool call, and not repeated")
        expect(sum(1 for frame in seen if frame.get("type") == "result") == 1, "one turn, one result")
        process.stdin.write(message("What does this change do?", second))
        process.stdin.flush()
        while True:
            frame = json.loads(process.stdout.readline())
            if frame.get("type") == "result":
                expect(frame["user_message_uuids"] == [second] and frame["uuid"] != result["uuid"], "the kept process answers a second turn under a new result identity")
                break
        process.stdin.close()
        expect(process.wait(timeout=30) == 0, "it ends when its input does")
    finally:
        watchdog.cancel()
        if process.poll() is None:
            process.kill()


def check_tour_revision(claude: Path) -> None:
    """The whole tour's chat proposes what its question names: "Drop stop N"
    that removal, "Rewrite stop N" a new explanation for that stop, and both
    when one turn asks both. Any other turn changes nothing."""
    def revision(question: str) -> dict:
        request = 'bpr.tour-revise.v2\n{"this_turn":{"question":"' + question + '"}}'
        message = json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": request}]}}) + "\n"
        done = run(claude, ["-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"], message)
        expect(done.returncode == 0, f"the tour's chat answers {question!r}: {done.stderr}")
        return json.loads(claude_answer(done.stdout))

    dropped = revision("Drop stop 2")
    expect(dropped["remove_stops"] == [2] and dropped["stop_texts"] == [] and "taking stop 2 out of the tour" in dropped["reply"], f"Drop stop 2 proposes that removal: {dropped}")
    rewritten = revision("Rewrite stop 1")
    expect(rewritten["remove_stops"] == [] and [text["stop"] for text in rewritten["stop_texts"]] == [1] and rewritten["stop_texts"][0]["explanation"].startswith("Fixture rewrite:")
           and "a new explanation for stop 1" in rewritten["reply"], f"Rewrite stop 1 proposes a new explanation for it: {rewritten}")
    both = revision("Rewrite stop 1 and Drop stop 2")
    expect(both["remove_stops"] == [2] and [text["stop"] for text in both["stop_texts"]] == [1], f"one turn may ask both: {both}")
    plain = revision("Is the tour in a good order?")
    expect(plain["remove_stops"] == [] and plain["stop_texts"] == [] and "Nothing in the tour changes" in plain["reply"], f"any other turn changes nothing: {plain}")
    expect("move_stops" not in plain and "move_stops" not in dropped, "only a fix names new places")
    # [[BPR-2679]]. Fix with the agent: a new place for each stop the question
    # lists, where the comparison found it or, for lines that are gone, on the
    # line before where it stood.
    fixed = revision("Fix the stops the push moved. For each, name its new lines.\\n- Stop 2 \u201cA\u201d: was review.cpp:5-6; its code changed and the comparison found it at review.cpp:6-7."
                     "\\n- Stop 3 \u201cB\u201d: was src/dir/other.cpp:8; its lines are no longer in the file.")
    moves = fixed.get("move_stops", [])
    expect([(move["stop"], move["path"], move["first_line"], move["last_line"]) for move in moves] == [(2, "review.cpp", 6, 7), (3, "src/dir/other.cpp", 7, 7)], f"a fix places each stop asked about: {fixed}")
    expect(all(move["explanation"].startswith("Fixture fix:") for move in moves) and fixed["remove_stops"] == [] and fixed["stop_texts"] == [] and "Nothing changes until you accept" in fixed["reply"],
           f"with a new explanation, and nothing else: {fixed}")
    first = revision("Fix the stops the push moved.\\n- Stop 1 \u201cOnly\u201d: was a.cpp:1; its lines are no longer in the file.")
    expect([(move["stop"], move["first_line"], move["last_line"]) for move in first.get("move_stops", [])] == [(1, 1, 1)], f"a stop on the first line stays there: {first}")


def check_staged_skills(claude: Path) -> None:
    """[[BPR-2463]]. Skills from a staged folder, as Claude Code 2.1.319 was
    observed to load them: `--plugin-dir` lists its skills as commands in the
    init frame, a message that leads with one is answered with the skill
    loaded and, given a Read tool, its named supporting file read from the
    folder; with slash commands off nothing is listed and nothing loads."""
    with contained_temporary_directory(prefix="bpr-fixture-agent-skills-") as root:
        stage = Path(root) / "stage"
        skill = stage / "skills" / "fixture-voice"
        (stage / ".claude-plugin").mkdir(parents=True)
        (skill / "references").mkdir(parents=True)
        (stage / ".claude-plugin" / "plugin.json").write_text('{"name":"bpr-skills","description":"Staged.","version":"1.0.0"}\n')
        (skill / "SKILL.md").write_text("---\nname: fixture-voice\ndescription: \"Fixture.\"\ndisable-model-invocation: true\n---\nFIXTURE_STAGED_GUIDANCE. Read references/voice.md first.\n")
        (skill / "references" / "voice.md").write_text("FIXTURE_STAGED_REFERENCE\n")
        (skill / "references" / "unnamed.md").write_text("FIXTURE_UNNAMED_REFERENCE\n")
        message = lambda text: json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": text}]}}, separators=(",", ":")) + "\n"
        stream = ["--input-format", "stream-json", "--output-format", "stream-json", "--verbose"]
        # [[BPR-2467]]. The launch gives each folder as one `OPTION=PATH`
        # argument; the spaced pair is read as well.
        spellings = (["-p", f"--add-dir={stage}", f"--plugin-dir={stage}"], ["-p", "--add-dir", str(stage), "--plugin-dir", str(stage)])
        for base, steerable in [(base, steerable) for base in spellings for steerable in ("0", "1")]:
            env = {"BPR_FIXTURE_AGENT_STEERABLE": steerable}
            loaded = run(claude, [*base, "--tools", "Read,Grep,Glob,Bash", *stream], message("/bpr-skills:fixture-voice\nIs the tour in a good order?"), env)
            expect(loaded.returncode == 0, f"a run with a staged skill answers: {loaded.stderr}")
            seen = frames(loaded.stdout)
            init = seen[0]
            expect(init.get("slash_commands") == ["bpr-skills:fixture-voice"] and init.get("skills") == ["bpr-skills:fixture-voice"] and init.get("plugins") == [{"name": "bpr-skills", "source": "bpr-skills@inline"}]
                   and "Skill" not in init["tools"], f"the init frame lists the staged skill as a command and gives no Skill tool: {init}")
            reads = [block["input"]["file_path"] for frame in seen if frame.get("type") == "assistant" for block in frame["message"]["content"] if block.get("type") == "tool_use" and block.get("name") == "Read"]
            expect(str(skill / "references" / "voice.md") in [str(Path(path)) for path in reads] and not any(path.endswith("unnamed.md") for path in reads),
                   f"it reads the supporting file SKILL.md names from the staged folder, and no other: {reads}")
            expect(claude_answer(loaded.stdout).endswith(" Loaded /bpr-skills:fixture-voice from its staged folder. Read references/voice.md there."), f"its answer says what it loaded and read: {claude_answer(loaded.stdout)}")
            toolless = run(claude, [*base, "--tools", "", *stream], message("/bpr-skills:fixture-voice\nIs the tour in a good order?"), env)
            expect(claude_answer(toolless.stdout).endswith(" Loaded /bpr-skills:fixture-voice from its staged folder."), f"with no Read tool it loads the skill and reads no file: {claude_answer(toolless.stdout)}")
            silenced = run(claude, [*base, "--tools", "Read", "--disable-slash-commands", *stream], message("/bpr-skills:fixture-voice\nIs the tour in a good order?"), env)
            expect("slash_commands" not in frames(silenced.stdout)[0] and "Loaded /" not in claude_answer(silenced.stdout), f"with slash commands off nothing is listed and nothing loads: {silenced.stdout}")
            plain = run(claude, [*base, "--tools", "Read", *stream], message("Is /bpr-skills:fixture-voice loaded? Is the tour in a good order?"), env)
            expect("Loaded /" not in claude_answer(plain.stdout), f"a command that does not lead the message loads nothing: {claude_answer(plain.stdout)}")


def check_started_in_added_folder(claude: Path) -> None:
    """[[BPR-2467]], RFC-BPR-0134 ([[BPR-2482]]). With the
    `separate-folder-is-start` quirk the init frame reports, as a launcher
    wrapper was seen to start Claude, the first folder given as a separate
    `--add-dir PATH` pair followed by another option. The `=` spelling, a
    pair that ends the arguments, and no quirk leave it where it was
    started."""
    with contained_temporary_directory(prefix="bpr-fixture-agent-cwd-") as root:
        first, second = Path(root) / "first", Path(root) / "second"
        first.mkdir()
        second.mkdir()
        here = Path.cwd().as_posix()
        message = json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": "What does this change do?"}]}}) + "\n"
        stream = ["--input-format", "stream-json", "--output-format", "stream-json", "--verbose"]
        cases = [
            ("a spaced folder followed by an option", ["-p", "--add-dir", str(first), "--add-dir", str(second), *stream], True, first.as_posix()),
            ("before -p", ["--add-dir", str(second), "-p", *stream], True, second.as_posix()),
            ("the = spelling", ["-p", f"--add-dir={first}", f"--plugin-dir={first}", *stream], True, here),
            ("a spaced folder last", ["-p", *stream, "--add-dir", str(first)], True, here),
            ("no quirk", ["-p", "--add-dir", str(first), *stream], False, here),
        ]
        for steerable in ("0", "1"):
            for name, arguments, moved, expected in cases:
                env = {"BPR_FIXTURE_AGENT_STEERABLE": steerable, "BPR_FIXTURE_AGENT_PAUSE_MS": "0"}
                quirk = ["--fixture-quirk", "separate-folder-is-start"] if moved else []
                done = run(claude, [*quirk, *arguments], message, env)
                init = frames(done.stdout)[0]
                expect(done.returncode == 0 and init.get("subtype") == "init" and init.get("cwd") == expected, f"{name}: the init frame reports {expected}: {init}")


def check_launcher_quirks(claude: Path, codex: Path) -> None:
    """RFC-BPR-0134 ([[BPR-2482]]). Each launcher quirk, on the agent itself:
    the command line that shipped before a fix fails as the launcher failed
    it, and the one that shipped after answers. The courses that run them
    through the application's own launch are qt_launch_quirk_courses."""
    env = {"BPR_FIXTURE_AGENT_STEERABLE": "0", "BPR_FIXTURE_AGENT_PAUSE_MS": "0"}
    stream = ["--input-format", "stream-json", "--output-format", "stream-json", "--verbose"]
    ask = lambda text: json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": text}]}}) + "\n"
    question = ask("What does this change do?")

    def claude_run(quirk: str, arguments: list[str], text: str = question) -> subprocess.CompletedProcess:
        return run(claude, ["--fixture-quirk", quirk, *arguments], text, env)

    def answered(done: subprocess.CompletedProcess) -> bool:
        return done.returncode == 0 and "Fixture answer" in claude_answer(done.stdout)

    signed_out = lambda done: done.returncode == 1 and "401" in done.stderr and "authentication_error" in done.stderr
    no_input = lambda done: done.returncode == 1 and "Input must be provided" in done.stderr

    late = claude_run("print-first", [*stream, "-p"])
    expect(signed_out(late), f"print-first: -p late answers 401 on standard error: {late.stderr}")
    expect(answered(claude_run("print-first", ["-p", *stream])), "print-first: -p first answers")
    expect(no_input(claude_run("always-print", ["--version"])) and no_input(claude_run("always-print", ["--help"])), "always-print: --version and --help need input")
    expect(answered(claude_run("always-print", ["-p", *stream])), "always-print: a print run answers")
    opened = claude_run("appends-argument", ["-p", *stream, "--disallowedTools", "WebSearch,WebFetch"])
    expect(no_input(opened), f"appends-argument: an open rule list takes the launcher's argument: {opened.stderr}")
    expect(answered(claude_run("appends-argument", ["-p", "--disallowedTools", "WebSearch,WebFetch", *stream])), "appends-argument: a closed list answers")
    expect(no_input(claude_run("appends-argument", ["-p", *stream, "--add-dir", "/tmp"])), "appends-argument: an open folder list too")
    marker = "FIXTURE_MARKER=launcher-kept"
    report = ask("FIXTURE_REPORT_MARKER")
    dropped = claude_run("drops-system-prompt", ["-p", "--append-system-prompt", marker, *stream], report)
    expect(dropped.returncode == 0 and claude_answer(dropped.stdout) == "No instruction marker arrived.", f"drops-system-prompt: the system prompt never arrives: {dropped.stdout}")
    inline = claude_run("drops-system-prompt", ["-p", *stream], ask(f"{marker}\nFIXTURE_REPORT_MARKER"))
    expect(claude_answer(inline.stdout) == "Instruction marker arrived: launcher-kept.", f"drops-system-prompt: in the message it arrives: {inline.stdout}")
    plain = run(claude, ["-p", "--append-system-prompt", marker, *stream], report, env)
    expect(claude_answer(plain.stdout) == "Instruction marker arrived: launcher-kept.", "with no quirk the system prompt arrives")
    settings = ["--settings", '{"disableAllHooks":true}']
    expect(signed_out(claude_run("last-settings-win", ["-p", *settings, *stream])), "last-settings-win: a --settings passed on replaces the launcher's sign-in")
    expect(answered(claude_run("last-settings-win", ["-p", *stream])), "last-settings-win: without one it answers")
    expect(signed_out(claude_run("sign-in-in-user-settings", ["-p", "--setting-sources", "", *stream])), "sign-in-in-user-settings: no settings source hides the sign-in")
    expect(answered(claude_run("sign-in-in-user-settings", ["-p", "--setting-sources", "user", *stream])), "sign-in-in-user-settings: user reads it")
    bare = claude_run("bare-needs-a-key", ["-p", "--bare", *stream])
    expect(bare.returncode == 1 and "Not logged in" in bare.stderr, "bare-needs-a-key: --bare is not logged in")
    expect(answered(claude_run("bare-needs-a-key", ["-p", *stream])), "bare-needs-a-key: without it, answers")
    expect(claude_run("own-option-first", ["-p", "--own-option", *stream]).returncode == 2, "own-option-first: its option anywhere but first exits 2")
    expect(claude_run("own-option-first", ["--own-option", "--own-option", "-p", *stream]).returncode == 2, "own-option-first: given twice exits 2")
    expect(answered(claude_run("own-option-first", ["--own-option", "-p", *stream])), "own-option-first: first and once answers")
    elsewhere = frames(claude_run("enters-its-own-folder", ["-p", *stream]).stdout)[0]
    expect(elsewhere.get("cwd") == "/sandbox/unrelated-repo", f"enters-its-own-folder: it reports its own folder: {elsewhere}")
    told = frames(claude_run("enters-its-own-folder", ["-p", "--workdir=/work/review", *stream]).stdout)[0]
    expect(told.get("cwd") == "/work/review", f"enters-its-own-folder: --workdir=PATH starts it there: {told}")
    late_quirk = run(claude, ["-p", "--fixture-quirk", "print-first"], question, env)
    expect(late_quirk.returncode == 2 and "comes first" in late_quirk.stderr, "--fixture-quirk anywhere but first is refused")

    with contained_temporary_directory(prefix="bpr-fixture-agent-quirk-") as root:
        plugin = Path(root) / "stage"
        (plugin / ".claude-plugin").mkdir(parents=True)
        (plugin / ".claude-plugin" / "plugin.json").write_text('{"name":"bpr-skills"}')
        (plugin / "skills" / "fixture-voice").mkdir(parents=True)
        (plugin / "skills" / "fixture-voice" / "SKILL.md").write_text("---\nname: fixture-voice\n---\nVoice.\n")
        listed = frames(run(claude, ["-p", f"--plugin-dir={plugin}", *stream], question, env).stdout)[0]
        expect("bpr-skills:fixture-voice" in json.dumps(listed), f"a staged plugin is listed: {listed}")
        dropped_plugin = frames(claude_run("drops-plugin-folder", ["-p", f"--plugin-dir={plugin}", *stream]).stdout)[0]
        expect("bpr-skills:fixture-voice" not in json.dumps(dropped_plugin), f"drops-plugin-folder: nothing staged is listed: {dropped_plugin}")

    def codex_run(quirk: str, arguments: list[str], text: str = "What does this change do?") -> subprocess.CompletedProcess:
        return run(codex, ["--fixture-quirk", quirk, "exec", "--json", *arguments, "-"], text, env)

    def items(done: subprocess.CompletedProcess, kind: str) -> list[dict]:
        return [frame["item"] for frame in frames(done.stdout) if frame.get("type") == "item.completed" and frame["item"]["type"] == kind]

    refused = codex_run("refuses-cd", ["--cd", "/work/review"])
    expect(refused.returncode == 2 and "'--cd'" in refused.stderr, f"refuses-cd: a separate --cd exits naming it: {refused.stderr}")
    expect(codex_run("refuses-cd", ["--cd=/work/review"]).returncode == 0, "refuses-cd: --cd=PATH answers")
    developer = ["-c", "developer_instructions=\"FIXTURE_MARKER=codex-kept\""]
    kept = items(run(codex, ["exec", "--json", *developer, "-"], "FIXTURE_REPORT_MARKER", env), "agent_message")
    expect(kept and kept[0]["text"] == "Instruction marker arrived: codex-kept.", f"with no quirk developer instructions arrive: {kept}")
    lost = items(codex_run("drops-developer-instructions", developer, "FIXTURE_REPORT_MARKER"), "agent_message")
    expect(lost and lost[0]["text"] == "No instruction marker arrived.", f"drops-developer-instructions: they never arrive: {lost}")
    one = ["-c", "tools.web_search=false"]
    both = [*one, "-c", 'web_search="disabled"']
    expect(items(codex_run("user-web-search-live", one), "web_search"), "user-web-search-live: one override still searches")
    expect(not items(codex_run("user-web-search-live", both), "web_search"), "user-web-search-live: both overrides do not")


def check_held_turn(claude: Path) -> None:
    """A course holds a turn open with a file: while `hold-turns` stands
    beside the agent's own executable its turn waits, and it answers once the
    file is gone. Only that copy of the agent is held."""
    with contained_temporary_directory(prefix="bpr-fixture-agent-hold-") as root:
        own = Path(root) / claude.name
        shutil.copy2(claude, own)
        hold = Path(root) / "hold-turns"
        hold.write_text("")
        env = dict(os.environ)
        env.update({"BPR_FIXTURE_AGENT_STEERABLE": "0", "BPR_FIXTURE_AGENT_PAUSE_MS": "1"})
        message = json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": "What does this change do?"}]}}) + "\n"
        process = subprocess.Popen([str(own), "-p"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
        watchdog = threading.Timer(60, process.kill)
        watchdog.start()
        try:
            process.stdin.write(message)
            process.stdin.close()
            time.sleep(1.0)
            expect(process.poll() is None, "a turn waits while hold-turns stands beside the agent")
            hold.unlink()
            output = process.stdout.read()
            expect(process.wait(timeout=30) == 0 and "Fixture answer" in claude_answer(output), "and answers once the file is gone")
        finally:
            watchdog.cancel()
            if process.poll() is None:
                process.kill()
        # [[BPR-2528]]. A slow turn on the kept connection, as the
        # application runs it, is held too: its steps add up to well under a
        # second here, and it answers only once the file is gone.
        hold.write_text("")
        slow_env = dict(os.environ)
        slow_env.update({"BPR_FIXTURE_AGENT_STEERABLE": "1", "BPR_FIXTURE_AGENT_SLOW_STEP_MS": "1", "BPR_FIXTURE_AGENT_PAUSE_MS": "1"})
        slow = subprocess.Popen([str(own), "-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"],
                                stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=slow_env)
        slow_frames: list[dict] = []
        reader = threading.Thread(target=lambda: slow_frames.extend(json.loads(line) for line in slow.stdout), daemon=True)
        slow_watchdog = threading.Timer(60, slow.kill)
        slow_watchdog.start()
        try:
            reader.start()
            slow.stdin.write(json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": "Take your time"}]}, "uuid": "dddddddd-0000-4000-8000-000000000004"}) + "\n")
            slow.stdin.flush()
            time.sleep(1.0)
            expect(not any(frame.get("type") == "result" for frame in list(slow_frames)), "a slow turn waits while hold-turns stands beside the agent")
            hold.unlink()
            deadline = time.monotonic() + 30.0
            while time.monotonic() < deadline and not any(frame.get("type") == "result" for frame in list(slow_frames)):
                time.sleep(0.05)
            results = [frame for frame in list(slow_frames) if frame.get("type") == "result"]
            expect(len(results) == 1 and "Took my time" in results[0]["result"], f"and the slow turn answers once the file is gone: {results}")
            slow.stdin.close()
            expect(slow.wait(timeout=30) == 0, "it ends when its input does")
        finally:
            slow_watchdog.cancel()
            if slow.poll() is None:
                slow.kill()
        # The built agent, with no such file beside it, is not held.
        started = time.monotonic()
        free = subprocess.run([str(claude), "-p"], input=message, capture_output=True, text=True, timeout=30, env=env, check=False)
        expect(free.returncode == 0 and time.monotonic() - started < 20.0, "an agent with no hold-turns beside it answers at once")


def check_acp(agy: Path) -> None:
    """[[BPR-2423]], RFC-BPR-0131 AC08. As `agy acp`, the fixture answers ACP
    v1: initialize advertises load, resume and close; a session's options
    are a model and a thinking level whose values follow the model; a prompt
    streams a thought, a tool call and its answer in chunks, then settles on
    its own response; a permission request waits for the client's answer;
    a cancel ends a slow turn as cancelled; a restarted process resumes or
    loads (replaying) a session kept in its folder."""
    with contained_temporary_directory(prefix="bpr-fixture-acp-") as scratch:
        copy = Path(scratch) / agy.name
        shutil.copy2(agy, copy)
        (Path(scratch) / "acp-sessions").mkdir()
        env = dict(os.environ)
        env.update({"BPR_FIXTURE_AGENT_PAUSE_MS": "1", "BPR_FIXTURE_AGENT_SLOW_STEP_MS": "40"})

        def connect(extra=None):
            merged = dict(env)
            merged.update(extra or {})
            return subprocess.Popen([str(copy), "acp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=merged)

        def call(process, frame):
            process.stdin.write(json.dumps(frame, separators=(",", ":")) + "\n")
            process.stdin.flush()

        def until(process, wanted_id):
            seen = []
            while True:
                line = process.stdout.readline()
                expect(line != "", f"the ACP fixture answers {wanted_id}: {seen}")
                frame = json.loads(line)
                seen.append(frame)
                if frame.get("id") == wanted_id and "method" not in frame:
                    return frame, seen

        process = connect()
        watchdog = threading.Timer(60, process.kill)
        watchdog.start()
        try:
            call(process, {"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {"protocolVersion": 1, "clientCapabilities": {"fs": {"readTextFile": False, "writeTextFile": False}, "terminal": False}}})
            initialized, _ = until(process, 0)
            capabilities = initialized["result"]["agentCapabilities"]
            expect(initialized["result"]["protocolVersion"] == 1 and capabilities["loadSession"] and "resume" in capabilities["sessionCapabilities"] and "close" in capabilities["sessionCapabilities"],
                   f"initialize advertises ACP v1 with load, resume and close: {initialized}")
            call(process, {"jsonrpc": "2.0", "id": 1, "method": "session/new", "params": {"cwd": scratch, "mcpServers": []}})
            made, _ = until(process, 1)
            session = made["result"]["sessionId"]
            options = {option["category"]: option for option in made["result"]["configOptions"]}
            expect(options["model"]["currentValue"] == "gemini-fixture-pro" and [value["value"] for value in options["thought_level"]["options"]] == ["low", "high"], f"a model and its levels: {options}")
            prompt = lambda request, text: {"jsonrpc": "2.0", "id": request, "method": "session/prompt", "params": {"sessionId": session, "prompt": [{"type": "text", "text": text}]}}
            call(process, prompt(2, "What does this change do?"))
            answered, streamed = until(process, 2)
            kinds = [frame["params"]["update"]["sessionUpdate"] for frame in streamed if frame.get("method") == "session/update"]
            expect(answered["result"]["stopReason"] == "end_turn" and kinds[0] == "agent_thought_chunk" and "tool_call" in kinds and kinds.count("agent_message_chunk") >= 2,
                   f"a prompt streams a thought, a tool call and its answer in chunks: {kinds}")
            text = "".join(frame["params"]["update"]["content"]["text"] for frame in streamed if frame.get("method") == "session/update" and frame["params"]["update"]["sessionUpdate"] == "agent_message_chunk")
            expect("Fixture answer" in text and "model gemini-fixture-pro, thinking high, 0 earlier turns" in text, f"the answer says its session's settings: {text!r}")
            call(process, {"jsonrpc": "2.0", "id": 3, "method": "session/set_config_option", "params": {"sessionId": session, "configId": "model", "value": "gemini-fixture-flash"}})
            changed, _ = until(process, 3)
            levels = {option["category"]: option for option in changed["result"]["configOptions"]}["thought_level"]
            expect([value["value"] for value in levels["options"]] == ["minimal", "low"] and levels["currentValue"] == "minimal", f"the model change replaces the levels: {levels}")
            call(process, prompt(4, "FIXTURE_PERMISSION What does this change do?"))
            while True:
                frame = json.loads(process.stdout.readline())
                if frame.get("method") == "session/request_permission":
                    break
            kinds = [option["kind"] for option in frame["params"]["options"]]
            expect(kinds == ["allow_once", "reject_once"], f"the permission request offers a rejection: {frame}")
            call(process, {"jsonrpc": "2.0", "id": frame["id"], "result": {"outcome": {"outcome": "selected", "optionId": "deny"}}})
            answered, streamed = until(process, 4)
            text = "".join(frame["params"]["update"]["content"]["text"] for frame in streamed if frame.get("method") == "session/update" and frame["params"]["update"]["sessionUpdate"] == "agent_message_chunk")
            expect(answered["result"]["stopReason"] == "end_turn" and "Permission for the edit: deny." in text, f"the turn goes on once answered: {text!r}")
            call(process, prompt(5, "Take your time"))
            while True:
                frame = json.loads(process.stdout.readline())
                if frame.get("method") == "session/update" and frame["params"]["update"]["sessionUpdate"] == "tool_call":
                    break
            call(process, {"jsonrpc": "2.0", "method": "session/cancel", "params": {"sessionId": session}})
            cancelled, _ = until(process, 5)
            expect(cancelled["result"]["stopReason"] == "cancelled", f"a cancel ends a slow turn as cancelled: {cancelled}")
            process.stdin.close()
            expect(process.wait(timeout=20) == 0, "it ends when its input does")
        finally:
            watchdog.cancel()
            if process.poll() is None:
                process.kill()
        for reopen, replayed in (("session/resume", False), ("session/load", True)):
            process = connect()
            try:
                call(process, {"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {"protocolVersion": 1}})
                until(process, 0)
                call(process, {"jsonrpc": "2.0", "id": 1, "method": reopen, "params": {"sessionId": session, "cwd": scratch, "mcpServers": []}})
                reopened, streamed = until(process, 1)
                replays = [frame for frame in streamed if frame.get("method") == "session/update"]
                expect("result" in reopened and bool(replays) == replayed and all("REPLAYED:" in frame["params"]["update"]["content"]["text"] for frame in replays),
                       f"{reopen} after a restart finds the kept session, replaying only on load: {streamed}")
                call(process, {"jsonrpc": "2.0", "id": 2, "method": reopen, "params": {"sessionId": "fixture-session-missing", "cwd": scratch, "mcpServers": []}})
                missing, _ = until(process, 2)
                expect("error" in missing, f"a session it never had is not found: {missing}")
            finally:
                process.stdin.close()
                process.wait(timeout=20)
        signed_out = connect({"BPR_FIXTURE_AGENT_ACP": "signed-out"})
        try:
            call(signed_out, {"jsonrpc": "2.0", "id": 0, "method": "initialize", "params": {"protocolVersion": 1}})
            until(signed_out, 0)
            call(signed_out, {"jsonrpc": "2.0", "id": 1, "method": "session/new", "params": {"cwd": scratch, "mcpServers": []}})
            refused, _ = until(signed_out, 1)
            expect(refused.get("error", {}).get("code") == -32000 and "Authentication required" in refused["error"]["message"], f"signed out, session/new is refused as 1.5.20 refused it: {refused}")
        finally:
            signed_out.stdin.close()
            signed_out.wait(timeout=20)


def main() -> int:
    folder = Path(sys.argv[1])
    # The build copies the agent as claude.exe, codex.exe and agy.exe on Windows.
    suffix = ".exe" if sys.platform == "win32" else ""
    claude = folder / f"claude{suffix}"
    codex = folder / f"codex{suffix}"
    agy = folder / f"agy{suffix}"
    expect(claude.is_file() and codex.is_file() and agy.is_file(), "the fixture agent is built as claude, codex and agy")
    expect("fixture" in run(agy, ["--version"], "").stdout, "agy --version")
    expect("Claude Code" in run(claude, ["--version"], "").stdout, "claude --version")
    expect(json.loads(run(claude, ["auth", "status", "--json"], "").stdout)["loggedIn"], "claude auth status")
    expect("fixture" in run(codex, ["--version"], "").stdout, "codex --version")
    expect(run(codex, ["login", "status"], "").returncode == 0, "codex login status")

    user = lambda text: json.dumps({"type": "user", "message": {"role": "user", "content": [{"type": "text", "text": text}]}}) + "\n"
    cases = {
        "returning.operation\tproposed_fix": "**Partly**",
        "returning.operation\taddressed_threads\nreturning.thread.0.identity\treview-thread:PRRT_cc_1\nreturning.thread.1.identity\treview-thread:PRRT_cc_2\n": "```bpr-claims\nreview-thread:PRRT_cc_1: Partly",
        # docs/design/report-templates-v1: each report keeps to its template.
        "returning.operation\taddressed_threads\nreturning.thread.0.identity\treview-thread:PRRT_cc_1\n": "## Partly\n\n### ",
        "returning.operation\tlatest_upload": "# What changed since your review",
        "explain.path\tsrc/engine/renderer.cpp": "## How it works\n\n### resize()",
        "What could this change break?": "## Likely\n\n### A packaged build starts with no shaders",
        "bpr.tour-draft.v2": '"schema":"bpr.tour-draft.v2"',
        "bpr.review-preparation.result.v1": '"kind":"rewrite"',
        "Write a commit message": "Clamp the resize",
        "Review this pull request; answer with a ```bpr-findings block": "```bpr-findings",
        "Review this pull request (findings in a ```bpr-findings block)": "## Must fix\n\n### issue (blocking): A zero height still asserts",
        "What is this? (findings go in a ```bpr-findings block)": "Fixture answer",
        "What does this change do?": "Fixture answer",
        # [[BPR-2281]]. Draft Description's material: a description in three
        # parts.
        "Pull request description draft (bpr.description-draft.v1)\n\nTitle: Clamp": "## Summary\n\nEach view now clears and draws its own scene",
    }
    for request, wanted in cases.items():
        done = run(claude, ["-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"], user(request))
        expect(done.returncode == 0, f"claude answers {request!r}: {done.stderr}")
        steps = [frame["type"] for frame in frames(done.stdout)]
        expect(steps[0] == "system" and steps.count("assistant") >= 2 and steps[-1] == "result", f"claude streams in steps: {steps}")
        expect(wanted in claude_answer(done.stdout), f"claude answers {request!r} with {wanted!r}")
        answer = run(codex, ["exec", "--json"], request)
        expect(answer.returncode == 0, f"codex answers {request!r}")
        messages = [frame["item"]["text"] for frame in frames(answer.stdout) if frame.get("type") == "item.completed" and frame["item"]["type"] == "agent_message"]
        expect(len(messages) == 1 and wanted in messages[0], f"codex answers {request!r} with {wanted!r}")
    # [[BPR-2281]]. It is a description, not a comment: its three parts, no
    # title, no comment label and no canned-answer line to paste with it.
    plain = claude_answer(run(claude, ["-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"], user("Pull request description draft (bpr.description-draft.v1)\n\nTitle: Clamp")).stdout)
    expect(plain.startswith("## Summary") and "## What changed" in plain and "## How to test" in plain and "Fixture agent" not in plain,
           f"a description in its three parts, title-free: {plain!r}")
    findings = claude_answer(run(claude, ["-p"], user("Review this pull request; answer with a ```bpr-findings block")).stdout)
    block = findings.split("```bpr-findings\n", 1)[1].split("\n```", 1)[0]
    expect(len(json.loads(block)["findings"]) == 2, "the findings block is JSON with two findings")
    # [[BPR-2219]]. A review is answered as a real agent answers one: a few
    # words beside its tool calls, then the report, which opens with its
    # title and verdict and whose findings block lists the report's findings.
    reviewed = run(claude, ["-p"], user("Review this pull request; answer with a ```bpr-findings block")).stdout
    said = [block["text"] for frame in frames(reviewed) if frame.get("type") == "assistant" for block in frame["message"]["content"] if block.get("type") == "text"]
    expect(len(said) == 4 and said[0].startswith("I'll start with the brief") and said[-1].startswith("# Review of #21\n\n**Verdict:** Needs changes\n\n"),
           f"a review is three working notes, then the report: {[text[:40] for text in said]}")
    result = [frame for frame in frames(reviewed) if frame.get("type") == "result"][-1]["result"]
    expect(result == said[-1], "the result is the last message, the report")
    listed = json.loads(block)["findings"]
    expect([(finding["path"], finding["startLine"], finding["endLine"]) for finding in listed]
           == [("src/engine/renderer.cpp", 12, 13), ("src/engine/shaders/post/tonemap.frag", 5, 5)]
           and "`src/engine/renderer.cpp:12-13`" in said[-1] and "`src/engine/shaders/post/tonemap.frag:5`" in said[-1],
           "the findings block lists the report's own findings at their places")

    # [[BPR-2227]], RFC-BPR-0129. A plain answer carries the blocks its
    # request's Feature contracts ask for, and only those; the words vary
    # them; a Report or Thread claims contract is answered in its shape.
    comment = "info string is bpr-suggested-comment, then a space"
    change = "info string is suggestion, then a space"
    fix = "info string is bpr-proposed-fix"
    ask = lambda text: claude_answer(run(claude, ["-p"], user(text)).stdout)
    every = ask(f"Where should the resize clamp? src/engine/renderer.cpp\n{comment}\n{change}\n{fix}")
    expect(every.startswith("Fixture answer") and "````bpr-suggested-comment src/engine/renderer.cpp:12-13\n" in every
           and "```suggestion src/engine/renderer.cpp:12-13\n" in every and "```bpr-proposed-fix\n--- a/src/engine/renderer.cpp\n" in every,
           f"each declared block, at its place: {every!r}")
    only = ask(f"Where? src/engine/renderer.cpp\n{change}")
    expect("```suggestion " in only and "bpr-suggested-comment" not in only and "bpr-proposed-fix" not in only, f"only the declared ones: {only!r}")
    expect("```" not in ask(f"Answer briefly and leave out the blocks.\n{comment}"), "left out when asked")
    bad = ask(f"Answer with malformed blocks.\n{comment}\n{change}\n{fix}")
    expect(":twelve" in bad and "```suggestion\n" in bad and "```bpr-proposed-fix\nClamp" in bad, f"malformed when asked: {bad!r}")
    stray = ask("Answer with an undeclared block.")
    expect("bpr-suggested-comment" in stray and "bpr-proposed-fix" in stray, f"an undeclared block when asked: {stray!r}")
    expect("bpr-proposed-fix" not in ask(f"What could this change break?\n{fix}"), "a canned report is left as its courses read it")
    expect(ask("Tell me about it.\nResult: Report (bpr.result.report).").startswith("# What the resize does\n\n"), "a Report's contract gets a report")
    expect(ask("Was it?\nResult: Thread claims (bpr.result.thread-claims).").startswith("**Partly**"), "Thread claims' contract gets a claim")
    expect("## Must fix" in ask("Look it over. ```bpr-findings\nResult: Findings report (bpr.result.findings-report)."), "a Findings report's contract gets a review")

    # Look ask-v004: a tool-free run (What changed since my review) is told
    # `--tools ""`; its init frame lists no tool and it reads no file.
    free = run(claude, ["--tools", "", "-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"], user("returning.operation\tlatest_upload"))
    first = frames(free.stdout)
    expect(first[0]["type"] == "system" and first[0]["tools"] == [] and first[0]["mcp_servers"] == [], f"a tool-free run's init lists no tool: {first[0]}")
    expect(not any(frame.get("type") == "user" or '"tool_use"' in json.dumps(frame) for frame in first), "a tool-free run uses no tool")
    expect("# What changed since your review" in claude_answer(free.stdout), "and still answers")
    narrow = frames(run(claude, ["--tools", "Read,Grep,Glob,Bash", "-p"], user("anything")).stdout)
    expect(narrow[0]["tools"] == ["Read", "Grep", "Glob", "Bash"], f"a read-only run's init lists its tools: {narrow[0]}")

    crashed = run(claude, ["-p"], user("FIXTURE_CRASH"))
    expect(crashed.returncode != 0 and "scripted" in crashed.stderr, "a scripted crash fails")
    limited = run(claude, ["-p"], user("anything"), {"BPR_FIXTURE_AGENT_FAIL": "usage-limit"})
    expect(limited.returncode != 0 and "usage limit" in claude_answer(limited.stdout), "a scripted usage limit says so")
    limited = run(codex, ["exec"], "FIXTURE_USAGE_LIMIT")
    expect(limited.returncode != 0 and "usage limit" in limited.stdout, "codex's usage limit says so")
    check_steerable(claude)
    check_tour_revision(claude)
    check_held_turn(claude)
    check_acp(agy)
    check_staged_skills(claude)
    check_started_in_added_folder(claude)
    check_launcher_quirks(claude, codex)
    print("fixture-agent-answers:pass")
    return 0


if __name__ == "__main__":
    sys.exit(main())
