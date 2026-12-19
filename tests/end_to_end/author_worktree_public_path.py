#!/usr/bin/env python3
"""[[BPR-2460]]. Author's worktree through the application itself.

Owner, 2026-12-01, of a draft pull request a remote agent had opened, read from
a GHES host: "Choose worktree here doesn't seem to do anything", "It also says
it's not on GitHub which makes no sense since I just opened it from my GHES",
and "take this draft PR ... and add a local worktree for it and make some
changes".

Two runs of the tests-on application, offscreen, each on its own data root:

1. The hand-written GHES 3.18 fixture, with the viewer its draft pull
   request's author. Author's Workflow tab names the pull request by number
   on its own host, says it is on GitHub, offers nothing that would create it,
   and its worktree row offers Set Up a Worktree… and Choose Existing…. The
   same on the github.com twin of that fixture.
2. A pack-backed fixture whose commits are real, with a clone of its
   repository made here that has never fetched the pull request's branch
   (`tests/fixtures/author-worktree/make_pull_request_clone.py`). The
   application presses its own row and dialog: Set Up a Worktree…, the clone,
   Set Up Worktree. The author's own Git fetches the branch and adds the
   worktree; the window then shows that worktree's draft, in Author, on
   GitHub. The course reads the folder afterwards: the pull request's branch
   at the pull request's head, the clone still on its own branch, and no hook
   of the clone run.
3. [[BPR-2510]]. The same pack-backed clone, which the author already has a
   worktree of on the pull request, on a local branch of their own name that
   tracks the pull request's branch. The application is given only the folder
   the clone is in, as Settings' clone folders, the way agent setup finds a
   clone. Author's row finds that worktree and offers it in place of a
   set-up. Owner, 2026-12-08 ("it finds my worktree but then it's a bunch of
   clicks to use it"): it is the only one found, so Use Found Worktree, with
   no ellipsis, uses it on that press and no dialog opens; the window shows
   the worktree's draft with This update listed, and the left drawer on This
   update ("the left drawer defaults to search for some reason"). No second
   worktree is added.

Usage: author_worktree_public_path.py APPLICATION GIT
Prints `AUTHOR_WORKTREE_PUBLIC_PATH_OK`.
"""

from __future__ import annotations

import os
import signal
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from bpr_narrow_owner_private import make_root_private  # noqa: E402
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

APPLICATION = Path(sys.argv[1]).resolve()
GIT = sys.argv[2]
REPOSITORY = Path(__file__).resolve().parents[2]
MAKE_CLONE = REPOSITORY / "tests" / "fixtures" / "author-worktree" / "make_pull_request_clone.py"
WAIT_SECONDS = 150.0

FAILURES: list[str] = []


def expect(condition: bool, message: str) -> None:
    if not condition:
        FAILURES.append(message)


def run_until(arguments: list[str], root: Path, ready: str) -> tuple[str | None, str]:
    """Starts the application on its own data root and ends it once a line
    that starts with `ready`, or any `ATTENDED_…_FAILED`, is printed."""
    make_root_private(root)
    data = root / "data"
    make_root_private(data)
    log = root / "run.log"
    environment = dict(os.environ)
    environment["QT_QPA_PLATFORM"] = "offscreen"
    command = [str(APPLICATION), *arguments, "--attended-launch", "--attended-open-pull-request", "--attended-author-worktree",
               "--epoch-fixture-root", str(data), "--epoch-fixture-phase", "single"]
    with log.open("w", encoding="utf-8") as output:
        if sys.platform == "win32":
            # [[BPR-2603]]. Windows has no process group signal: the
            # application starts in its own group and is ended by handle.
            process = subprocess.Popen(command, stdout=output, stderr=subprocess.STDOUT, env=environment,
                                       creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        else:
            process = subprocess.Popen(command, stdout=output, stderr=subprocess.STDOUT, env=environment, start_new_session=True)
    found = None
    try:
        deadline = time.monotonic() + WAIT_SECONDS
        while time.monotonic() < deadline and found is None:
            for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
                if line.startswith(ready) or (line.startswith("ATTENDED_") and "_FAILED" in line):
                    found = line
                    break
            if process.poll() is not None:
                break
            time.sleep(0.2)
    finally:
        if process.poll() is None and sys.platform == "win32":
            process.kill()
            process.wait(timeout=30)
        elif process.poll() is None:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=30)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait(timeout=30)
    return found, log.read_text(encoding="utf-8", errors="replace")


