#!/usr/bin/env python3
"""Freezes a tests-on build for an attended look, or a tests-off build for a
live one, and removes one.

A frozen attended build is a commit exported into its own root, built there,
and opened by a launcher the owner runs. A tests-on build compiles absolute
paths to its own `src/tests/fixtures`, so the launcher checks the fixture tree
before it starts the application. That check used to run only when the owner
launched: BPR-1331 and BPR-1339's v001 launchers checked
`tests/fixtures/github/pull-requests/conventional-comments-v1`, a directory no
commit ever had (the fixture's contract is
`tests/fixtures/github/contracts/v1/conventional-comments-v1`), and both
reviews came back as `FIXTURES_MISSING`. The application, launched by hand with
the same arguments, had shown the file.

So the launcher is written here, from one template, and the freeze runs it:
`launch.py --check` makes the launcher's own fixture check and then starts the
application offscreen with the launcher's own arguments until the file shows
(and, for `--next-push`, again on the pushed head). A freeze whose launcher
cannot reach the file fails here, not in front of the owner.

The check's next-push start begins only once everything the first start
started has exited, its own process group and any helper in a session of its
own (BPR-2239: the next push exited within seconds, intermittently, after
`stop()` had waited for the first start's leader alone). A failed check keeps
its scratch directory and prints the failing start's log path and last lines
(`CHECK_KEPT:`, `CHECK_LOG:`); the freeze prints the check's stderr too. A look
on a file asks the Fixture agent every ask at that file; What changed since
my review is required only at the next push, and a look with no push says it
is rightly absent.

A look that starts on the pull request's own opening page (its Overview)
rather than on a file freezes with `--open-pull-request` instead of
`--open-file`; its launcher passes `--attended-open-pull-request` and waits for
`ATTENDED_PULL_REQUEST_OPENED` (BPR-1350's look at the Overview heading), or
for a course that goes on from there, the `ATTENDED_` line `--ready` names
(BPR-2106's Address feedback look waits for
`ATTENDED_ADDRESS_FEEDBACK_REOPENED`).

A look that must reach live GitHub (an approval that publishes, a tour
published on MikeMarcin/BPR-Test) freezes with `--live` instead: the
`app-release` preset with tests off, which is the only build that holds a
publication grant, and no fixture. Its launcher gives the application its own
home inside the root (`CFFIXED_USER_HOME`, which the macOS standard paths and
preferences read), so the frozen build's profile, sign-in, review data and
settings live in the root and never touch the person's own; `HOME` is kept,
so `gh` still finds the person's sign-in. Its `--check` confirms the build
is tests-off (no fixture option in the executable) and sealed, runs the
application's own `--self-test` offscreen, then starts it offscreen with the
owner's own arguments on the root's own home, waits until it has stayed up and
written its data there, and empties that home again. The source is sealed
before that check: bpr-live-v001 was checked unsealed, its launch left the
application's update control folder beside the bundle, the seal made that
folder unwritable, and every later start refused (`STARTUP_FAILED`). The
owner's launch opens it on the root's home and leaves the window to them.

On Windows a freeze configures `windows-qualification-release` instead (the
Visual Studio generator, which finds MSVC itself, built Release at `--jobs`
projects, default four): `app-release` is a Ninja graph, which has no compiler
outside a developer prompt. Its launcher puts the Qt and xdiff DLL folders on PATH, gives
a live build its own profile by moving USERPROFILE (which every Windows known
folder follows) to the root's home, with a junction to the person's own gh
configuration so gh still finds their sign-in, and ends a start's process tree
with `taskkill /T`.

Usage:
    freeze_attended_build.py freeze --live --name NAME [--commit REV --not-head-because REASON] [--title TEXT] [--parent DIR]
        [--argument ARG]... [--target TARGET]... [--wait SECONDS] [--jobs N]
    freeze_attended_build.py freeze --name NAME --fixture FIXTURE (--open-file PATH | --open-pull-request)
        [--also-overview "FIXTURE [ARG ...]"]... [--also-feedback-response] [--also-branch-history] [--also-author-source] [--also-feedback-implement] [--also-prepared-answers] [--also-prompt-check] [--also-prompt-versions]
        [--commit REV --not-head-because REASON] [--title TEXT] [--next-push [--prepared LINE]] [--require RELPATH]... [--parent DIR]
        [--argument ARG]... [--target TARGET]... [--generate COMMAND]...
        [--ready LINE] [--wait SECONDS] [--jobs N]
    freeze_attended_build.py remove ROOT

A freeze takes this checkout's own clean HEAD: bpr-live-v002 was frozen from
a commit the lane had already left, and the owner judged a stop card that no
longer existed. Any other commit, or a tree with uncommitted tracked changes,
is refused before anything is exported unless `--not-head-because` says why.
The root's marker records the commit, its subject and date, the branch and
the HEAD at freeze; the launcher prints that line whenever it checks or
opens; and the freeze prints it as `SESSION_LINE:`, for the attended
session's content to carry verbatim.

For several independent single-head looks, `--also-overview "FIXTURE [ARG ...]"`
adds an Overview launcher with its own arguments, preflight and launch check.
The same tests-on executable serves them all. Keep the root until every look
using it is finished. Only the main launcher can use next-push data.

`freeze` prints `FROZEN_COMMIT:<sha>`, `SESSION_LINE:<text>`, `FROZEN_ROOT:<root>` and `LAUNCH:python3 <root>/launch.py`
(on Windows, `LAUNCH:& "<python.exe>" "<root>\\launch.py"` for PowerShell), or
`FREEZE_FAILED:<reason>` and exits 1 (the root is kept for diagnosis).
`remove` deletes only a root this script froze, finished or failed partway: a
freeze marks its root pending before it exports anything, and a root from
before that marker is recognized by its shape (see `freeze_root`).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import stat
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import NamedTuple

REPOSITORY = Path(__file__).resolve().parents[1]
MARKER = ".frozen-attended-build.json"
OPENED = "ATTENDED_PULL_REQUEST_OPENED"
BUILD = "build/app-release-tests"
EXECUTABLE = f"{BUILD}/src/app/better_pull_review.app/Contents/MacOS/better_pull_review"
FIXTURE_TREES = ("tests/fixtures/github/contracts/v1", "tests/fixtures/github/pull-requests")
LIVE_BUILD = "build/app-release"
LIVE_EXECUTABLE = f"{LIVE_BUILD}/src/app/BetterPullReview.app/Contents/MacOS/BetterPullReview"
# Windows: one multi-config Visual Studio tree per freeze, built Release.
WINDOWS_BUILD = "build/tests"
WINDOWS_LIVE_BUILD = "build/live"
WINDOWS_IMAGE = "src/app/Release/better_pull_review.exe"
# MSBuild projects at once on a Windows freeze (`--jobs`); never above eight.
WINDOWS_JOBS = 4
NINJA_JOBS = 8  # A build that joins the build-jobserver pool ignores it.
# Written when a freeze creates its root, before anything is exported, so a
# freeze that fails partway leaves a root `remove` recognizes.
PENDING = ".frozen-attended-build.pending.json"
# A tests-only option name: a tests-off image carries none of them.
TESTS_ONLY_OPTION = b"github-fixture"

LAUNCHER = '''#!/usr/bin/env python3
r"""Open the frozen build for the owner's look: {title}.

{commit}
Made by scripts/freeze_attended_build.py. Starts the fixture pull request {fixture} signed in, {opens},
and leaves the window to you. Checks the build and the fixture tree first and
reports within seconds if the application exits.
{next_push_doc}
    --check     make the same checks, then open it offscreen until it
                shows and close it (what the freeze ran){next_push_check}
