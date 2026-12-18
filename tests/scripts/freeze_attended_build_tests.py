#!/usr/bin/env python3
"""Checks the frozen attended build's launcher, without building anything.

BPR-1331 and BPR-1339's v001 launchers checked a fixture path no commit ever
had, and the owner saw `FIXTURES_MISSING` instead of the build. The launcher is
now written from one template and its `--check` runs at freeze time. These
cases render that template into a scratch root around a stand-in executable
that prints what the application prints, and run it.
"""

from __future__ import annotations

import os
import stat
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts import freeze_attended_build as freeze  # noqa: E402
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

FAILURES: list[str] = []

# Prints the head the phase serves, then the shown line, and stays open like
# the application until the launcher closes it.
STAND_IN = """#!/bin/sh
head=1111111111111111111111111111111111111111
for argument in "$@"; do
  if [ "$argument" = reuse ]; then head=2222222222222222222222222222222222222222; fi
done
echo "ATTENDED_HEAD:$head"
echo "ATTENDED_FILE_SHOWN:src/engine/renderer.cpp"
# [[BPR-2239]]. At the next push (`1`) every ask is answered; on a file with no
# push (`file`) What changed since my review is not offered and is skipped.
if [ "$BPR_ATTENDED_FIXTURE_AGENT_CHECK" = 1 ]; then echo "ATTENDED_FIXTURE_AGENT_ANSWERED:Fixture agent:footer=Fixture agent · Default model:asks=9:skipped=:report=1:menus=5"; fi
if [ "$BPR_ATTENDED_FIXTURE_AGENT_CHECK" = file ]; then echo "ATTENDED_FIXTURE_AGENT_ANSWERED:Fixture agent:footer=Fixture agent · Default model:asks=8:skipped=review bar: What changed since my review:report=1:menus=5"; fi
exec sleep 30
"""

# [[BPR-2239]]. The first start reports readiness only after its helper
# enters its own session. The helper writes `first-done` two seconds after
# the first start exits. The next push refuses to start before that write.
LINGERING_STAND_IN = """#!/bin/sh
data=
phase=
previous=
for argument in "$@"; do
  if [ "$previous" = --epoch-fixture-root ]; then data="$argument"; fi
  if [ "$previous" = --epoch-fixture-phase ]; then phase="$argument"; fi
  previous="$argument"
done
if [ "$phase" = reuse ]; then
  if [ ! -f "$data/first-done" ]; then echo "ATTENDED_FILE_FAILED:raced the first start's helper"; exec sleep 30; fi
  echo "ATTENDED_HEAD:2222222222222222222222222222222222222222"
else
  mkdir -p "$data"
  python3 -c '
import os
import sys
import time
from pathlib import Path

data = Path(sys.argv[1])
parent = int(sys.argv[2])
os.setsid()
(data / "first-ready").touch()
while os.getppid() == parent:
    time.sleep(0.05)
time.sleep(2)
(data / "first-done").touch()
' "$data" "$$" &
  helper=$!
  while [ ! -f "$data/first-ready" ]; do
    if ! kill -0 "$helper" 2>/dev/null; then
      echo "ATTENDED_FILE_FAILED:the first start's helper exited before it was ready"
      exit 1
    fi
    sleep 0.05
  done
  echo "ATTENDED_HEAD:1111111111111111111111111111111111111111"
fi
echo "ATTENDED_FILE_SHOWN:src/engine/renderer.cpp"
if [ -n "$BPR_ATTENDED_FIXTURE_AGENT_CHECK" ]; then echo "ATTENDED_FIXTURE_AGENT_ANSWERED:Fixture agent:footer=Fixture agent · Default model:asks=9:skipped=:report=1:menus=5"; fi
exec sleep 30
"""


def expect(condition: bool, message: str) -> None:
    if not condition:
        FAILURES.append(message)


# Answers only when it was handed the helper in its own build tree.
WORKSHOP_STAND_IN = """#!/bin/sh
for argument in "$@"; do
  case "$argument" in
    */src/build/app-release-tests/helper) echo "ATTENDED_FILE_SHOWN:x"; echo "ATTENDED_WORKSHOP_SHOWN"; exec sleep 30 ;;
  esac
done
echo "ATTENDED_WORKSHOP_FAILED"
exec sleep 30
"""


# Opens the pull request only when asked for it and for no file, as the
# application refuses the two together.
OVERVIEW_STAND_IN = """#!/bin/sh
opened=no
for argument in "$@"; do
  case "$argument" in
    --attended-open-file) echo "ATTENDED_LAUNCH_CONFIGURATION_FAILED"; exit 1 ;;
    --attended-open-pull-request) opened=yes ;;
  esac
done
if [ "$opened" = yes ]; then echo "ATTENDED_PULL_REQUEST_OPENED"; else echo "ATTENDED_FILE_FAILED:none"; fi
exec sleep 30
"""


