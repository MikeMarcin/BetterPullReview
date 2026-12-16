#!/usr/bin/env python3
"""RFC-BPR-0122 ([[BPR-2105]]). Address feedback through the application itself.

The tests-on application, offscreen, on the pack-backed `conversations-v1`
fixture read as the viewer's own pull request: several unresolved review
conversations end with someone else's comment, so the pull request is
Returned. One run per worktree, each on its own data root, with real
repositories made here from the fixture's own pack
(`tests/fixtures/author-worktree/make_pull_request_clone.py`):

- matching: a worktree on the pull request's branch at its head;
- ahead: the same with one more commit of the author's;
- behind: the branch one commit before the pull request's head;
- diverged: one commit before, plus a commit of the author's;
- wrong branch: the clone itself, on the base branch;
- wrong repository: a repository whose remote names another repository.

Each run presses Address feedback in the pull request's header (the
Overview's title line; the Pull Request menu offers it too). The press opens
Author on its Workflow tab and no folder chooser ([[BPR-2632]]); the run then
presses Choose Existing… there and names the worktree. Equal and ahead are accepted: the
window shows the worktree's draft, associated with the pull request, in
Author on Feedback, with the head labelled. The run then goes back to the
pull request and presses Address feedback again: the associated draft opens
on Feedback without a folder being asked for. Behind and diverged are refused
as a recovery task naming both commits (behind offers Fetch and Update,
[[BPR-2633]], which this run does not press); the wrong branch and repository
are refused by name. Every worktree's refs, HEAD, index and files are compared
before and after: nothing in it changes, and nothing is fetched into it.

[[BPR-2106]]. Feedback then lists its items: the eleven unresolved
conversations whose latest comment is someone else's, the four whose latest
is the author's apart, the six resolved only counted. Matching, every item is
placed on the candidate. Ahead, the author's commit also rewrites the line
one conversation (conversation_cards_view.cpp:430) was written on: that item
says its lines changed and is not placed; the others stay placed.

Usage: address_feedback_public_path.py APPLICATION GIT
Prints `ADDRESS_FEEDBACK_PUBLIC_PATH_OK`.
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
READY = ("ATTENDED_ADDRESS_FEEDBACK_REFUSED:", "ATTENDED_ADDRESS_FEEDBACK_REOPENED:")
CHANGED_PATH = "src/adapters/qt/src/conversation_cards_view.cpp"
CHANGED_LINE = 430

FAILURES: list[str] = []


def expect(condition: bool, message: str) -> None:
    if not condition:
        FAILURES.append(message)


def git(directory: Path, *arguments: str) -> str:
    environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    environment["GIT_CONFIG_NOSYSTEM"] = "1"
    environment["GIT_CONFIG_GLOBAL"] = os.devnull
    environment["GIT_AUTHOR_NAME"] = environment["GIT_COMMITTER_NAME"] = "Course Author"
    environment["GIT_AUTHOR_EMAIL"] = environment["GIT_COMMITTER_EMAIL"] = "author@example.invalid"
    done = subprocess.run([GIT, "-c", "core.hooksPath=/nonexistent", "-c", "commit.gpgsign=false", "-C", str(directory), *arguments],
                          capture_output=True, text=True, env=environment, check=False)
    return done.stdout.strip() if done.returncode == 0 else f"<git failed: {done.stderr.strip()[:200]}>"


def state_of(directory: Path) -> dict[str, str]:
    """Everything Address feedback must leave as it was."""
    files = {}
    for path in sorted(directory.rglob("*")):
        if ".git" in path.relative_to(directory).parts or not path.is_file():
            continue
        files[str(path.relative_to(directory))] = str(path.stat().st_mtime_ns) + ":" + str(path.stat().st_size)
    return {
        "head": git(directory, "rev-parse", "HEAD"),
        "branch": git(directory, "symbolic-ref", "-q", "HEAD"),
        "refs": git(directory, "for-each-ref", "--format=%(refname) %(objectname)"),
        "status": git(directory, "status", "--porcelain=v1", "--untracked-files=all"),
        "index": git(directory, "ls-files", "--stage"),
        "files": repr(files),
    }


def run(worktree: Path, root: Path) -> tuple[str | None, str]:
    make_root_private(root)
    data = root / "data"
    make_root_private(data)
    log = root / "run.log"
    environment = dict(os.environ)
    environment["QT_QPA_PLATFORM"] = "offscreen"
    command = [str(APPLICATION), "--github-fixture", "conversations-v1", "--address-feedback-worktree", str(worktree), "--attended-launch",
               "--attended-open-pull-request", "--attended-author-worktree", "--epoch-fixture-root", str(data), "--epoch-fixture-phase", "single"]
    with log.open("w", encoding="utf-8") as output:
        process = subprocess.Popen(command, stdout=output, stderr=subprocess.STDOUT, env=environment, start_new_session=True)
    found = None
    try:
        deadline = time.monotonic() + WAIT_SECONDS
        while time.monotonic() < deadline and found is None:
            for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
                if line.startswith(READY) or (line.startswith("ATTENDED_") and "_FAILED" in line):
                    found = line
                    break
            if process.poll() is not None:
                break
            time.sleep(0.2)
    finally:
        if process.poll() is None:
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


def made_clone(root: Path) -> tuple[Path, str, str, str] | None:
    made = subprocess.run([sys.executable, str(MAKE_CLONE), "--fixture", "conversations-v1", "--root", str(root), "--git", GIT], capture_output=True, text=True, check=False)
    facts = dict(line.split(":", 1) for line in made.stdout.splitlines() if ":" in line)
    expect(made.returncode == 0 and "CLONE" in facts, f"the clone is made: {made.stdout.strip()} {made.stderr.strip()[:300]}")
    if "CLONE" not in facts:
        return None
    branch, head = facts["HEAD"].split(" ")
    return Path(facts["CLONE"]), branch, head, facts["BASE"].split(" ")[0]


def worktree_for(parent: Path, case: str) -> tuple[Path, str, str] | None:
    """A folder for `case`, the pull request's head, and the folder's head."""
    made = made_clone(parent / f"{case}-clone")
    if made is None:
        return None
    clone, branch, head, _base = made
    if case == "wrong-repository":
        other = parent / "other-repository"
        other.mkdir()
        git(other, "init", "-q", "-b", branch)
        git(other, "remote", "add", "origin", "https://github.com/someone-else/elsewhere.git")
        (other / "README.md").write_text("another repository\n", encoding="utf-8")
        git(other, "add", "README.md")
        git(other, "commit", "-q", "-m", "Another repository")
        return other, head, git(other, "rev-parse", "HEAD")
    if case == "wrong-branch":
        return clone, head, git(clone, "rev-parse", "HEAD")
    git(clone, "fetch", "--quiet", "origin", f"+refs/heads/{branch}:refs/remotes/origin/{branch}")
    worktree = parent / f"{case}-worktree"
    added = git(clone, "worktree", "add", "--quiet", "--track", "-b", branch, str(worktree), f"origin/{branch}")
    expect(not added.startswith("<git failed"), f"{case}: the worktree is added: {added}")
    if case in ("behind", "diverged"):
        git(worktree, "reset", "--quiet", "--hard", "HEAD~1")
    if case in ("ahead", "diverged"):
        (worktree / "AUTHOR_NOTE.md").write_text(f"{case}\n", encoding="utf-8")
        git(worktree, "add", "AUTHOR_NOTE.md")
        if case == "ahead":
            # The line a reviewer's conversation was written on, rewritten.
            path = worktree / CHANGED_PATH
            lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
            lines[CHANGED_LINE - 1] = "\t\t// Rewritten by the author after the review.\n"
            path.write_text("".join(lines), encoding="utf-8")
            git(worktree, "add", CHANGED_PATH)
        git(worktree, "commit", "-q", "-m", "The author's own commit")
    return worktree, head, git(worktree, "rev-parse", "HEAD")


def test_case(parent: Path, case: str) -> None:
    made = worktree_for(parent, case)
    if made is None:
        return
    worktree, theirs, mine = made
    before = state_of(worktree)
    line, log = run(worktree, parent / f"{case}-run")
    after = state_of(worktree)
    expect(before == after, f"{case}: nothing in the worktree changes: {[key for key in before if before[key] != after[key]]}")
    expect("ATTENDED_ADDRESS_FEEDBACK_OFFERED:header=1:menu=1:" in log, f"{case}: the header and the menu offer Address feedback: {log[-600:]}")
    asked = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_ADDRESS_FEEDBACK_ASKED:")), "")
    expect(asked == "ATTENDED_ADDRESS_FEEDBACK_ASKED:chooser=0:mode=author:tab=Workflow:choose=1",
           f"{case}: the press opens Author on Workflow with Choose Existing… and no folder chooser: {asked or log[-600:]}")
    short_mine, short_theirs = mine[:7], theirs[:7]
    if case in ("matching", "ahead"):
        opened = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_ADDRESS_FEEDBACK_OPENED:")), "")
        state = "same" if case == "matching" else "ahead"
        prefix = f"location={worktree}:pull-request=bpr-fixtures/conversations#418:mode=author:tab=Workflow:head={state}:words="
        expect(opened == "ATTENDED_ADDRESS_FEEDBACK_OPENED:" + opened.split(":", 1)[-1] and opened.split(":", 1)[-1].startswith(prefix),
               f"{case}: the worktree's associated draft opens in Author on Feedback with its head labelled: {opened or line or log[-800:]}")
        label = "At the pull request's head" if case == "matching" else "Ahead of the pull request"
        expect(f"words={label} | " in opened, f"{case}: the label says so: {opened}")
        expect((short_theirs in opened) and (case == "matching" or short_mine in opened), f"{case}: the label names the commits: {opened}")
        expect(line is not None and line.startswith("ATTENDED_ADDRESS_FEEDBACK_REOPENED:" + prefix),
               f"{case}: pressed again, the associated draft opens on Feedback without a folder: {line or log[-800:]}")
        items = next((entry for entry in log.splitlines() if entry.startswith("ATTENDED_ADDRESS_FEEDBACK_ITEMS:")), "")
        expect(":items=11:awaiting=4:resolved=6:" in items, f"{case}: eleven items, four waiting on the reviewer, six resolved: {items or log[-800:]}")
        places = "places=placed=11" if case == "matching" else "places=lines_changed=1,placed=10"
        expect(items.endswith(places), f"{case}: placed only where the lines are unchanged ({places}): {items}")
        # BPR-2643. The head counts the undecided items and offers the next;
        # an item's place opens its lines in the file's own tab beside the
        # report, in Author, through the application's own tab host; the
        # report's tab leaves with Author and comes back behind the code.
        said = {name: next((entry.split(":", 1)[-1] for entry in log.splitlines() if entry.startswith(f"ATTENDED_ADDRESS_FEEDBACK_{name}:")), "")
                for name in ("UNDECIDED", "CODE", "LEFT", "RETURNED")}
        expect(said["UNDECIDED"] == "words=11 undecided:next=1", f"{case}: the head counts eleven undecided items and offers the next: {said['UNDECIDED'] or log[-800:]}")
        expect(said["CODE"] == "mode=author:report=behind:file=front",
               f"{case}: Show lines keeps Author and the report's tab, with the file's tab in front: {said['CODE'] or log[-800:]}")
        expect(said["LEFT"] == "mode=other:report=none:file=front", f"{case}: in Review the report's tab is gone and the file's stays: {said['LEFT'] or log[-800:]}")
        expect(said["RETURNED"] == "mode=author:report=behind:file=front",
               f"{case}: back in Author the report is in the strip again, behind the code: {said['RETURNED'] or log[-800:]}")
        return
    expect(line is not None and line.startswith("ATTENDED_ADDRESS_FEEDBACK_REFUSED:"), f"{case}: refused: {line or log[-800:]}")
    if line is None:
        return
    refusal = {"behind": "behind", "diverged": "diverged", "wrong-branch": "other_branch", "wrong-repository": "other_repository"}[case]
    expect(f"refusal={refusal}:mode=author:feedback=0:" in line, f"{case}: refused by name, in Author, with no draft opened: {line}")
    if case in ("behind", "diverged"):
        # [[BPR-2633]]. Behind offers Fetch and Update, a fast-forward on the
        # author's press; diverged says it cannot be and that nothing changed.
        recovery = "Fetch and Update fast-forwards" if case == "behind" else "cannot be fast-forwarded. Nothing in it was changed"
        expect(short_mine in line and short_theirs in line and recovery in line, f"{case}: a recovery task naming both commits: {line}")


def main() -> int:
    if sys.platform == "win32":
        print("ADDRESS_FEEDBACK_PUBLIC_PATH_OK (skipped: the course's repositories are made with POSIX paths)")
        return 0
    with contained_temporary_directory(prefix="bpr-address-feedback-") as temporary:
        parent = Path(temporary).resolve()
        make_root_private(parent)
        for case in ("matching", "ahead", "behind", "diverged", "wrong-branch", "wrong-repository"):
            test_case(parent, case)
    for failure in FAILURES:
        print(f"FAILED: {failure}", file=sys.stderr)
    if FAILURES:
        return 1
    print("ADDRESS_FEEDBACK_PUBLIC_PATH_OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