"""
import ctypes
import hashlib
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT / "src"
EXECUTABLE = SOURCE / {executable!r}
REQUIRED = [SOURCE / relative for relative in {required!r}]
FIXTURE = {fixture!r}
# None opens the pull request on its own opening page (its Overview).
OPEN_FILE = {open_file!r}
RESPONSE = {response!r}
NEXT_PUSH = {next_push!r}
# RFC-BPR-0140. The line that says the first head's start has made the
# marks the look needs; None when the person makes them.
PREPARED = {prepared!r}
# Further application arguments; {{build}} is the build tree in this root.
EXTRA = [argument.replace("{{build}}", str(SOURCE / {build!r})) for argument in {extra!r}]
# Windows: the folders holding the DLLs the build links (Qt, xdiff), which the
# loader finds only on PATH; prepended to it for every start.
RUNTIME_PATH = {runtime_path!r}
WINDOWS = os.name == "nt"
READY = {ready!r}
WAIT_SECONDS = {wait}
FROZEN = {commit!r}
DATA = ROOT / "review-data"
PUSHED = DATA / "pushed"
LOG = ROOT / (Path(__file__).stem + ".log")
# [[BPR-2177]] (owner, 2026-11-14). A tests-on look runs the fixture agent,
# never the person's own: the build holds it, the executable names its folder,
# and the check's launch finds a stand-in `claude`, `codex` and ([[BPR-2423]])
# Antigravity's `agy` first on PATH that would leave a mark if anything started
# them.
FIXTURE_AGENTS = SOURCE / {build!r} / "fixture-agent"


def preflight() -> bool:
    if not EXECUTABLE.is_file():
        print(f"BUILD_MISSING: {{EXECUTABLE}}")
        return False
    for name in ("claude", "codex", "agy"):
        if not (FIXTURE_AGENTS / (name + (".exe" if WINDOWS else ""))).is_file():
            print(f"FIXTURE_AGENT_MISSING: {{FIXTURE_AGENTS / name}}")
            return False
    for folder in RUNTIME_PATH:
        if not Path(folder).is_dir():
            print(f"RUNTIME_MISSING: {{folder}}")
            return False
    if b"/fixture-agent" not in EXECUTABLE.read_bytes():
        print("FIXTURE_AGENT_UNNAMED: the executable does not name the fixture agent's folder")
        return False
    if RESPONSE:
        for name, digest in RESPONSE["images"].items():
            path = SOURCE / name
            if not path.is_file() or path.is_symlink() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                print(f"RESPONSE_IMAGE_CHANGED: {{path}}")
                return False
        if not Path(RESPONSE["git"]).is_file():
            print("GIT_MISSING")
            return False
    for path in REQUIRED:
        if not path.exists():
            print(f"FIXTURES_MISSING: {{path}}")
            return False
    return True


def arguments(data, phase):
    if RESPONSE:
        if RESPONSE["argument"] == "--prompt-versions":
            return [str(SOURCE / RESPONSE["program"]), RESPONSE["argument"], RESPONSE["step"]]
        if RESPONSE["argument"] == "--prompt-check":
            return [str(SOURCE / RESPONSE["program"]), RESPONSE["argument"]]
        # The desktop course creates a private worktree and local bare
        # remote, and runs the frozen fixture agent by its absolute path.
        return [str(SOURCE / RESPONSE["program"]), "--git", RESPONSE["git"],
                "--agent", str(SOURCE / RESPONSE["agent"]), RESPONSE["argument"], RESPONSE["step"]]

    opening = ["--attended-open-pull-request"] if OPEN_FILE is None else ["--attended-open-file", OPEN_FILE]
    result = [str(EXECUTABLE), "--github-fixture", FIXTURE, "--attended-launch", *opening, *EXTRA]
    if data is not None:
        result += ["--epoch-fixture-root", str(data / "data"), "--epoch-fixture-phase", phase]
    return result


def private_directory(path):
    path.mkdir(mode=0o700, exist_ok=True)
    os.chmod(path, 0o700)
    return path


def sentinels(folder, mark):
    """A `claude`, a `codex` and an `agy` that leave `mark` if anything starts them."""
    folder.mkdir(exist_ok=True)
    for name in ("claude", "codex", "agy"):
        if WINDOWS:
            # PATHEXT finds a `.cmd` where an installed agent would be found.
            (folder / f"{{name}}.cmd").write_text(f'@echo %~f0 %*>>"{{mark}}"\\n@exit /b 1\\n')
            continue
        program = folder / name
        program.write_text(f"#!/bin/sh\\necho \\"$0 $*\\" >> '{{mark}}'\\nexit 1\\n")
        program.chmod(0o755)


def start(command, log_path, offscreen, path_first=None, extra_environment=None):
    environment = dict(os.environ)
    environment.update(extra_environment or {{}})
    if RESPONSE:
        for key in list(environment):
            if key.startswith("GIT_") or key == "BPR_LOCAL_DRAFT_RENDER_DIR":
                environment.pop(key)
        environment.update(GIT_ALLOW_PROTOCOL="file", GIT_TERMINAL_PROMPT="0", GIT_CONFIG_NOSYSTEM="1",
                           GIT_CONFIG_GLOBAL=os.devnull)
        if path_first is not None:
            command = [*command, "--check"]
    environment["PATH"] = os.pathsep.join([*RUNTIME_PATH, environment.get("PATH", "")])
    if path_first is not None:
        environment["PATH"] = f"{{path_first}}{{os.pathsep}}{{environment.get('PATH', '')}}"
    environment.pop("QT_QPA_PLATFORM", None)
    environment.pop("QT_STYLE_OVERRIDE", None)
    if offscreen:
        environment["QT_QPA_PLATFORM"] = "offscreen"
        if WINDOWS:
            # Qt ships no fonts and offscreen has no font configuration there.
            environment["QT_QPA_FONTDIR"] = os.path.join(os.environ.get("WINDIR", "C:\\\\Windows"), "Fonts")
    with log_path.open("w", encoding="utf-8") as log:
        return subprocess.Popen(command, cwd=str(ROOT), env=environment, stdout=log, stderr=subprocess.STDOUT, **SEPARATE)


# The start runs apart from this launcher: its own session (and process group)
# on POSIX, its own process group on Windows, where there is no session.
SEPARATE = {{"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP}} if WINDOWS else {{"start_new_session": True}}


def end_tree(process):
    """Windows: ends the start and everything it started, by its process ID."""
    if process.poll() is None:
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       check=False)
    process.wait()


def await_shown(process, log_path, ready=None):
    """Returns (shown line or None, head or None, message)."""
    ready = ready or READY
    deadline = time.monotonic() + WAIT_SECONDS + (360 if ready != READY else 0)
    while time.monotonic() < deadline:
        text = log_path.read_text(encoding="utf-8", errors="replace")
        lines = text.splitlines()
        head = next((line.split(":", 1)[1] for line in lines if line.startswith("ATTENDED_HEAD:")), None)
        for line in lines:
            if line.startswith(ready) or (line.startswith("ATTENDED_") and "_FAILED" in line):
                return line, head, ""
        if process.poll() is not None:
            return None, head, f"EXITED {{process.returncode}} within seconds; log {{log_path}}:\\n{{text}}"
        time.sleep(0.25)
    return None, None, f"No setup line after {{WAIT_SECONDS}} seconds (pid {{process.pid}}). Log: {{log_path}}"


def children(pid):
    """`pid`'s running children, from libproc on macOS (a test's sandbox
    refuses `ps`) and from /proc on Linux. Windows ends a start's tree with
    `taskkill /T` instead."""
    if WINDOWS:
        return []
    if sys.platform.startswith("linux"):
        found = []
        try:
            tasks = os.listdir(f"/proc/{{pid}}/task")
        except OSError:
            return []
        for task in tasks:
            try:
                with open(f"/proc/{{pid}}/task/{{task}}/children", encoding="ascii") as listed:
                    found.extend(int(child) for child in listed.read().split())
            except (OSError, ValueError):
                continue
        return found
    buffer = (ctypes.c_int * 1024)()
    try:
        count = ctypes.CDLL("/usr/lib/libproc.dylib").proc_listchildpids(pid, buffer, ctypes.sizeof(buffer))
    except OSError:
        return []
    return [child for child in buffer[:max(count, 0)] if child > 0]


def descendants(pid):
    """Every process `pid` started that is still running, its own groups included."""
    found, waiting = [], [pid]
    while waiting:
        for child in children(waiting.pop()):
            found.append(child)
            waiting.append(child)
    return found


def running(pid, group=False):
    try:
        (os.killpg if group else os.kill)(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def stop(process):
    """Ends one start and waits until nothing it started is left.

    [[BPR-2239]]. The next push's start reads the data this start wrote, so it
    begins only once this start's whole process group has exited, and every
    process it started in a group of its own (an agent runs in its own
    session) with it. Waiting for the leader alone let a helper of the first
    start outlive it. Returns the process IDs that had to be killed.
    """
    if WINDOWS:
        end_tree(process)
        return []
    started = descendants(process.pid)
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            process.wait(timeout=15)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
    deadline = time.monotonic() + 20
    while True:
        left = [pid for pid in started if running(pid)]
        if not left and not running(process.pid, group=True):
            return []
        if time.monotonic() > deadline:
            for pid in left:
                try:
                    os.kill(pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            return left
        time.sleep(0.1)


def kept(scratch, log_path):
    """[[BPR-2239]]. A failed check keeps its scratch and prints the end of
    the failing start's log, so the cause is read the first time."""
    print(f"CHECK_KEPT: {{scratch}}")
    print(f"CHECK_LOG: {{log_path}}")
    text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.is_file() else ""
    for line in text.splitlines()[-40:]:
        print(f"CHECK_LOG| {{line}}")