def frozen_root(directory: Path, name: str, *, required: list[str], next_push: bool, stand_in: str = STAND_IN,
                extra: list[str] | None = None, ready: str = "ATTENDED_FILE_SHOWN",
                open_file: str | None = "src/engine/renderer.cpp", fixture_agent: bool = True) -> Path:
    root = directory / name
    executable = root / "src" / freeze.layout(sys.platform, live=False).executable
    executable.parent.mkdir(parents=True)
    # [[BPR-2177]]. The build's fixture agent, which the executable names.
    executable.write_text(stand_in + ("# names /fixture-agent\n" if fixture_agent else ""))
    executable.chmod(executable.stat().st_mode | stat.S_IXUSR)
    agents = root / "src" / freeze.BUILD / "fixture-agent"
    agents.mkdir(parents=True)
    for name in ("claude", "codex", "agy"):
        (agents / name).write_text("#!/bin/sh\nexit 0\n")
    (root / "src/tests/fixtures/github/contracts/v1/conventional-comments-v1").mkdir(parents=True)
    (root / "launch.py").write_text(freeze.render_launcher(
        root=root, title="test", commit="0" * 40, fixture="conventional-comments-v1",
        open_file=open_file, required=required, next_push=next_push, extra=extra, ready=ready))
    return root


# A tests-off application: its self-test says the CLI entry was offered;
# otherwise it makes its data where the macOS standard paths put it (under
# CFFIXED_USER_HOME when set) and records the HOME it was given. Like the
# application, it keeps an update control folder beside its bundle where it
# may write one, and refuses to start on one it can no longer write
# (bpr-live-v001). Each start's home is appended to BPR_STAND_IN_HOMES.
LIVE_STAND_IN = """#!/bin/sh
bundle_folder="$(cd "$(dirname "$0")/../../.." && pwd)"
control="$bundle_folder/.bpr-update-0"
if [ -d "$control" ] && [ ! -w "$control" ]; then echo STARTUP_FAILED; exit 1; fi
if [ -w "$bundle_folder" ]; then mkdir -p "$control"; fi
for argument in "$@"; do
  if [ "$argument" = --self-test ]; then echo CLI_ENTRY_OFFERED_OK; exit 0; fi
done
home="${CFFIXED_USER_HOME:-$HOME}"
if [ -n "$BPR_STAND_IN_HOMES" ]; then echo "$home" >> "$BPR_STAND_IN_HOMES"; fi
mkdir -p "$home/Library/Application Support/BetterPullReview"
echo "$HOME" > "$home/home-was"
exec sleep 30
"""


def live_root(directory: Path, name: str, stand_in: str = LIVE_STAND_IN, sealed: bool = True) -> Path:
    root = directory / name
    executable = root / "src" / freeze.LIVE_EXECUTABLE
    executable.parent.mkdir(parents=True)
    executable.write_text(stand_in)
    executable.chmod(executable.stat().st_mode | stat.S_IXUSR)
    (root / "launch.py").write_text(freeze.render_live_launcher(root=root, title="test", commit="0" * 40, wait=15))
    if sealed:
        freeze.set_writable(root / "src", False)
    return root


def launch(root: Path, *arguments: str, homes: Path | None = None) -> subprocess.CompletedProcess[str]:
    environment = {key: value for key, value in os.environ.items() if key not in ("QT_QPA_PLATFORM", "BPR_STAND_IN_HOMES")}
    if homes is not None:
        environment["BPR_STAND_IN_HOMES"] = str(homes)
    return subprocess.run([sys.executable, str(root / "launch.py"), *arguments], capture_output=True, text=True,
                          check=False, timeout=120, env=environment)


WINDOWS_ROOT = Path("C:\\Users\\mikem\\bpr-x.abcdefgh")