def git(directory: Path, *arguments: str) -> str:
    environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    environment["GIT_CONFIG_NOSYSTEM"] = "1"
    environment["GIT_CONFIG_GLOBAL"] = os.devnull
    done = subprocess.run([GIT, "-C", str(directory), *arguments], capture_output=True, text=True, env=environment, check=False)
    return done.stdout.strip() if done.returncode == 0 else f"<git failed: {done.stderr.strip()[:200]}>"


def listed(path: Path) -> str:
    """A worktree's folder as the author's Git lists it. [[BPR-2603]]: Git for
    Windows writes `/`, and the row shows what Git listed."""
    return path.as_posix() if sys.platform == "win32" else str(path)


def quoted(path: Path) -> str:
    """A folder as the set-up dialog's command shows it. [[BPR-2603]]: a
    Windows path's `\\` is quoted so the command reads as one argument."""
    return f"'{path}'" if sys.platform == "win32" else str(path)


def test_a_pull_request_read_from_each_host(parent: Path) -> None:
    for fixture, host in (("ghes-3.18", "ghe.example.invalid"), ("github-com", "github.com")):
        line, log = run_until(["--github-fixture", fixture, "--draft-state-probe"], parent / fixture, "ATTENDED_AUTHOR_WORKTREE_SHOWN")
        expected = f"ATTENDED_AUTHOR_WORKTREE_SHOWN:{host}/octo-org/review-repository#17:branch=fixture/deterministic-snapshots:"
        expect(line is not None and line.startswith(expected), f"{fixture}: the viewer's draft, read from {host}, shows its worktree row: {line or log[-600:]}")
        expect(line is not None and line.endswith(":headline=Draft pull request #17"), f"{fixture}: the tab names the pull request by number, on GitHub: {line}")
        expect(line is not None and ":set-up=1:" in line, f"{fixture}: Set Up a Worktree… is offered where the author's Git runs: {line}")


def test_a_worktree_is_set_up(parent: Path) -> None:
    local = parent / "local"
    made = subprocess.run([sys.executable, str(MAKE_CLONE), "--fixture", "conversations-v1", "--root", str(local), "--git", GIT], capture_output=True, text=True, check=False)
    facts = dict(line.split(":", 1) for line in made.stdout.splitlines() if ":" in line)
    expect(made.returncode == 0 and "CLONE" in facts, f"the clone is made: {made.stdout.strip()} {made.stderr.strip()[:300]}")
    if "CLONE" not in facts:
        return
    clone = Path(facts["CLONE"])
    branch, head = facts["HEAD"].split(" ")
    base = facts["BASE"].split(" ")[0]
    # A hook of the clone that would leave a file behind if anything ran it.
    hook = clone / ".git" / "hooks" / "post-checkout"
    hook.write_text('#!/bin/sh\ntouch "$(git rev-parse --git-common-dir)/hook-ran"\n', encoding="utf-8")
    hook.chmod(0o755)
    expect(git(clone, "rev-parse", "--verify", "-q", f"refs/remotes/origin/{branch}").startswith("<git failed"), "the clone has never fetched the pull request's branch")

    # This fixture's viewer is its pull request's author already; the look reads it as a draft.
    line, log = run_until(["--github-fixture", "conversations-v1", "--author-worktree-clone", str(clone)], parent / "set-up", "ATTENDED_AUTHOR_WORKTREE_SET_UP")
    worktree = local / "conversations-pr-418"
    expect("ATTENDED_AUTHOR_WORKTREE_SHOWN:github.com/bpr-fixtures/conversations#418:branch=conversations:set-up=1:headline=Draft pull request #418" in log,
           f"the row shows before anything is pressed: {log[-800:]}")
    plan = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_AUTHOR_WORKTREE_PLAN:")), "")
    expect(f"fetch --no-tags --no-recurse-submodules origin +refs/heads/{branch}:refs/remotes/origin/{branch}" in plan
           and f"worktree add -b {branch} {quoted(worktree)} refs/remotes/origin/{branch}" in plan and "core.hooksPath=/dev/null" in plan,
           f"the dialog shows the two commands before they run: {plan}")
    expected = f"ATTENDED_AUTHOR_WORKTREE_SET_UP:location={worktree}:branch={branch}:pull-request=github.com/bpr-fixtures/conversations#418:mode=author:publish-steps=on-github:checked=0"
    # [[BPR-2507]]. on-github: no publish steps, Not on GitHub or Create
    # draft pull request; checked=0: no publication check ran.
    expect(line == expected, f"the window shows the new worktree's draft, in Author, on GitHub, unchecked: {line or log[-800:]}")
    expect(git(worktree, "rev-parse", "HEAD") == head and git(worktree, "symbolic-ref", "--short", "HEAD") == branch, "the worktree is on the pull request's branch at its head")
    expect(git(clone, "symbolic-ref", "--short", "HEAD") == base, "the clone stays on its own branch")
    expect(git(clone, "rev-parse", f"refs/remotes/origin/{branch}") == head, "origin's tracking ref is the fetched head")
    expect(not (clone / ".git" / "hook-ran").exists(), "no hook of the clone ran")