def check(native):
    """Opens the build as the launcher does and closes it once the file shows.

    A failed check keeps its scratch directory and prints the end of the
    failing start's log; a passed one removes it.
    """
    print(FROZEN)
    if not preflight():
        return 1
    scratch = Path(tempfile.mkdtemp(prefix="check.", dir=str(ROOT)))
    last = [scratch / "single.log"]
    result = 1
    try:
        result = checked(native, scratch, last)
        return result
    finally:
        if result == 0:
            shutil.rmtree(scratch, ignore_errors=True)
        else:
            kept(scratch, last[0])


def checked(native, scratch, last):
    courses = [("single", "first head")]
    if NEXT_PUSH:
        courses.append(("reuse", "next push"))
    heads = []
    for phase, label in courses:
        data = scratch if NEXT_PUSH else None
        log_path = scratch / f"{{phase}}.log"
        last[0] = log_path
        sentinels(scratch / "real-agents", scratch / "real-agent-started")
        process = start(arguments(data, phase), log_path, offscreen=not native or (PREPARED is not None and phase == "single"),
                        path_first=scratch / "real-agents")
        ready = PREPARED if PREPARED is not None and phase == "single" else READY
        try:
            line, head, message = await_shown(process, log_path, ready)
        finally:
            killed = stop(process)
        if killed:
            print(f"CHECK_NOTE ({{label}}): the start left processes running, killed: {{killed}}")
        if line is None or not line.startswith(ready):
            print(f"CHECK_FAILED ({{label}}): {{line or message}}")
            return 1
        if (scratch / "real-agent-started").exists():
            print(f"CHECK_FAILED ({{label}}): REAL_AGENT_STARTED: {{(scratch / 'real-agent-started').read_text().strip()}}")
            return 1
        heads.append(head)
        print(f"CHECK_OK ({{label}}): {{line}} head {{head}}")
    print(f"CHECK_OK fixture agent: {{FIXTURE_AGENTS}}; no real agent program started")
    if OPEN_FILE is not None and READY == "ATTENDED_FILE_SHOWN":
        # Look ask-v002 (owner, 2026-11-14: "Aren't we supposed to have a
        # mack agent for testing now?"): the look opened on an agent that
        # never answered. The build asks the review bar's What could this
        # change break? by itself and must get the fixture agent's answer,
        # as a report, with no step and no real agent.
        log_path = scratch / "fixture-agent.log"
        last[0] = log_path
        sentinels(scratch / "real-agents", scratch / "real-agent-started")
        # Look ask-v004 (owner: "still doesnt work"): at the push the
        # look opens on, the build asks everything it offers (What changed
        # since my review first, every quick ask, typed questions with the
        # line chip, a continuation, a queue); every turn must answer.
        # [[BPR-2239]]: a look on a file with no push has no review to return
        # to, so What changed is not offered there; the build asks the rest
        # at the look's own file and names What changed as skipped.
        process = start(arguments(scratch if NEXT_PUSH else None, "reuse" if NEXT_PUSH else "single"), log_path, offscreen=True,
                        path_first=scratch / "real-agents",
                        extra_environment={{"BPR_ATTENDED_FIXTURE_AGENT_CHECK": "1" if NEXT_PUSH else "file", "BPR_FIXTURE_AGENT_PAUSE_MS": "30"}})
        try:
            line, _, message = await_shown(process, log_path, "ATTENDED_FIXTURE_AGENT_ANSWERED")
        finally:
            stop(process)
        # Look ask-v003 (owner: "The footer does not say fixture agent").
        if (line is None or not line.startswith("ATTENDED_FIXTURE_AGENT_ANSWERED:Fixture agent")
                or ":footer=Fixture agent" not in line or ":report=1:menus=" not in line
                # Look ask-v008: every report's menu reached each section.
                or not line.rsplit("=", 1)[1].isdigit() or int(line.rsplit("=", 1)[1]) < 5):
            print(f"CHECK_FAILED (fixture agent answers): FIXTURE_AGENT_SILENT: {{line or message}}")
            return 1
        if (scratch / "real-agent-started").exists():
            print(f"CHECK_FAILED (fixture agent answers): REAL_AGENT_STARTED: {{(scratch / 'real-agent-started').read_text().strip()}}")
            return 1
        print(f"CHECK_OK (fixture agent answers): {{line}}")
        if not NEXT_PUSH and "What changed" in line.split(":skipped=", 1)[-1].split(":report=", 1)[0]:
            print("CHECK_OK (What changed since my review): not offered, rightly: this look has no next push, "
                  "so there is no earlier review to return to")
    if NEXT_PUSH and (not heads[0] or heads[0] == heads[1]):
        print(f"CHECK_FAILED: the next push showed head {{heads[1]}}, the first head {{heads[0]}}")
        return 1
    return 0


def main():
    options = set(sys.argv[1:])
    known = {{"--check", "--native"}} | ({{"--next-push", "--fresh"}} if NEXT_PUSH and PREPARED is None else set())
    if not options <= known or ("--native" in options and "--check" not in options):
        print(__doc__)
        return 2
    if "--check" in options:
        return check("--native" in options)
    if not preflight():
        return 1
    data = None
    phase = "single"
    if PREPARED is not None:
        # The first head's start makes the marks offscreen, on fresh data,
        # and the look opens on the update.
        if DATA.exists():
            shutil.rmtree(DATA)
        data = private_directory(DATA)
        prepare_log = ROOT / "prepare.log"
        process = start(arguments(data, "single"), prepare_log, offscreen=True)
        try:
            line, _, message = await_shown(process, prepare_log, PREPARED)
        finally:
            stop(process)
        if line is None or not line.startswith(PREPARED):
            print(line or message)
            return 1
        phase = "reuse"
    elif NEXT_PUSH:
        if "--fresh" in options and DATA.exists():
            shutil.rmtree(DATA)
        data = private_directory(DATA)
        if "--next-push" in options:
            phase = "reuse"
            PUSHED.touch()
        elif PUSHED.exists():
            print("This review data has already seen the push. Run with --next-push to open it again,")
            print("or with --fresh to start over on the first head.")
            return 1
    print(FROZEN)
    process = start(arguments(data, phase), LOG, offscreen=False)
    line, head, message = await_shown(process, LOG)
    if line is None:
        print(message)
        return 1
    print(f"{{line}}\\nThe window is yours (pid {{process.pid}}, head {{head}}). Log: {{LOG}}")
    return 0 if line.startswith(READY) else 1


if __name__ == "__main__":
    sys.exit(main())