def windows_and_remove(script: str) -> None:
    """A Windows freeze, and `remove` of a root that failed partway.

    `freeze --live` on Windows configured `app-release` with the jobserver
    wrapper as its make program; Windows cannot run a `.py` there ("inappropriate
    file type or format") and configure failed with no compiler set, leaving
    a root `remove` refused as "not a frozen attended build".
    """
    for live in (False, True):
        plan = freeze.layout("win32", live=live)
        expect(plan.preset == "windows-qualification-release" and not any("jobserver" in option for option in plan.configure)
               and plan.build_options == ("--config", "Release", "--parallel", "4")
               and plan.executable == f"{plan.build}/src/app/Release/better_pull_review.exe"
               and ("-DBUILD_TESTING=OFF" if live else "-DBUILD_TESTING=ON") in plan.configure,
               f"a Windows freeze builds the Visual Studio Release tree at four projects, without the wrapper ({live}): {plan!r}")
        mac = freeze.layout("darwin", live=live)
        expect(mac.preset == "app-release" and any(option.endswith("/scripts/jobserver_ninja.py") for option in mac.configure)
               and mac.executable == (freeze.LIVE_EXECUTABLE if live else freeze.EXECUTABLE) and mac.build_options == (),
               f"a macOS freeze is unchanged: app-release through the jobserver ({live}): {mac!r}")
    linux = freeze.layout("linux", live=False)
    expect(linux.executable == "build/app-release-tests/src/app/better_pull_review"
           and "-DBUILD_TESTING=ON" in linux.configure
           and any(option.endswith("/scripts/jobserver_ninja.py") for option in linux.configure),
           f"the Linux fixture launcher needs the native executable in the tests-on tree: {linux!r}")
    expect(freeze.layout("win32", live=True).build != freeze.layout("win32", live=False).build,
           "a Windows live tree and a tests-on tree are apart")
    expect("-DCMAKE_TEST_BUILD_DEPENDS=OFF" in freeze.layout("win32", live=True).configure,
           "a Windows live freeze is configured as app-release is: no test dependencies")

    live_text = freeze.render_live_launcher(root=WINDOWS_ROOT, title="t", commit="c", platform="win32", runtime_path=["C:/qt/bin", "C:/x"])
    expect("'build/live/src/app/Release/better_pull_review.exe'" in live_text and "RUNTIME_PATH = ['C:/qt/bin', 'C:/x']" in live_text
           and 'environment["USERPROFILE"]' in live_text and "taskkill" in live_text and "mklink" in live_text,
           "the Windows live launcher starts the Release image with its DLL folders, on the root's own profile")
    tests_text = freeze.render_launcher(root=WINDOWS_ROOT, title="t", commit="c", fixture="f", open_file="a", required=[],
                                        next_push=True, platform="win32", runtime_path=["C:/qt/bin"])
    expect("'build/tests/src/app/Release/better_pull_review.exe'" in tests_text and "RUNTIME_PATH = ['C:/qt/bin']" in tests_text
           and '.cmd").write_text' in tests_text, "the Windows tests-on launcher starts its image and stands in `.cmd` agents")
    # The first Windows launcher named its root in its docstring, and
    # `C:\Users` there is a broken \U escape: the check died in a SyntaxError.
    for text in (live_text, tests_text):
        try:
            compile(text, "launch.py", "exec")
        except SyntaxError as error:
            expect(False, f"a launcher rendered for a Windows root compiles: {error}")
    expect(freeze.launch_command(Path("C:/r/launch.py"), "win32", "C:/Python/python.exe") == '& "C:/Python/python.exe" "C:/r/launch.py"'
           and freeze.launch_command(Path("/r/launch.py"), "darwin") == "python3 /r/launch.py",
           "the launch line names the interpreter on Windows and python3 elsewhere")

    with contained_temporary_directory() as scratch:
        directory = Path(scratch)
        build = directory / "build"
        (build / "Release").mkdir(parents=True)
        qt = directory / "qt"
        (qt / "lib/cmake/Qt6").mkdir(parents=True)
        (qt / "bin").mkdir()
        (build / "CMakeCache.txt").write_text(f"Qt6_DIR:PATH={qt}/lib/cmake/Qt6\n")
        expect("no Qt6Core.dll" in freeze.windows_runtime_path(build), "a Qt with no DLL is named")
        (qt / "bin/Qt6Core.dll").write_text("")
        expect("bpr_xdiff.dll" in freeze.windows_runtime_path(build), "an xdiff that was not built is named")
        (build / "Release/bpr_xdiff.dll").write_text("")
        found = freeze.windows_runtime_path(build)
        expect(found == [str((qt / "bin").resolve()), str((build / "Release").resolve())],
               f"the Windows DLL folders are Qt's and xdiff's: {found!r}")

        def removed(path: Path) -> subprocess.CompletedProcess[str]:
            return subprocess.run([sys.executable, script, "remove", str(path)], capture_output=True, text=True, check=False, timeout=60)

        def exported(root: Path) -> Path:
            (root / "src/scripts").mkdir(parents=True)
            (root / "src/scripts/freeze_attended_build.py").write_text("")
            return root

        # The shape of C:\Users\mikem\bpr-2603-live-commit-push.77si51ls.
        early = exported(directory / "bpr-2603-live-commit-push.77si51ls")
        (early / "configure.log").write_text("CMake Error: CMAKE_C_COMPILER not set, after EnableLanguage\n")
        result = removed(early)
        expect(result.returncode == 0 and "REMOVED:" in result.stdout and not early.exists(),
               f"a root that failed in configure, before the pending marker, is removed: {result.stdout!r}")
        pending = exported(directory / "bpr-x.abcdefgh")
        (pending / freeze.PENDING).write_text("{}\n")
        (pending / "build.log").write_text("")
        freeze.set_writable(pending / "src", False)
        result = removed(pending)
        expect(result.returncode == 0 and "(unfinished)" in result.stdout and not pending.exists(),
               f"a root with the pending marker is removed, sealed or not: {result.stdout!r}")
        finished = directory / "bpr-y.abcdefgh"
        finished.mkdir()
        (finished / freeze.MARKER).write_text("{}\n")
        result = removed(finished)
        expect(result.returncode == 0 and "(frozen)" in result.stdout and not finished.exists(), f"a frozen root is removed: {result.stdout!r}")
        refusals = {
            "a folder with something a freeze never writes": exported(directory / "bpr-z.abcdefgh"),
            "a folder whose src is not this script's export": directory / "bpr-w.abcdefgh",
            "a folder not named as a freeze names its root": exported(directory / "checkout"),
        }
        (refusals["a folder with something a freeze never writes"] / "notes.txt").write_text("mine")
        (refusals["a folder whose src is not this script's export"] / "src").mkdir(parents=True)
        (refusals["a folder whose src is not this script's export"] / "configure.log").write_text("")
        refusals["a folder that does not exist"] = directory / "absent.abcdefgh"
        for label, path in refusals.items():
            result = removed(path)
            expect(result.returncode == 1 and "REMOVE_REFUSED:" in result.stdout and (path.exists() or label.endswith("not exist")),
                   f"remove refuses {label}: {result.stdout!r}")

    for live_flag in ([], ["--live"]):
        look = [] if live_flag else ["--fixture", "conventional-comments-v1", "--open-file", "README.md"]
        wide = subprocess.run([sys.executable, script, "freeze", *live_flag, "--name", "x", *look, "--jobs", "9"],
                              capture_output=True, text=True, check=False, timeout=60)
        expect(wide.returncode == 1 and "FREEZE_FAILED:--jobs is between 1 and 8" in wide.stdout and "FREEZING:" not in wide.stdout,
               f"a freeze wider than eight jobs is refused before any export ({live_flag}): {wide.stdout!r}")