def test_a_worktree_is_found(parent: Path) -> None:
    local = parent / "found"
    made = subprocess.run([sys.executable, str(MAKE_CLONE), "--fixture", "conversations-v1", "--root", str(local), "--git", GIT], capture_output=True, text=True, check=False)
    facts = dict(line.split(":", 1) for line in made.stdout.splitlines() if ":" in line)
    expect(made.returncode == 0 and "CLONE" in facts, f"the clone to find is made: {made.stdout.strip()} {made.stderr.strip()[:300]}")
    if "CLONE" not in facts:
        return
    clone = Path(facts["CLONE"])
    branch, head = facts["HEAD"].split(" ")
    # The author's own worktree, on a branch named their way that tracks the pull request's.
    worktree = parent / "trees" / "review-418"
    worktree.parent.mkdir()
    git(clone, "fetch", "--quiet", "origin", f"+refs/heads/{branch}:refs/remotes/origin/{branch}")
    added = git(clone, "worktree", "add", "--quiet", "--track", "-b", "my-review", str(worktree), f"origin/{branch}")
    expect(not added.startswith("<git failed"), f"the author's worktree is added: {added}")
    before = git(clone, "worktree", "list", "--porcelain").count("worktree ")

    line, log = run_until(["--github-fixture", "conversations-v1", "--author-clone-folder", str(local)], parent / "find", "ATTENDED_AUTHOR_WORKTREE_SET_UP")
    found = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_AUTHOR_WORKTREE_FOUND:")), "")
    expect(found == f"ATTENDED_AUTHOR_WORKTREE_FOUND:clone={clone}:linked=0:selection=found:basis=tracking_branch:worktree={listed(worktree)}:set-up=0:set-up-button=0:button=Use Found Worktree",
           f"the row finds the worktree in the clone folder, offers no set-up, and offers to use it at once: {found or log[-800:]}")
    expect(not any(entry.startswith("ATTENDED_AUTHOR_WORKTREE_DIALOG:") for entry in log.splitlines()), "the only one found is used without the dialog")
    loaded = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_AUTHOR_WORKTREE_LOADED:")), "")
    expect(loaded.startswith("ATTENDED_AUTHOR_WORKTREE_LOADED:left=This update:"), f"the left drawer is on This update, not Search: {loaded or log[-800:]}")
    expected = f"ATTENDED_AUTHOR_WORKTREE_SET_UP:location={listed(worktree)}:branch=my-review:pull-request=github.com/bpr-fixtures/conversations#418:mode=author:publish-steps=on-github:checked=0"
    expect(line == expected, f"the window shows the found worktree's draft, in Author, on GitHub: {line or log[-800:]}")
    expect(git(clone, "worktree", "list", "--porcelain").count("worktree ") == before and not (local / "conversations-pr-418").exists(), "no second worktree is added")
    expect(git(worktree, "rev-parse", "HEAD") == head and git(worktree, "symbolic-ref", "--short", "HEAD") == "my-review", "the found worktree is left as it was")