'''

LIVE_LAUNCHER = '''#!/usr/bin/env python3
r"""Open the frozen live build: {title}.

{commit}
Made by scripts/freeze_attended_build.py with tests off, so it reaches live GitHub. It keeps its own profile in {root}/home: sign in there
the first time (the gh account you are signed in with is offered); nothing of
your own BetterPullReview profile is read or changed. Checks the build first
and reports within seconds if the application exits.

    --check     confirm the build is tests-off and sealed, run its self-test
                offscreen, then open it offscreen exactly as you will (the
                same arguments, on {root}/home) until it is up, close it and
                empty that home again (what the freeze ran). A home that
                already holds your sign-in is left alone: the launch is
                checked on a scratch home instead
"""
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT / "src"
EXECUTABLE = SOURCE / {executable!r}
TESTS_ONLY_OPTION = {tests_only!r}
EXTRA = [argument.replace("{{build}}", str(SOURCE / {build!r})) for argument in {extra!r}]
# Windows: the folders holding the DLLs the build links (Qt, xdiff), which the
# loader finds only on PATH; prepended to it for every start.
RUNTIME_PATH = {runtime_path!r}
SELF_TEST_LINES = {self_test_lines!r}
WAIT_SECONDS = {wait}
FROZEN = {commit!r}
HOME = ROOT / "home"
LOG = ROOT / "launch.log"
WINDOWS = os.name == "nt"
# Where the application keeps its data under a home: macOS's application
# support folder, Windows's local application data (the known folder follows
# USERPROFILE).
DATA = Path("AppData/Local/BetterPullReview" if WINDOWS else "Library/Application Support/BetterPullReview")
# The start runs apart from this launcher: its own session on POSIX, its own
# process group on Windows.
SEPARATE = {{"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP}} if WINDOWS else {{"start_new_session": True}}


def preflight() -> bool:
    if not EXECUTABLE.is_file():
        print(f"BUILD_MISSING: {{EXECUTABLE}}")
        return False
    if TESTS_ONLY_OPTION in EXECUTABLE.read_bytes():
        print(f"TESTS_ON_BUILD: {{EXECUTABLE}} carries the tests-only option {{TESTS_ONLY_OPTION.decode()}}")
        return False
    for folder in RUNTIME_PATH:
        if not Path(folder).is_dir():
            print(f"RUNTIME_MISSING: {{folder}}")
            return False
    if WINDOWS:
        # A read-only attribute does not stop anything writing into a Windows
        # folder, and the Windows image keeps no update control folder beside
        # itself; the seal there is the read-only image.
        if os.access(EXECUTABLE, os.W_OK):
            print(f"BUILD_NOT_SEALED: {{EXECUTABLE}} is writable")
            return False
        return True
    # The application keeps its update control folder beside its bundle when
    # it may write there. One made by an unsealed launch and then sealed
    # refuses every later start (bpr-live-v001), so the folder holding the
    # bundle must be read-only and hold no such folder.
    bundle_folder = EXECUTABLE.parents[2].parent
    if os.access(bundle_folder, os.W_OK):
        print(f"BUILD_NOT_SEALED: {{bundle_folder}} is writable")
        return False
    left = sorted(path.name for path in bundle_folder.glob(".bpr-update-*"))
    if left:
        print(f"BUILD_NOT_SEALED: {{bundle_folder}} holds {{', '.join(left)}} from a launch before it was sealed")
        return False
    return True


def private_directory(path):
    path.mkdir(mode=0o700, parents=True, exist_ok=True)
    os.chmod(path, 0o700)
    return path


def windows_home(home):
    """Makes `home` a Windows profile the application can use: the known
    folders under it exist (the application asks for them verified), and the
    person's own gh configuration is reached through a junction, as HOME keeps
    it reachable on macOS, so gh still finds their sign-in."""
    roaming = private_directory(home / "AppData" / "Roaming")
    private_directory(home / "AppData" / "Local")
    own = Path(os.environ.get("APPDATA", "")) / "GitHub CLI"
    linked = roaming / "GitHub CLI"
    if os.environ.get("APPDATA") and own.is_dir() and not os.path.lexists(linked):
        subprocess.run(["cmd", "/c", "mklink", "/J", str(linked), str(own)], stdout=subprocess.DEVNULL, check=False)


def empty(home):
    """Removes `home`, unlinking any junction in it first: a junction is a
    link to the person's own files, never something to delete through."""
    if not home.exists():
        return
    for directory, folders, _ in os.walk(home):
        for name in list(folders):
            path = Path(directory) / name
            if os.path.isjunction(path) or path.is_symlink():
                folders.remove(name)
                if os.path.isjunction(path):
                    os.rmdir(path)
                else:
                    os.unlink(path)
    shutil.rmtree(home, ignore_errors=True)


def start(command, home, log_path, offscreen):
    environment = dict(os.environ)
    environment.pop("QT_QPA_PLATFORM", None)
    environment.pop("QT_STYLE_OVERRIDE", None)
    if WINDOWS:
        # Every Windows known folder (local and roaming application data,
        # the profile) follows USERPROFILE.
        environment["USERPROFILE"] = str(private_directory(home))
        windows_home(home)
        environment["PATH"] = os.pathsep.join([*RUNTIME_PATH, environment.get("PATH", "")])
    else:
        environment["CFFIXED_USER_HOME"] = str(private_directory(home))
    if offscreen:
        environment["QT_QPA_PLATFORM"] = "offscreen"
        if WINDOWS:
            # Qt ships no fonts and offscreen has no font configuration there.
            environment["QT_QPA_FONTDIR"] = os.path.join(os.environ.get("WINDIR", "C:\\\\Windows"), "Fonts")
    with log_path.open("w", encoding="utf-8") as log:
        return subprocess.Popen(command, cwd=str(ROOT), env=environment, stdout=log, stderr=subprocess.STDOUT, **SEPARATE)


def stop(process):
    if WINDOWS:
        if process.poll() is None:
            subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, check=False)
        process.wait()
        return
    if process.poll() is None:
        os.killpg(process.pid, signal.SIGTERM)
        try:
            process.wait(timeout=15)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()


def await_up(process, home, log_path):
    """Returns an empty message once the application has stayed up with its
    data under `home`, or why not."""
    deadline = time.monotonic() + WAIT_SECONDS
    up_since = None
    while time.monotonic() < deadline:
        if process.poll() is not None:
            return f"EXITED {{process.returncode}} within seconds; log {{log_path}}:\\n{{log_path.read_text(encoding='utf-8', errors='replace')}}"
        if (home / DATA).is_dir():
            up_since = up_since or time.monotonic()
            if time.monotonic() - up_since >= 5:
                return ""
        time.sleep(0.25)
    return f"Not up with its data under {{home}} after {{WAIT_SECONDS}} seconds (pid {{process.pid}}). Log: {{log_path}}"


def check():
    print(FROZEN)
    if not preflight():
        return 1
    scratch = Path(tempfile.mkdtemp(prefix="check.", dir=str(ROOT)))
    try:
        log_path = scratch / "self-test.log"
        process = start([str(EXECUTABLE), "--self-test", *EXTRA], scratch / "self-test-home", log_path, offscreen=True)
        try:
            process.wait(timeout=WAIT_SECONDS)
        except subprocess.TimeoutExpired:
            stop(process)
            print(f"CHECK_FAILED (self-test): no result after {{WAIT_SECONDS}} seconds")
            return 1
        said = log_path.read_text(encoding="utf-8", errors="replace")
        missing = [line for line in SELF_TEST_LINES if line not in said.splitlines()]
        if process.returncode != 0 or missing:
            print(f"CHECK_FAILED (self-test): exit {{process.returncode}}, missing {{missing}}:\\n{{said}}")
            return 1
        print(f"CHECK_OK (self-test): exit 0 with {{', '.join(SELF_TEST_LINES) or 'no required line'}}")
        # The owner's launch: the same executable, arguments and home. Only the
        # platform differs: offscreen, so no window reaches anyone's screen.
        in_use = HOME.exists() and any(HOME.iterdir())
        home = scratch / "home" if in_use else HOME
        log_path = scratch / "launch.log"
        process = start([str(EXECUTABLE), *EXTRA], home, log_path, offscreen=True)
        try:
            message = await_up(process, home, log_path)
        finally:
            stop(process)
            if not in_use:
                empty(HOME)
        if message:
            print(f"CHECK_FAILED (launch): {{message}}")
            return 1
        where = "a scratch home (the root's home holds a profile)" if in_use else f"{{HOME}}, emptied again"
        print(f"CHECK_OK (launch): up with its data under {{where}}")
        return 0
    finally:
        empty(scratch)


def main():
    options = set(sys.argv[1:])
    if not options <= {{"--check"}}:
        print(__doc__)
        return 2
    if "--check" in options:
        return check()
    if not preflight():
        return 1
    print(FROZEN)
    process = start([str(EXECUTABLE), *EXTRA], HOME, LOG, offscreen=False)
    message = await_up(process, HOME, LOG)
    if message:
        print(message)
        return 1
    print(f"The window is yours (pid {{process.pid}}). Its profile is {{HOME}}. Log: {{LOG}}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
'''

class Layout(NamedTuple):
    """How one platform configures, builds and finds a frozen image."""
    preset: str
    build: str
    executable: str
    configure: tuple[str, ...]
    build_options: tuple[str, ...]


def layout(platform: str, *, live: bool, jobs: int = WINDOWS_JOBS) -> Layout:
    """The preset, build tree, image and options a freeze uses on `platform`.

    macOS (and Linux) build the Ninja `app-release` preset at eight jobs, or in
    the machine's build-jobserver pool where one is installed. On Windows
    `app-release` is a Ninja graph with no compiler unless a Visual Studio
    developer prompt supplied one, so a Windows freeze configures
    `windows-qualification-release`: the Visual Studio generator, which finds
    MSVC itself, built in its Release configuration (what the Windows
    qualification builds use), with tests on or off as the freeze needs.
    Its short build folders keep the root's paths under MAX_PATH.
    """
    testing = "-DBUILD_TESTING=OFF" if live else "-DBUILD_TESTING=ON"
    if platform == "win32":
        build = WINDOWS_LIVE_BUILD if live else WINDOWS_BUILD
        return Layout(preset="windows-qualification-release", build=build, executable=f"{build}/{WINDOWS_IMAGE}",
                      configure=(testing, *(("-DCMAKE_TEST_BUILD_DEPENDS=OFF",) if live else ())),
                      build_options=("--config", "Release", "--parallel", str(jobs)))
    # Linux has a plain tests-on executable. The live launcher requires
    # platform-specific profile isolation, which this fixture path never uses.
    fixture_image = f"{BUILD}/src/app/better_pull_review" if platform.startswith("linux") else EXECUTABLE
    return Layout(preset="app-release", build=LIVE_BUILD if live else BUILD, executable=LIVE_EXECUTABLE if live else fixture_image,
                  configure=(testing,), build_options=("--parallel", str(NINJA_JOBS)))


def windows_runtime_path(build: Path) -> list[str] | str:
    """The folders a Windows image's DLLs load from, or why they were not found.

    Nothing deploys Qt or xdiff beside a build-tree executable (the tests put
    the same two folders on PATH; BPR-0430, BPR-1485), so the launcher does.
    """
    cache = build / "CMakeCache.txt"
    qt_dir = next((line.split("=", 1)[1].strip() for line in cache.read_text(encoding="utf-8", errors="replace").splitlines()
                   if line.startswith("Qt6_DIR:")), "") if cache.is_file() else ""
    qt_bin = Path(qt_dir).parents[2] / "bin" if qt_dir else None
    if qt_bin is None or not (qt_bin / "Qt6Core.dll").is_file():
        return f"no Qt6Core.dll beside Qt6_DIR {qt_dir!r} in {cache}"
    xdiff = build / "Release" / "bpr_xdiff.dll"
    if not xdiff.is_file():
        return f"no {xdiff}"
    return [str(qt_bin.resolve()), str(xdiff.parent.resolve())]


# What a tests-off `--self-test` says on macOS when it passed (the CLI entry
# offered; build-and-test-reference.md, tests-disabled self-test).
LIVE_SELF_TEST_LINES = ("CLI_ENTRY_OFFERED_OK",)


def render_live_launcher(*, root: Path, title: str, commit: str, extra: list[str] | None = None, wait: int = 60,
                         self_test_lines: tuple[str, ...] = LIVE_SELF_TEST_LINES, platform: str | None = None,
                         runtime_path: list[str] | None = None) -> str:
    """The launcher for one frozen live root, from the one live template."""
    plan = layout(platform or sys.platform, live=True)
    return LIVE_LAUNCHER.format(title=title, commit=commit, root=root, executable=plan.executable, build=plan.build,
                                tests_only=TESTS_ONLY_OPTION, extra=list(extra or []), wait=wait,
                                self_test_lines=list(self_test_lines), runtime_path=list(runtime_path or []))


NEXT_PUSH_DOC = """
Your marks are kept between launches. To see the pull request get its next
push (only src/engine/renderer.cpp changes), close the window and run:

    python3 {root}/launch.py --next-push

    --fresh     forget the marks and start over on the first head
"""
NEXT_PUSH_CHECK = "; with the push, it\n                opens the pushed head too, on scratch data"
PREPARED_DOC = """
Each launch starts over: it opens the first head offscreen, makes the marks
the look needs there, closes it, and opens the update for you.
"""


def render_launcher(*, root: Path, title: str, commit: str, fixture: str, open_file: str | None, required: list[str], next_push: bool,
                    extra: list[str] | None = None, ready: str = "ATTENDED_FILE_SHOWN", wait: int = 60, prepared: str | None = None,
                    platform: str | None = None, runtime_path: list[str] | None = None, response: dict | None = None) -> str:
    """The launcher for one frozen root, from the one template.

    `open_file` None starts on the pull request's own opening page.
    """
    plan = layout(platform or sys.platform, live=False)
    return LAUNCHER.format(
        opens=response["opens"] if response else "on its Overview" if open_file is None else f"with {open_file} open in Review",
        response=response,
        build=plan.build,
        runtime_path=list(runtime_path or []),
        extra=list(extra or []),
        ready=ready,
        wait=wait,
        title=title,
        commit=commit,
        fixture=fixture,
        open_file=open_file,
        executable=plan.executable,
        required=required,
        next_push=next_push,
        prepared=prepared,
        next_push_doc=PREPARED_DOC if prepared else NEXT_PUSH_DOC.format(root=root) if next_push else "",
        next_push_check=NEXT_PUSH_CHECK if next_push else "",
    )


def git(*arguments: str) -> str:
    return subprocess.run(["git", "-C", str(REPOSITORY), *arguments], check=True, capture_output=True, text=True, encoding="utf-8").stdout.strip()


def fail(reason: str) -> int:
    print(f"FREEZE_FAILED:{reason}")
    return 1


def frozen_commit(requested: str, because: str | None) -> tuple[str | None, str]:
    """The commit a freeze may export, or None and why not.

    bpr-live-v002 was frozen from `abba53926` after the lane had moved on to the
    tour-stops redesign, so the owner judged a stop card that no longer
    existed. A freeze exports the checkout's own HEAD, from a clean tree, or
    says in `--not-head-because` why it does not.
    """
    commit = git("rev-parse", "--verify", f"{requested}^{{commit}}")
    head = git("rev-parse", "--verify", "HEAD^{commit}")
    if because is not None and not because.strip():
        return None, "--not-head-because needs the reason in words"
    if because:
        return commit, ""
    if commit != head:
        return None, (f"{requested} is {commit[:12]}, not this checkout's HEAD {head[:12]} "
                      f"({git('log', '-1', '--format=%s', head)}); freeze HEAD, or name why with --not-head-because")
    changed = git("status", "--porcelain", "--untracked-files=no")
    if changed:
        return None, ("this checkout has uncommitted changes to tracked files, which the export of HEAD would leave out; "
                      "commit them, or name why with --not-head-because")
    return commit, ""


def provenance(commit: str, because: str | None) -> dict[str, str]:
    """What the session content says about the build: the commit, its subject
    and date, the branch it was HEAD of, and any reason it was not."""
    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    record = {
        "commit": commit,
        "subject": git("log", "-1", "--format=%s", commit),
        "committed": git("log", "-1", "--format=%cI", commit),
        "branch": branch,
        "head_at_freeze": git("rev-parse", "HEAD"),
    }
    if because:
        record["not_head_because"] = because
    return record


def session_line(record: dict[str, str]) -> str:
    """One line for the attended session's content, naming the frozen commit."""
    line = f"Frozen from {record['commit'][:12]} \u201c{record['subject']}\u201d ({record['committed']})"
    if record["commit"] == record["head_at_freeze"]:
        return f"{line}, HEAD of {record['branch']} at freeze."
    return (f"{line}, NOT HEAD of {record['branch']} (HEAD was {record['head_at_freeze'][:12]}): "
            f"{record.get('not_head_because', '')}")


def fixture_paths(source: Path, fixture: str) -> list[str]:
    """The fixture's own tree, looked up where the build serves fixtures from."""
    found = []
    for tree in FIXTURE_TREES:
        candidate = source / tree / fixture
        if candidate.is_dir():
            found.append(f"{tree}/{fixture}")
    return found


def set_writable(root: Path, writable: bool) -> None:
    """Seals (or unseals) every file and folder under `root`. A link, or a
    Windows junction (a live home's link to the person's gh configuration),
    is neither changed nor followed: what it points at is not the root's."""
    for directory, folders, files in os.walk(root):
        for name in list(folders):
            if os.path.isjunction(Path(directory) / name):
                folders.remove(name)
        for name in [*folders, *files]:
            path = Path(directory) / name
            if path.is_symlink():
                continue
            mode = path.stat().st_mode
            os.chmod(path, mode | stat.S_IWUSR if writable else mode & ~(stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH))
    mode = root.stat().st_mode
    os.chmod(root, mode | stat.S_IWUSR if writable else mode & ~(stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH))


def tar_program() -> str:
    """The tar that extracts the export. On Windows, the system's own bsdtar:
    a Git for Windows `tar` first on PATH reads `C:` in a path as a host."""
    if sys.platform == "win32":
        return str(Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "tar.exe")
    return "tar"


def export(commit: str, parent: Path, name: str, record: dict[str, str]) -> tuple[Path, Path, bool]:
    """Creates the root, marks it as a freeze in progress, and exports `commit`
    into its `src`. Returns the root, the source and whether the export held."""
    root = Path(tempfile.mkdtemp(prefix=f"{name}.", dir=str(parent)))
    (root / PENDING).write_text(json.dumps(record, indent=1) + "\n", encoding="utf-8")
    source = root / "src"
    source.mkdir()
    print(f"FREEZING:{root} from {commit}", flush=True)
    archive = subprocess.Popen(["git", "-C", str(REPOSITORY), "archive", "--format=tar", commit], stdout=subprocess.PIPE)
    extracted = subprocess.run([tar_program(), "-x", "-C", str(source)], stdin=archive.stdout, check=False)
    archive.stdout.close()
    return root, source, archive.wait() == 0 and extracted.returncode == 0


def configure_and_build(plan: Layout, root: Path, source: Path, targets: list[str]) -> str:
    """Configures and builds `plan` in `source`; an empty string, or why not."""
    configure = [option.replace("{source}", str(source)) for option in plan.configure]
    with (root / "configure.log").open("w", encoding="utf-8") as log:
        configured = subprocess.run(["cmake", "--preset", plan.preset, "-B", plan.build, *configure],
                                    cwd=str(source), stdout=log, stderr=subprocess.STDOUT, check=False)
    if configured.returncode != 0:
        return f"configure failed; see {root / 'configure.log'}"
    with (root / "build.log").open("w", encoding="utf-8") as log:
        built = subprocess.run(["cmake", "--build", plan.build, *plan.build_options, "--target", "app_better_pull_review", *targets],
                               cwd=str(source), stdout=log, stderr=subprocess.STDOUT, check=False)
    if built.returncode != 0:
        return f"build failed; see {root / 'build.log'}"
    return ""


def runtime_path(plan: Layout, source: Path) -> list[str] | str:
    """The DLL folders a Windows launcher puts on PATH; none elsewhere."""
    return windows_runtime_path(source / plan.build) if sys.platform == "win32" else []


def overview_launches(specs: list[str]) -> dict[str, list[str]]:
    """Each additional fixture is also the filename suffix, including on Windows."""
    launches = {}
    for spec in specs:
        parts = shlex.split(spec)
        if not parts or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", parts[0]):
            raise ValueError("an additional Overview needs one fixture name followed by its arguments")
        if any(name.casefold() == parts[0].casefold() for name in launches):
            raise ValueError(f"duplicate Overview fixture {parts[0]}")
        launches[parts[0]] = parts[1:]
    return launches


def desktop_images(source: Path, plan: Layout, *, history: bool, preparation: str = "") -> dict:
    """Bind only known desktop courses to the frozen fixture agent."""
    course = "update_from_target_desktop" if history else "feedback_response_desktop"
    if preparation and preparation not in ("prompt", "versions"):
        course = {"preparation": "check_failure", "feedback": "feedback_evaluation_desktop", "reviewed": "babysat_preparation",
                  "proposal": "feedback_evaluation_desktop", "result": "feedback_result_desktop",
                  "source": "author_source_desktop", "implement": "feedback_implement_desktop"}[preparation]
    suffix = "Release/" if plan.build == WINDOWS_BUILD else ""
    extension = ".exe" if suffix else ""
    program = f"{plan.build}/tests/end_to_end/{suffix}{course}_public_path{extension}"
    if preparation == "prompt":
        program = f"{plan.build}/tests/adapters_qt/{suffix}agent_configuration_dialogs{extension}"
    if preparation == "versions":
        program = f"{plan.build}/tests/adapters_qt/{suffix}prompts_page{extension}"
    agent = f"{plan.build}/src/app/{suffix}bpr_fixture_agent{extension}"
    git_path = shutil.which("git")
    if not git_path:
        raise ValueError("the desktop course requires Git")
    images = {}
    required = [program, agent]
    if preparation == "prompt":
        required.append("tests/fixtures/agent-configuration/prompt-check.bprsettings")
    for name in required:
        path = source / name
        if not path.is_file() or path.is_symlink() or not path.resolve().is_relative_to(source.resolve()):
            raise ValueError(f"missing frozen desktop image: {name}")
        images[name] = hashlib.sha256(path.read_bytes()).hexdigest()
    if preparation == "versions":
        return {"program": program, "agent": agent, "git": str(Path(git_path).absolute()), "images": images,
                "argument": "--prompt-versions", "opens": "on an edited prompt with a newer built-in version"}
    if preparation == "prompt":
        return {"program": program, "agent": agent, "git": str(Path(git_path).absolute()), "images": images,
                "argument": "--prompt-check", "opens": "on the import preview with two changes and five refusals"}
    if preparation == "source":
        # [[BPR-2674]], [[BPR-2677]]. Author on a changed file, with the
        # notice over its diff when it is not current. The course starts no
        # agent.
        return {"program": program, "agent": agent, "git": str(Path(git_path).absolute()), "images": images,
                "argument": "--look", "opens": "in Author on a changed file, with the notice over its diff when it is not current"}
    return {"program": program, "agent": agent, "git": str(Path(git_path).absolute()), "images": images,
            "argument": "--attended-preparation" if preparation in ("preparation", "feedback", "reviewed") else "--attended-history" if history else "--attended-response",
            "opens": "on the reviewed pull request" if preparation == "reviewed" else "on the prepared answer" if preparation == "preparation" else "on the branch history report" if history else "in Author on Feedback"}


def freeze(options: argparse.Namespace) -> int:
    if options.live:
        if options.fixture or options.open_file or options.open_pull_request or options.next_push or options.require \
                or options.generate or options.ready or options.also_overview or options.also_feedback_response or options.also_branch_history or options.also_author_source or options.also_feedback_implement or options.also_prepared_answers or options.also_prompt_check or options.also_prompt_versions:
            return fail("--live freezes no fixture: it takes no --fixture, --open-file, --open-pull-request, "
                        "--next-push, --require, --generate, --also-overview, --also-feedback-response, --also-branch-history, --also-author-source, --also-feedback-implement, --also-prepared-answers, --also-prompt-check, --also-prompt-versions or --ready")
        return freeze_live(options)
    if not options.fixture or not (options.open_file or options.open_pull_request):
        return fail("a fixture look needs --fixture and one of --open-file or --open-pull-request")
    if options.open_pull_request:
        # A course that goes on from the opened pull request (BPR-2106's
        # Address feedback look ends on ATTENDED_ADDRESS_FEEDBACK_REOPENED)
        # names its own last line with --ready.
        if options.next_push or (options.ready is not None and not options.ready.startswith("ATTENDED_")):
            return fail("--open-pull-request waits for ATTENDED_PULL_REQUEST_OPENED or an ATTENDED_ --ready line, "
                        "and has no next push")
        options.ready = options.ready or OPENED
    elif options.ready is None:
        options.ready = "ATTENDED_FILE_SHOWN"
    if options.prepared and not (options.next_push and options.open_file):
        return fail("--prepared opens the first head to make its marks, then the next push: it needs --next-push and --open-file")
    if not 1 <= options.jobs <= 8:
        return fail("--jobs is between 1 and 8")
    try:
        overviews = overview_launches(options.also_overview)
    except ValueError as error:
        return fail(str(error))
    commit, refusal = frozen_commit(options.commit, options.not_head_because)
    if commit is None:
        return fail(refusal)
    record = provenance(commit, options.not_head_because)
    root, source, exported = export(commit, Path(options.parent).expanduser().resolve(), options.name, record)
    if not exported:
        return fail(f"git archive of {commit} did not extract into {source}")

    # A fixture a build serves is committed. One that a script generates is
    # generated here, inside the root, at the path the binary was compiled
    # to read, before anything checks for it.
    for command in options.generate:
        with (root / "generate.log").open("a", encoding="utf-8") as log:
            log.write(f"$ {command}\n")
            log.flush()
            generated = subprocess.run(command, shell=True, cwd=str(source), stdout=log, stderr=subprocess.STDOUT, check=False)
        if generated.returncode != 0:
            return fail(f"generating fixtures with {command!r} failed; see {root / 'generate.log'}")
    fixtures = fixture_paths(source, options.fixture)
    if not fixtures:
        return fail(f"{options.fixture} has no fixture tree under {', '.join(FIXTURE_TREES)} in {commit}")
    for name in overviews:
        paths = fixture_paths(source, name)
        if not paths:
            return fail(f"{name} has no fixture tree in {commit}")
        fixtures.extend(paths)
    required = ["tests/fixtures", *fixtures, *options.require]
    for relative in ["tests/fixtures", *fixtures]:
        if not (source / relative).exists():
            return fail(f"{relative} is not in the export of {commit}")

    plan = layout(sys.platform, live=False, jobs=options.jobs)
    targets = list(options.target)
    if options.also_prompt_versions:
        targets.extend(["test_prompts_page", "bpr_fixture_agent"])
    if options.also_prompt_check:
        targets.extend(["test_agent_configuration_dialogs", "bpr_fixture_agent"])
    if options.also_feedback_response:
        targets.extend(["test_feedback_response_desktop_public_path", "test_feedback_evaluation_desktop_public_path", "test_feedback_result_desktop_public_path"])
    if options.also_prepared_answers:
        if plan.build == WINDOWS_BUILD:
            return fail("the prepared answer courses run on macOS and Linux")
        targets.extend(["test_check_failure_public_path", "test_feedback_evaluation_desktop_public_path", "test_babysat_preparation_public_path"])
    if options.also_branch_history:
        if plan.build == WINDOWS_BUILD:
            return fail("the branch history course runs the fixture agent's Git on macOS and Linux")
        targets.append("test_update_from_target_desktop_public_path")
    if options.also_author_source:
        targets.append("test_author_source_desktop_public_path")
    if options.also_feedback_implement:
        # [[BPR-2683]]. The Feedback report's Implement, with the fixture agent.
        targets.extend(["test_feedback_implement_desktop_public_path", "bpr_fixture_agent"])
    failure = configure_and_build(plan, root, source, targets)
    if failure:
        return fail(failure)
    for relative in required:
        if not (source / relative).exists():
            return fail(f"{relative} is missing after the build")
    executable = source / plan.executable
    if not executable.is_file():
        return fail(f"{plan.executable} is missing after the build")
    folders = runtime_path(plan, source)
    if isinstance(folders, str):
        return fail(folders)

    launcher = root / "launch.py"
    launcher.write_text(render_launcher(root=root, title=options.title, commit=session_line(record), fixture=options.fixture,
                                        open_file=options.open_file, required=required, next_push=options.next_push,
                                        extra=options.argument, ready=options.ready, wait=options.wait, prepared=options.prepared,
                                        runtime_path=folders), encoding="utf-8")
    launcher.chmod(0o755)
    additional = {}
    for name, arguments in overviews.items():
        path = root / f"launch-{name}.py"
        path.write_text(render_launcher(root=root, title=name, commit=session_line(record), fixture=name,
                                        open_file=None, required=required, next_push=False, extra=arguments,
                                        ready=OPENED, wait=options.wait, runtime_path=folders), encoding="utf-8")
        path.chmod(0o755)
        additional[name] = path
    courses = {}
    for key, enabled, steps in (
        ("response", options.also_feedback_response, ("plan", "published", "refused", "replies", "raised-proposal", "raised-result", "behind", "no-change")),
        ("proposal", options.also_feedback_response, ("iterated",)),
        ("result", options.also_feedback_response, ("iterated",)),
        ("history", options.also_branch_history, ("merge_target", "squash", "rebase", "grant", "changes")),
        ("source", options.also_author_source, ("current", "behind", "github-ahead")),
        ("implement", options.also_feedback_implement, ("answer", "answered", "undecided")),
        ("prompt", options.also_prompt_check, ("check",)),
        ("versions", options.also_prompt_versions, ("flow", "labels")),
        ("preparation", options.also_prepared_answers, ("check",)),
        ("feedback", options.also_prepared_answers, ("items",)),
        ("reviewed", options.also_prepared_answers, ("report", "thread")),
    ):
        if not enabled:
            continue
        try:
            courses[key] = desktop_images(source, plan, history=key == "history",
                                          preparation=key if key in ("versions", "prompt", "preparation", "feedback", "reviewed", "proposal", "result", "source", "implement") else "")
        except ValueError as error:
            return fail(str(error))
        for step in steps:
            name = f"{key}-{step}"
            if name in additional:
                return fail(f"duplicate launcher name: {name}")
            path = root / f"launch-{name}.py"
            path.write_text(render_launcher(root=root, title=name, commit=session_line(record), fixture="parser",
                                            open_file=None, required=required, next_push=False,
                                            ready=f"ATTENDED_{key.upper()}_{step}", wait=options.wait,
                                            runtime_path=folders, response={**courses[key], "step": step}), encoding="utf-8")
            path.chmod(0o755)
            additional[name] = path
    digest = hashlib.sha256(executable.read_bytes()).hexdigest()
    (root / MARKER).write_text(json.dumps({
        **record, "fixture": options.fixture, "open_file": options.open_file,
        "required": required, "next_push": options.next_push, "executable_sha256": digest,
        "additional_overviews": overviews, "feedback_response": courses.get("response"),
        "branch_history": courses.get("history"), "author_source": courses.get("source"),
        "feedback_implement": courses.get("implement"),
        "feedback_proposal": courses.get("proposal"), "feedback_result": courses.get("result"),
        "prompt_check": courses.get("prompt"), "prompt_versions": courses.get("versions"),
        "prepared_check": courses.get("preparation"),
        "prepared_feedback": courses.get("feedback"), "prepared_reviewed": courses.get("reviewed"),
    }, indent=1) + "\n", encoding="utf-8")
    (root / PENDING).unlink()

    # The freeze-time check: the launcher's own preflight and its own launch.
    for path in (launcher, *additional.values()):
        checked = run_check(path)
        print(checked.stdout, end="")
        # [[BPR-2239]]. Keep the check's own errors.
        for line in checked.stderr.splitlines():
            print(f"CHECK_STDERR| {line}")
        if checked.returncode != 0:
            return fail(f"{path.name} failed its own check; the root is kept at {root}")
    # Nothing in the source or build may change after the check.
    set_writable(source, False)
    report(record, digest, root, launcher)
    for name, path in additional.items():
        kind = "OVERVIEW_LAUNCH" if name in overviews else name.split("-", 1)[0].upper() + "_LAUNCH"
        print(f"{kind}:{name}:{launch_command(path)}")
    return 0


def run_check(launcher: Path) -> subprocess.CompletedProcess[str]:
    """Runs the launcher's own `--check`. Its output (the session line's
    quotes, the fixture agent's footer) is UTF-8 on every platform: a
    Windows pipe would otherwise carry the locale's code page."""
    environment = dict(os.environ, PYTHONIOENCODING="utf-8")
    return subprocess.run([sys.executable, str(launcher), "--check"], check=False, capture_output=True, text=True, encoding="utf-8",
                          errors="replace", env=environment)


def launch_command(launcher: Path, platform: str | None = None, interpreter: str | None = None) -> str:
    """The command the owner runs. On Windows `python3` may be the Store's
    stand-in, so it names the interpreter that froze the build, in the form
    PowerShell runs."""
    if (platform or sys.platform) == "win32":
        return f'& "{interpreter or sys.executable}" "{launcher}"'
    return f"python3 {launcher}"


def report(record: dict[str, str], digest: str, root: Path, launcher: Path) -> None:
    print(f"FROZEN_COMMIT:{record['commit']}")
    print(f"SESSION_LINE:{session_line(record)}")
    print(f"EXECUTABLE_SHA256:{digest}")
    print(f"FROZEN_ROOT:{root}")
    print(f"LAUNCH:{launch_command(launcher)}")


def freeze_live(options: argparse.Namespace) -> int:
    if not 1 <= options.jobs <= 8:
        return fail("--jobs is between 1 and 8")
    commit, refusal = frozen_commit(options.commit, options.not_head_because)
    if commit is None:
        return fail(refusal)
    record = provenance(commit, options.not_head_because)
    root, source, exported = export(commit, Path(options.parent).expanduser().resolve(), options.name, record)
    if not exported:
        return fail(f"git archive of {commit} did not extract")
    plan = layout(sys.platform, live=True, jobs=options.jobs)
    failure = configure_and_build(plan, root, source, options.target)
    if failure:
        return fail(failure)
    executable = source / plan.executable
    if not executable.is_file():
        return fail(f"{plan.executable} is missing after the build")
    folders = runtime_path(plan, source)
    if isinstance(folders, str):
        return fail(folders)
    launcher = root / "launch.py"
    launcher.write_text(render_live_launcher(root=root, title=options.title, commit=session_line(record), extra=options.argument,
                                             wait=options.wait, runtime_path=folders), encoding="utf-8")
    launcher.chmod(0o755)
    digest = hashlib.sha256(executable.read_bytes()).hexdigest()
    (root / MARKER).write_text(json.dumps({**record, "live": True, "executable_sha256": digest}, indent=1) + "\n", encoding="utf-8")
    (root / PENDING).unlink()
    # Sealed before the check, so the check starts what the owner will: the
    # build is fixed and the application can write nothing into it (a launch
    # before the seal left an update control folder there that the seal then
    # made unusable). The home the owner signs in to stays writable.
    set_writable(source, False)
    checked = run_check(launcher)
    print(checked.stdout, end="")
    for line in checked.stderr.splitlines():
        print(f"CHECK_STDERR| {line}")
    if checked.returncode != 0:
        return fail(f"the launcher's own check failed; the root is kept at {root}")
    report(record, digest, root, launcher)
    return 0


# What a freeze puts in its root, and nothing else: the export, its logs, the
# launcher and its marker, the live home, the fixture look's review data and
# a kept check's scratch (`check.*`).
ROOT_ENTRIES = frozenset({"src", "configure.log", "build.log", "generate.log", "launch.py", "launch.log", "prepare.log", "home",
                          "review-data", MARKER, PENDING})


def freeze_root(root: Path) -> str:
    """How `root` is a root this script froze, or an empty string.

    A finished freeze carries its marker; one in progress, or one that failed
    partway, its pending marker. A root that failed before the pending marker
    existed (bpr-2603-live-commit-push.77si51ls, whose Windows configure could
    not run the jobserver wrapper) is recognized by its shape: a
    `NAME.XXXXXXXX` folder holding only what a freeze writes, with this
    script's own export in `src`.
    """
    if not root.is_dir() or root.is_symlink():
        return ""
    if (root / MARKER).is_file():
        return "frozen"
    if (root / PENDING).is_file():
        return "unfinished"
    launcher = root / "launch.py"
    if launcher.is_file() and "Made by scripts/freeze_attended_build.py" in launcher.read_text(errors="replace"):
        return "frozen"
    name, _, suffix = root.name.rpartition(".")
    entries = {entry.name for entry in root.iterdir()}
    if (name and len(suffix) == 8 and "src" in entries
            and all(entry in ROOT_ENTRIES or entry.startswith("check.") for entry in entries)
            and (root / "src" / "scripts" / "freeze_attended_build.py").is_file()):
        return "unfinished, from before the pending marker"
    return ""


def unlink_junctions(root: Path) -> None:
    """Removes every Windows junction under `root` as a link before anything
    is deleted: the gh configuration a live home links to is the person's."""
    for directory, folders, _ in os.walk(root):
        for name in list(folders):
            path = Path(directory) / name
            if os.path.isjunction(path):
                folders.remove(name)
                os.rmdir(path)


def remove(root_text: str) -> int:
    root = Path(root_text).expanduser().absolute()
    kind = freeze_root(root)
    if not kind:
        print(f"REMOVE_REFUSED:{root} is not a frozen attended build")
        return 1
    unlink_junctions(root)
    set_writable(root, True)
    shutil.rmtree(root)
    print(f"REMOVED:{root} ({kind})")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    frozen = commands.add_parser("freeze")
    frozen.add_argument("--name", required=True)
    frozen.add_argument("--live", action="store_true",
                        help="a tests-off build that reaches live GitHub, with its own profile home in the root")
    frozen.add_argument("--fixture")
    frozen.add_argument("--also-prompt-versions", action="store_true",
                        help="open older edits of a flow and a blank Comment labels Feature")
    frozen.add_argument("--also-prompt-check", action="store_true",
                        help="open the mixed file in the Profile Settings import preview")
    frozen.add_argument("--also-prepared-answers", action="store_true",
                        help="build and check the prepared check and Feedback looks with the fixture agent")
    frozen.add_argument("--also-branch-history", action="store_true",
                        help="build and check the three branch history reports on disposable local repositories")
    frozen.add_argument("--also-author-source", action="store_true",
                        help="build and check Author's diff and its notice: current (no notice), behind its branch, and GitHub ahead")
    frozen.add_argument("--also-feedback-implement", action="store_true",
                        help="build and check the Feedback report's Implement: an answer's box, every item answered and decided, and nothing decided")
    frozen.add_argument("--also-feedback-response", action="store_true",
                        help="build and check the proposal, result, raised decisions, replies and publication against local Git")
    frozen.add_argument("--also-overview", action="append", default=[], metavar="FIXTURE [ARG ...]",
                        help="check and keep a separate launcher for this fixture on the same tests-on build")
    opening = frozen.add_mutually_exclusive_group()
    opening.add_argument("--open-file", help="the fixture file the look opens in Review")
    opening.add_argument("--open-pull-request", action="store_true",
                         help="open the pull request on its own opening page (its Overview), no file")
    frozen.add_argument("--commit", default="HEAD",
                        help="the commit to freeze; anything but this checkout's clean HEAD needs --not-head-because")
    frozen.add_argument("--not-head-because", default=None, metavar="REASON",
                        help="freeze a commit that is not this checkout's clean HEAD, for the reason given "
                             "(recorded in the root and the session line)")
    frozen.add_argument("--title", default="")
    frozen.add_argument("--next-push", action="store_true")
    frozen.add_argument("--prepared", default=None, metavar="LINE",
                        help="with --next-push: every launch first opens the first head offscreen until LINE (its marks "
                             "made), then opens the next push for the person")
    frozen.add_argument("--require", action="append", default=[])
    frozen.add_argument("--parent", default="~")
    frozen.add_argument("--argument", action="append", default=[],
                        help="a further application argument; {build} is the build tree")
    frozen.add_argument("--target", action="append", default=[], help="a further build target the launch needs")
    frozen.add_argument("--generate", action="append", default=[],
                        help="a shell command, run in src before the build, that writes a generated fixture")
    frozen.add_argument("--ready", default=None,
                        help="the line that says the look is ready (ATTENDED_FILE_SHOWN, or with --open-pull-request "
                             "ATTENDED_PULL_REQUEST_OPENED unless another ATTENDED_ line is named)")
    frozen.add_argument("--wait", type=int, default=60, help="seconds to wait for it")
    frozen.add_argument("--jobs", type=int, default=WINDOWS_JOBS,
                        help="Windows: MSBuild projects built at once (1 to 8); elsewhere eight jobs, or the build-jobserver pool")
    removed = commands.add_parser("remove")
    removed.add_argument("root")
    options = parser.parse_args()
    # The session line quotes a commit subject; a Windows code page may not
    # hold every character of it.
    sys.stdout.reconfigure(errors="replace")
    if options.command == "freeze":
        return freeze(options)
    return remove(options.root)


if __name__ == "__main__":
    sys.exit(main())