def main() -> int:
    repository = freeze.REPOSITORY
    expect(freeze.fixture_paths(repository, "conventional-comments-v1") == ["tests/fixtures/github/contracts/v1/conventional-comments-v1"],
           "conventional-comments-v1's fixture tree is its contract directory")
    expect(not (repository / "tests/fixtures/github/pull-requests/conventional-comments-v1").exists(),
           "the path the v001 launchers checked does not exist, so a check of it can only fail")
    expect(freeze.fixture_paths(repository, "no-such-fixture-v1") == [], "an unknown fixture has no tree")

    expect(freeze.overview_launches(["github-com --reviewer-request-probe", "check-failure-v1"])
           == {"github-com": ["--reviewer-request-probe"], "check-failure-v1": []},
           "the extra arguments belong to just one launch")
    for bad in ([""], ["../other"], ["--flag"], ["github-com", "GitHub-com"], ["name 'unclosed"]):
        try:
            freeze.overview_launches(bad)
        except ValueError:
            continue
        expect(False, f"unsafe, duplicate or malformed launch name was accepted: {bad}")

    with contained_temporary_directory() as scratch:
        directory = Path(scratch)
        wrong = frozen_root(directory, "wrong", required=["tests/fixtures/github/pull-requests/conventional-comments-v1"], next_push=False)
        checked = launch(wrong, "--check")
        expect(checked.returncode == 1 and "FIXTURES_MISSING:" in checked.stdout,
               f"a launcher checking a missing fixture path fails its own check: {checked.stdout!r}")

        # [[BPR-2177]]. A tests-on image that does not name the fixture agent,
        # or one that starts a `claude` from PATH, fails its own check.
        unnamed = frozen_root(directory, "unnamed", required=[], next_push=False, fixture_agent=False)
        checked = launch(unnamed, "--check")
        expect(checked.returncode == 1 and "FIXTURE_AGENT_UNNAMED" in checked.stdout, f"an image without the fixture agent fails its check: {checked.stdout!r}")
        reaching = frozen_root(directory, "reaching", required=[], next_push=False, stand_in=STAND_IN.replace('echo "ATTENDED_HEAD', 'claude --version >/dev/null 2>&1\necho "ATTENDED_HEAD'))
        checked = launch(reaching, "--check")
        expect(checked.returncode == 1 and "REAL_AGENT_STARTED" in checked.stdout, f"an image that starts a real agent fails its check: {checked.stdout!r}")
        # [[BPR-2423]], RFC-BPR-0131 AC08. So does one that starts a real
        # Antigravity CLI found on PATH, and one whose build lacks the
        # fixture `agy`.
        antigravity = frozen_root(directory, "antigravity", required=[], next_push=False, stand_in=STAND_IN.replace('echo "ATTENDED_HEAD', 'agy acp </dev/null >/dev/null 2>&1\necho "ATTENDED_HEAD'))
        checked = launch(antigravity, "--check")
        expect(checked.returncode == 1 and "REAL_AGENT_STARTED" in checked.stdout and "agy acp" in checked.stdout, f"an image that starts a real agy fails its check: {checked.stdout!r}")
        unbuilt = frozen_root(directory, "unbuilt", required=[], next_push=False)
        (unbuilt / "src" / freeze.BUILD / "fixture-agent" / "agy").unlink()
        checked = launch(unbuilt, "--check")
        expect(checked.returncode == 1 and "FIXTURE_AGENT_MISSING" in checked.stdout and checked.stdout.rstrip().endswith("agy"), f"an image without the fixture agy fails its check: {checked.stdout!r}")

        # Look ask-v003. An image whose footer names another agent fails.
        misnamed = frozen_root(directory, "misnamed", required=[], next_push=False, stand_in=STAND_IN.replace("footer=Fixture agent", "footer=Claude Code"))
        checked = launch(misnamed, "--check")
        expect(checked.returncode == 1 and "FIXTURE_AGENT_SILENT" in checked.stdout, f"an image whose footer names Claude Code fails its check: {checked.stdout!r}")
        # Look ask-v002. An image whose look gets no fixture answer fails.
        silent = frozen_root(directory, "silent", required=[], next_push=False, stand_in=STAND_IN.replace(":report=1", ":report=0"))
        checked = launch(silent, "--check")
        expect(checked.returncode == 1 and "FIXTURE_AGENT_SILENT" in checked.stdout, f"an image whose fixture agent gives no report fails its check: {checked.stdout!r}")

        plain = frozen_root(directory, "plain", required=["tests/fixtures/github/contracts/v1/conventional-comments-v1"], next_push=False)
        checked = launch(plain, "--check")
        expect(checked.returncode == 0 and "CHECK_OK (first head): ATTENDED_FILE_SHOWN:src/engine/renderer.cpp" in checked.stdout
               and "CHECK_OK (fixture agent answers): ATTENDED_FIXTURE_AGENT_ANSWERED:Fixture agent:footer=Fixture agent" in checked.stdout,
               f"a launcher whose fixture is present opens the file and gets the fixture agent's answer: {checked.stdout!r}")
        expect(launch(plain, "--next-push").returncode == 2, "a launcher frozen without a push refuses --next-push")
        # [[BPR-2239]] AC-d. A look on a file with no push asks at its file and
        # says why What changed since my review is absent rather than failing.
        expect("CHECK_OK (What changed since my review): not offered, rightly: this look has no next push" in checked.stdout,
               f"a look on a file with no push says why What changed is absent: {checked.stdout!r}")
        expect(not list(plain.glob("check.*")), "a passed check leaves no scratch")

        pushed = frozen_root(directory, "pushed", required=["tests/fixtures/github/contracts/v1/conventional-comments-v1"], next_push=True)
        checked = launch(pushed, "--check")
        expect(checked.returncode == 0 and "CHECK_OK (next push)" in checked.stdout and "head 2222" in checked.stdout
               and "What changed since my review" not in checked.stdout,
               f"the check opens the pushed head too, where What changed is asked: {checked.stdout!r}")

        # [[BPR-2239]] AC-b. The next push starts only once everything the
        # first start started has exited, a helper in its own session too.
        lingering = frozen_root(directory, "lingering", required=[], next_push=True, stand_in=LINGERING_STAND_IN)
        checked = launch(lingering, "--check")
        expect(checked.returncode == 0 and "CHECK_OK (next push)" in checked.stdout and "raced" not in checked.stdout,
               f"the next push waits for the first start's helper: {checked.stdout!r}")

        same_head = frozen_root(directory, "same", required=[], next_push=True, stand_in=STAND_IN.replace("head=" + "2" * 40, "head=" + "1" * 40))
        checked = launch(same_head, "--check")
        expect(checked.returncode == 1 and "CHECK_FAILED: the next push showed head" in checked.stdout,
               f"a push that serves the first head fails the check: {checked.stdout!r}")

        exits = frozen_root(directory, "exits", required=[], next_push=False, stand_in="#!/bin/sh\necho STARTUP_FAILED\nexit 3\n")
        checked = launch(exits, "--check")
        expect(checked.returncode == 1 and "EXITED 3 within seconds" in checked.stdout and "STARTUP_FAILED" in checked.stdout,
               f"an application that exits is reported within seconds: {checked.stdout!r}")
        # [[BPR-2239]] AC-a. A failed check keeps its scratch and prints the
        # failing start's log and its last lines.
        kept = [line.split(": ", 1)[1] for line in checked.stdout.splitlines() if line.startswith("CHECK_KEPT: ")]
        expect(len(kept) == 1 and Path(kept[0]).is_dir() and (Path(kept[0]) / "single.log").is_file()
               and f"CHECK_LOG: {kept[0]}/single.log" in checked.stdout and "CHECK_LOG| STARTUP_FAILED" in checked.stdout,
               f"a failed check keeps its scratch and prints its log: {checked.stdout!r}")

        workshop = frozen_root(directory, "workshop", required=[], next_push=False, stand_in=WORKSHOP_STAND_IN,
                               extra=["--attended-workshop-agent", "{build}/helper"], ready="ATTENDED_WORKSHOP_SHOWN")
        checked = launch(workshop, "--check")
        expect(checked.returncode == 0 and "CHECK_OK (first head): ATTENDED_WORKSHOP_SHOWN" in checked.stdout,
               f"further arguments name the root's own build tree and the look waits for its own line: {checked.stdout!r}")

        response = frozen_root(directory, "response", required=[], next_push=False)
        plan = freeze.layout(sys.platform, live=False)
        program = response / "src" / plan.build / "tests/end_to_end/feedback_response_desktop_public_path"
        program.parent.mkdir(parents=True)
        agent = response / "src" / plan.build / "src/app/bpr_fixture_agent"
        agent.write_text("frozen fixture agent")
        program.write_text("""#!/bin/sh
test "$GIT_ALLOW_PROTOCOL" = file && test "$GIT_CONFIG_NOSYSTEM" = 1 || exit 1
test "$1" = --git && test -x "$2" && test "$3" = --agent && test -f "$4" || exit 2
test "$5" = --attended-response && test "$7" = --check || exit 3
echo "ATTENDED_RESPONSE_$6"
""")
        program.chmod(0o700)
        images = freeze.desktop_images(response / "src", plan, history=False)
        for step in ("plan", "published", "refused", "replies", "raised-proposal", "raised-result", "behind", "no-change"):
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="Feedback", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready="ATTENDED_RESPONSE_" + step, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and "ATTENDED_RESPONSE_" + step in result.stdout,
                   f"the frozen sample verifies the requested response: {result.stdout!r} {result.stderr!r}")
        history = program.with_name("update_from_target_desktop_public_path")
        history.write_text(program.read_text().replace("--attended-response", "--attended-history")
                           .replace("ATTENDED_RESPONSE_", "ATTENDED_HISTORY_"))
        history.chmod(0o700)
        images = freeze.desktop_images(response / "src", plan, history=True)
        for step in ("merge_target", "squash", "rebase", "grant", "changes"):
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="History", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready="ATTENDED_HISTORY_" + step, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and "ATTENDED_HISTORY_" + step in result.stdout,
                   f"the frozen sample verifies the requested operation: {result.stdout!r} {result.stderr!r}")
        # [[BPR-2674]], [[BPR-2677]]. Author's diff and its notice: the course takes
        # the look by name and starts no agent.
        source = program.with_name("author_source_desktop_public_path")
        source.write_text(program.read_text().replace("--attended-response", "--look").replace("ATTENDED_RESPONSE_", "ATTENDED_SOURCE_"))
        source.chmod(0o700)
        images = freeze.desktop_images(response / "src", plan, history=False, preparation="source")
        expect(images["program"].endswith("author_source_desktop_public_path") and images["argument"] == "--look",
               f"the source look is bound to its own course: {images!r}")
        for step in ("current", "behind", "github-ahead"):
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="Source", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready="ATTENDED_SOURCE_" + step, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and "ATTENDED_SOURCE_" + step in result.stdout,
                   f"the frozen sample verifies the requested source look: {result.stdout!r} {result.stderr!r}")
        # [[BPR-2683]]. The Feedback report's Implement: the course takes the
        # look by name, with the frozen fixture agent.
        implement = program.with_name("feedback_implement_desktop_public_path")
        implement.write_text(program.read_text().replace("ATTENDED_RESPONSE_", "ATTENDED_IMPLEMENT_"))
        implement.chmod(0o700)
        images = freeze.desktop_images(response / "src", plan, history=False, preparation="implement")
        expect(images["program"].endswith("feedback_implement_desktop_public_path") and images["argument"] == "--attended-response",
               f"the Implement look is bound to its own course: {images!r}")
        for step in ("answer", "answered", "undecided"):
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="Implement", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready="ATTENDED_IMPLEMENT_" + step, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and "ATTENDED_IMPLEMENT_" + step in result.stdout,
                   f"the frozen sample verifies the requested Implement look: {result.stdout!r} {result.stderr!r}")
        for key, binary in (("proposal", "feedback_evaluation_desktop_public_path"), ("result", "feedback_result_desktop_public_path")):
            sample = program.with_name(binary)
            sample.write_text(program.read_text().replace("ATTENDED_RESPONSE_", f"ATTENDED_{key.upper()}_"))
            sample.chmod(0o700)
            images = freeze.desktop_images(response / "src", plan, history=False, preparation=key)
            ready = f"ATTENDED_{key.upper()}_iterated"
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="After Iterate", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready=ready, response={**images, "step": "iterated"}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and ready in result.stdout, f"iterated sample: {result.stdout!r} {result.stderr!r}")
        for key, step, binary in (("preparation", "check", "check_failure_public_path"),
                                  ("feedback", "items", "feedback_evaluation_desktop_public_path"),
                                  ("reviewed", "report", "babysat_preparation_public_path"),
                                  ("reviewed", "thread", "babysat_preparation_public_path")):
            sample = program.with_name(binary)
            sample.write_text(program.read_text().replace("--attended-response", "--attended-preparation")
                              .replace("ATTENDED_RESPONSE_", f"ATTENDED_{key.upper()}_"))
            sample.chmod(0o700)
            images = freeze.desktop_images(response / "src", plan, history=False, preparation=key)
            ready = f"ATTENDED_{key.upper()}_{step}"
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="Prepared", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready=ready, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and ready in result.stdout, f"prepared answer sample: {result.stdout!r} {result.stderr!r}")
        versions = program.parent.parent / "adapters_qt/prompts_page"
        versions.parent.mkdir(exist_ok=True)
        versions.write_text('#!/bin/sh\ntest "$1" = --prompt-versions && test "$3" = --check || exit 3\necho ATTENDED_VERSIONS_$2\n')
        versions.chmod(0o700)
        images = freeze.desktop_images(response / "src", plan, history=False, preparation="versions")
        for step in ("flow", "labels"):
            ready = f"ATTENDED_VERSIONS_{step}"
            (response / "launch.py").write_text(freeze.render_launcher(
                root=response, title="Compare", commit="0" * 40, fixture="parser", open_file=None,
                required=[], next_push=False, ready=ready, response={**images, "step": step}))
            result = launch(response, "--check")
            expect(result.returncode == 0 and ready in result.stdout, "the comparison opens on the selected edit")
        prompt = program.parent.parent / "adapters_qt/agent_configuration_dialogs"
        prompt.parent.mkdir(exist_ok=True)
        prompt.write_text('#!/bin/sh\ntest "$1" = --prompt-check && test "$2" = --check || exit 3\necho ATTENDED_PROMPT_check\n')
        prompt.chmod(0o700)
        sample = response / "src/tests/fixtures/agent-configuration/prompt-check.bprsettings"
        sample.parent.mkdir(parents=True, exist_ok=True)
        sample.write_text("the mixed prompt fixture")
        images = freeze.desktop_images(response / "src", plan, history=False, preparation="prompt")
        (response / "launch.py").write_text(freeze.render_launcher(
            root=response, title="Prompts", commit="0" * 40, fixture="parser", open_file=None,
            required=[], next_push=False, ready="ATTENDED_PROMPT_check", response={**images, "step": "check"}))
        result = launch(response, "--check")
        expect(result.returncode == 0 and "ATTENDED_PROMPT_check" in result.stdout, "the preview opens without a model")
        sample.write_text("different file")
        expect(launch(response, "--check").returncode != 0, "the exact preview file is frozen")
        sample.write_text("the mixed prompt fixture")
        agent.write_text("changed")
        result = launch(response, "--check")
        expect(result.returncode != 0 and "RESPONSE_IMAGE_CHANGED" in result.stdout,
               "a substituted agent cannot run in the frozen desktop sample")
        agent.unlink()
        agent.symlink_to(program)
        try:
            freeze.desktop_images(response / "src", plan, history=False)
        except ValueError:
            pass
        else:
            raise AssertionError("a fixture agent must not be a symbolic link")

        overview = frozen_root(directory, "overview", required=[], next_push=False, stand_in=OVERVIEW_STAND_IN,
                               ready=freeze.OPENED, open_file=None)
        checked = launch(overview, "--check")
        expect(checked.returncode == 0 and "CHECK_OK (first head): ATTENDED_PULL_REQUEST_OPENED" in checked.stdout,
               f"a look on the pull request's Overview opens it with no file: {checked.stdout!r}")
        expect("on its Overview" in (overview / "launch.py").read_text(), "the Overview launcher says where it opens")

    # The live freeze: tests off, its own home, the launcher's own check.
    refused = subprocess.run([sys.executable, str(repository / "scripts/freeze_attended_build.py"), "freeze", "--live", "--name", "x",
                              "--fixture", "conventional-comments-v1"], capture_output=True, text=True, check=False, timeout=60)
    expect(refused.returncode == 1 and "FREEZE_FAILED:--live freezes no fixture" in refused.stdout,
           f"a live freeze refuses a fixture before it exports anything: {refused.stdout!r}")
    unopened = subprocess.run([sys.executable, str(repository / "scripts/freeze_attended_build.py"), "freeze", "--name", "x",
                               "--fixture", "conventional-comments-v1"], capture_output=True, text=True, check=False, timeout=60)
    expect(unopened.returncode == 1 and "FREEZE_FAILED:a fixture look needs" in unopened.stdout,
           f"a fixture look still needs what it opens: {unopened.stdout!r}")
    # bpr-live-v002 was frozen from a commit the lane had left behind. A freeze
    # takes only this checkout's clean HEAD unless it says why, before it
    # exports anything, and names the commit it froze.
    script = str(repository / "scripts/freeze_attended_build.py")
    head = freeze.git("rev-parse", "HEAD")
    parent = freeze.git("rev-parse", "HEAD~1")
    for live_flag in ([], ["--live"]):
        look = [] if live_flag else ["--fixture", "conventional-comments-v1", "--open-file", "README.md"]
        stale = subprocess.run([sys.executable, script, "freeze", *live_flag, "--name", "x", *look, "--commit", "HEAD~1"],
                               capture_output=True, text=True, check=False, timeout=60)
        expect(stale.returncode == 1 and f"FREEZE_FAILED:HEAD~1 is {parent[:12]}, not this checkout's HEAD {head[:12]}" in stale.stdout
               and "--not-head-because" in stale.stdout and "FREEZING:" not in stale.stdout,
               f"a freeze of a commit that is not HEAD is refused before any export ({live_flag}): {stale.stdout!r}")
        blank = subprocess.run([sys.executable, script, "freeze", *live_flag, "--name", "x", *look, "--commit", "HEAD~1",
                                "--not-head-because", "  "], capture_output=True, text=True, check=False, timeout=60)
        expect(blank.returncode == 1 and "FREEZE_FAILED:--not-head-because needs the reason in words" in blank.stdout,
               f"an empty reason is no reason ({live_flag}): {blank.stdout!r}")
    commit, refusal = freeze.frozen_commit("HEAD~1", "the owner asked for the build before the redesign")
    expect(commit == parent and refusal == "", f"a named reason lets an older commit freeze: {commit!r} {refusal!r}")
    record = freeze.provenance(parent, "the owner asked for the build before the redesign")
    line = freeze.session_line(record)
    expect(record["commit"] == parent and record["head_at_freeze"] == head and record["subject"]
           and record["not_head_because"] == "the owner asked for the build before the redesign",
           f"the root records the commit, its subject, the HEAD at freeze and the reason: {record!r}")
    expect(line.startswith(f"Frozen from {parent[:12]} ") and "NOT HEAD of" in line and "before the redesign" in line,
           f"the session line says loudly that it is not HEAD: {line!r}")
    at_head = freeze.session_line(freeze.provenance(head, None))
    expect(at_head.startswith(f"Frozen from {head[:12]} ") and at_head.endswith("at freeze.") and "NOT HEAD" not in at_head,
           f"a HEAD freeze's session line names its commit and branch: {at_head!r}")
    rendered = freeze.render_launcher(root=Path("/r"), title="t", commit=at_head, fixture="f", open_file="a", required=[], next_push=False)
    expect(f"FROZEN = {at_head!r}" in rendered and rendered.count("print(FROZEN)") == 2,
           "the launcher prints the frozen commit when it checks and when it opens")
    rendered = freeze.render_live_launcher(root=Path("/r"), title="t", commit=at_head)
    expect(f"FROZEN = {at_head!r}" in rendered and rendered.count("print(FROZEN)") == 2,
           "the live launcher prints the frozen commit when it checks and when it opens")
    expect(freeze.LIVE_BUILD == "build/app-release" and "app-release-tests" not in freeze.LIVE_EXECUTABLE,
           "a live freeze builds the tests-off app-release tree")
    with contained_temporary_directory() as scratch:
        directory = Path(scratch)
        live = live_root(directory, "live")
        homes = directory / "homes.log"
        checked = launch(live, "--check", homes=homes)
        expect(checked.returncode == 0 and "CHECK_OK (self-test): exit 0 with CLI_ENTRY_OFFERED_OK" in checked.stdout
               and f"CHECK_OK (launch): up with its data under {live.resolve() / 'home'}, emptied again" in checked.stdout,
               f"a tests-off build passes its self-test and comes up on the owner's home: {checked.stdout!r}")
        started = homes.read_text().split() if homes.is_file() else []
        expect(started == [str(live.resolve() / "home")], f"the check's launch is the owner's: the root's own home: {started!r}")
        expect(not (live / "home").exists() and not list(live.glob("check.*")), "the check empties the owner's home and leaves no scratch")
        again = launch(live, "--check")
        expect(again.returncode == 0, f"a checked build checks again, as the owner's launch then starts: {again.stdout!r}")

        # bpr-live-v001: checked before the seal, its launch left the update
        # control folder in the build, and the seal made every start refuse.
        unsealed = live_root(directory, "unsealed", sealed=False)
        checked = launch(unsealed, "--check")
        expect(checked.returncode == 1 and "BUILD_NOT_SEALED:" in checked.stdout and "is writable" in checked.stdout,
               f"an unsealed build is refused: {checked.stdout!r}")
        leftover = live_root(directory, "leftover", sealed=False)
        (leftover / "src" / freeze.LIVE_EXECUTABLE).parents[3].joinpath(".bpr-update-0").mkdir()
        freeze.set_writable(leftover / "src", False)
        checked = launch(leftover, "--check")
        expect(checked.returncode == 1 and "BUILD_NOT_SEALED:" in checked.stdout and ".bpr-update-0" in checked.stdout,
               f"a build sealed over a launch's update folder is refused: {checked.stdout!r}")
        source = (repository / "scripts/freeze_attended_build.py").read_text()
        live_freeze = source[source.index("def freeze_live("):source.index("def remove(")]
        expect(live_freeze.index("set_writable(source, False)") < live_freeze.index("run_check(launcher)"),
               "a live freeze seals the build before its check, so the check starts what the owner will")
        expect("CFFIXED_USER_HOME" in (live / "launch.py").read_text() and "--github-fixture" not in (live / "launch.py").read_text(),
               "the live launcher gives the application its own home and passes no fixture")

        tests_on = live_root(directory, "tests-on", stand_in=LIVE_STAND_IN.replace("exec sleep 30", "exec sleep 30 # --github-fixture"))
        checked = launch(tests_on, "--check")
        expect(checked.returncode == 1 and "TESTS_ON_BUILD:" in checked.stdout, f"a tests-on image is refused: {checked.stdout!r}")

        silent = live_root(directory, "silent", stand_in=LIVE_STAND_IN.replace("echo CLI_ENTRY_OFFERED_OK; ", ""))
        checked = launch(silent, "--check")
        expect(checked.returncode == 1 and "CHECK_FAILED (self-test)" in checked.stdout and "CLI_ENTRY_OFFERED_OK" in checked.stdout,
               f"a self-test that does not offer the CLI entry fails the check: {checked.stdout!r}")

        shared = live_root(directory, "shared", stand_in=LIVE_STAND_IN.replace('home="${CFFIXED_USER_HOME:-$HOME}"', f'home="{directory}/elsewhere"'))
        checked = launch(shared, "--check")
        expect(checked.returncode == 1 and "CHECK_FAILED (launch): Not up with its data under" in checked.stdout,
               f"an application that keeps its data outside the root's home fails the check: {checked.stdout!r}")

        owner = launch(live)
        expect(owner.returncode == 0 and "The window is yours" in owner.stdout and (live / "home/Library/Application Support/BetterPullReview").is_dir(),
               f"the owner's launch opens on the root's own home: {owner.stdout!r}")
        recorded = (live / "home/home-was").read_text().strip() if (live / "home/home-was").is_file() else ""
        expect(recorded == os.environ.get("HOME", ""), f"HOME is kept, so gh finds the person's sign-in: {recorded!r}")
        if "pid " in owner.stdout:
            pid = int(owner.stdout.split("pid ", 1)[1].split(")", 1)[0])
            os.killpg(pid, 15)
        in_use = launch(live, "--check")
        expect(in_use.returncode == 0 and "under a scratch home (the root's home holds a profile)" in in_use.stdout
               and (live / "home/home-was").is_file(),
               f"a check after the owner signed in leaves their home alone: {in_use.stdout!r}")
        freeze.set_writable(directory, True)

    windows_and_remove(script)

    if FAILURES:
        for failure in FAILURES:
            print(f"FAILED: {failure}")
        return 1
    print("FREEZE_ATTENDED_BUILD_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