def test_a_published_pull_request_keeps_its_progress(parent: Path) -> None:
    """[[BPR-2684]]. Owner, 2026-12-18: "it is on GitHub already so I don't
    understand why it says local draft in my title header" and "my accept and
    read States for each file and controls seem to be completely missing."

    The viewer's own pull request, open on GitHub, with a worktree of theirs.
    The title row names the pull request and wears no chip; with one of its
    files in front the bar's track is live once that file's receipt is read;
    Accept, pressed, accepts the pull request's file and its row in Files says
    so."""
    local = parent / "progress"
    made = subprocess.run([sys.executable, str(MAKE_CLONE), "--fixture", "conversations-v1", "--root", str(local), "--git", GIT, "--worktree", "my-review"],
                          capture_output=True, text=True, check=False)
    facts = dict(line.split(":", 1) for line in made.stdout.splitlines() if ":" in line)
    expect(made.returncode == 0 and "WORKTREE" in facts, f"the clone and the author's worktree are made: {made.stdout.strip()} {made.stderr.strip()[:300]}")
    if "WORKTREE" not in facts:
        return
    _branch, head = facts["HEAD"].split(" ")
    expect(git(Path(facts["WORKTREE"]), "rev-parse", "HEAD") == head, "the worktree is at the pull request's head")

    line, log = run_until(["--github-fixture", "conversations-v1", "--author-clone-folder", str(local), "--author-worktree-open", "--author-worktree-progress"],
                          parent / "progress-run", "ATTENDED_AUTHOR_WORKTREE_SET_UP")
    expect("ATTENDED_AUTHOR_WORKTREE_SHOWN:github.com/bpr-fixtures/conversations#418:" in log and ":headline=Revising my pull request #418" in log,
           f"the pull request is read as open, not a draft: {log[-800:]}")
    progress = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_AUTHOR_WORKTREE_PROGRESS:")), "")
    expect(progress.startswith("ATTENDED_AUTHOR_WORKTREE_PROGRESS:file=") and ":title=bpr-fixtures/conversations  #418 " in progress,
           f"the title row names the pull request, with a file of it in front and its track live: {progress or log[-800:]}")
    expect("Local" not in progress and ":chip=none:" in progress, f"a pull request on GitHub is not called local and, open, wears no chip: {progress}")
    expect(":accepted=0:mark=" in progress and ":mark=3:" not in progress, f"the file starts not accepted, on the bar and in Files: {progress}")
    # [[BPR-2691]]. Workflow does not call the open pull request a draft.
    expect(":headline=Revising my pull request #418:handoff=Publish update…" in progress, f"Workflow names the pull request being revised, and offers its update: {progress}")
    accepted = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_AUTHOR_WORKTREE_ACCEPTED:")), "")
    expect(accepted.startswith("ATTENDED_AUTHOR_WORKTREE_ACCEPTED:file=") and accepted.endswith(":mark=3"),
           f"Accept, pressed in the worktree, accepts the pull request's file and its row says so: {accepted or line or log[-800:]}")
    expect(line is not None and line.startswith("ATTENDED_AUTHOR_WORKTREE_SET_UP:") and ":mode=author:publish-steps=on-github:" in line,
           f"the window still shows the worktree's draft, in Author, on GitHub: {line or log[-800:]}")


def main() -> int:
    with contained_temporary_directory(prefix="bpr-author-worktree-") as temporary:
        parent = Path(temporary).resolve()
        make_root_private(parent)
        test_a_pull_request_read_from_each_host(parent)
        test_a_worktree_is_set_up(parent)
        test_a_worktree_is_found(parent)
        test_a_published_pull_request_keeps_its_progress(parent)
    for failure in FAILURES:
        print(f"FAILED: {failure}", file=sys.stderr)
    if FAILURES:
        return 1
    print("AUTHOR_WORKTREE_PUBLIC_PATH_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
