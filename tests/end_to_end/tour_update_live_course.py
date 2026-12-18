#!/usr/bin/env python3
"""[[BPR-2679]]. Updating a published tour after a push, on GitHub itself.

Run by hand, never by CTest. MikeMarcin/BPR-Test is a constant, not an
argument; nothing else is touched. The owner, 2026-12-18, of the fixture
look that asked whether an update publishes after a push: "No idea. Don't
think I can test through the fixture."

The pull request this course makes adds two files of eight numbered lines,
as the `tour-moved-v1` fixture does, and its push is that fixture's push:
one line added above line 1 of `review.cpp` (every later line moves down by
one), the old line 5 edited, the old line 8 removed. A tour with a stop on
lines 2-3, one on lines 5-6 and one on line 8 then has a stop whose lines
only moved, one whose code changed and one whose line is gone.

Commands, each with `--work /abs/dir` (the course's own state, one pull
request a directory):

    rehearse   Everything `gh` can do alone, start to finish: opens the pull
               request, publishes three stand-in line comments as one review,
               pushes, reads back what GitHub did to each comment and checks
               it is what the fixture serves (the comment on lines that only
               moved follows them one line down; the comments on the edited
               and the removed line are outdated, with no line, where they
               were written), then closes the pull request and deletes its
               branch. No application runs.
    open       Opens the pull request and says its number. The author then
               publishes a tour on it from a `freeze --live` build.
    push       Records the tour's comments, pushes, and says what GitHub did
               to each. The author then updates the tour in the application
               and presses Publish update.
    check      Reads GitHub after the update: every earlier comment is still
               there with its text; a comment published again elsewhere says
               where the stop continues; the update is one further review,
               submitted, at the new head; no review is left pending.
    close      Closes the pull request and deletes its branch.
    app        The whole course with no person: `open`, then the shipped
               composition offscreen (`live_second_account_course --course
               tour-update`, given as `--tool`) writes and publishes the
               three stops through the window's own Publish; at its `at-push`
               this course pushes; the application reads the moved notice,
               keeps stop 2 at its new place, picks new lines for stop 3
               under the band and presses Publish update; then `check`, held
               to the exact lines, and `close`. The application is signed in
               through the active `gh` account in a data root of its own
               under `--work`, and publishes only to MikeMarcin/BPR-Test.

Every `gh` call reads `X-RateLimit-Remaining` and the course stops below
`--rate-floor`. It acts as the active `gh` account, which must be the
repository's owner, and never switches accounts or reads a token.

    python3 /abs/tests/end_to_end/tour_update_live_course.py rehearse --work /abs/scratch/tour-update-live
    python3 /abs/tests/end_to_end/tour_update_live_course.py app --work /abs/scratch/tour-update-app \\
        --tool /abs/build/dev/tests/end_to_end/live_second_account_course
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import secrets
import subprocess
import sys
import time
from pathlib import Path

if sys.version_info < (3, 13):
    sys.exit(f"Python 3.13 or newer is required; found {sys.version.split()[0]} at {sys.executable}")

OWNER = "MikeMarcin"
REPOSITORY = "BPR-Test"
REPO = f"repos/{OWNER}/{REPOSITORY}"
# The tour a rehearsal stands in for, and the one the author is asked to
# write: (first line, last line, what the push does to it).
STOPS = ((2, 3, "moved"), (5, 6, "changed"), (8, 8, "gone"))


class CourseFailure(RuntimeError):
    pass


def environment() -> dict[str, str]:
    env = dict(os.environ)
    # The active account, as `gh` holds it: never a token from the caller.
    env.pop("GH_TOKEN", None)
    env.pop("GITHUB_TOKEN", None)
    return env


def gh(arguments: list[str], floor: int, payload: dict | None = None, missing_ok: bool = False) -> object:
    command = ["gh", "api", "-i", *arguments]
    if payload is not None:
        command += ["--input", "-"]
    result = subprocess.run(command, input=None if payload is None else json.dumps(payload), capture_output=True, text=True,
                            check=False, env=environment())
    head, _, body = result.stdout.partition("\r\n\r\n")
    if not body:
        head, _, body = result.stdout.partition("\n\n")
    remaining = None
    for line in head.splitlines():
        name, _, value = line.partition(":")
        if name.strip().lower() == "x-ratelimit-remaining":
            remaining = int(value.strip())
    status = head.splitlines()[0] if head else ""
    if result.returncode != 0:
        if missing_ok and (" 404" in status or " 422" in status):
            return None
        raise CourseFailure(f"gh-failed:{arguments[0]}:{status}:{body[:200]}")
    if remaining is not None and remaining < floor:
        raise CourseFailure(f"rate-limit-below-floor:{remaining}")
    LAST_REMAINING[0] = remaining if remaining is not None else LAST_REMAINING[0]
    return json.loads(body) if body.strip() else None


LAST_REMAINING: list[int | None] = [None]


def paged(path: str, floor: int) -> list[dict]:
    rows: list[dict] = []
    for page in range(1, 11):
        got = gh([f"{path}{'&' if '?' in path else '?'}per_page=100&page={page}"], floor)
        rows += got
        if len(got) < 100:
            break
    return rows


def lines(pushed: bool) -> str:
    rows = [f"int review_line_{line} = {20 + line};\n" for line in range(1, 9)]
    if pushed:
        rows[4] = "int review_line_5 = 905;\n"
        del rows[7]
        rows.insert(0, "int review_line_0 = 900;\n")
    return "".join(rows)


def state_path(work: Path) -> Path:
    return work / "tour-update-live.json"


def load(work: Path) -> dict:
    path = state_path(work)
    if not path.is_file():
        raise CourseFailure(f"no-course-here:{path}:run open first")
    return json.loads(path.read_text())


def save(work: Path, state: dict) -> None:
    work.mkdir(parents=True, exist_ok=True)
    state_path(work).write_text(json.dumps(state, indent=2) + "\n")


def identity(floor: int) -> dict:
    owner = gh(["user"], floor)
    if owner["login"] != OWNER:
        raise CourseFailure(f"unexpected-identity:the active gh account must be {OWNER}")
    return owner


def open_pull(work: Path, floor: int) -> dict:
    if state_path(work).exists():
        raise CourseFailure(f"course-already-open:{state_path(work)}:run close, or use another --work")
    identity(floor)
    stamp = time.strftime("%Y%m%d-%H%M%S") + "-" + secrets.token_hex(3)
    branch = f"bpr-tour-update-{stamp}"
    folder = f"tour-update-course/{stamp}"
    main_sha = gh([f"{REPO}/git/ref/heads/main"], floor)["object"]["sha"]
    gh([f"{REPO}/git/refs", "--method", "POST"], floor, {"ref": f"refs/heads/{branch}", "sha": main_sha})
    state = {"branch": branch, "folder": folder, "base": main_sha}
    save(work, state)
    for name, text in (("review.cpp", lines(False)), ("secondary.cpp", lines(False).replace("review", "secondary"))):
        put = gh([f"{REPO}/contents/{folder}/{name}", "--method", "PUT"], floor,
                 {"message": f"Tour update course: {name}", "branch": branch, "content": base64.b64encode(text.encode()).decode()})
        state[name] = put["content"]["sha"]
        state["head"] = put["commit"]["sha"]
    pull = gh([f"{REPO}/pulls", "--method", "POST"], floor,
              {"title": f"Tour update course {stamp}", "head": branch, "base": "main",
               "body": "Made by tests/end_to_end/tour_update_live_course.py to check a published tour's update after a push. "
                       "It is closed and its branch deleted when the course ends; do not merge it."})
    state["pull"] = pull["number"]
    state["url"] = pull["html_url"]
    save(work, state)
    print(f"tour-update-live:pull:{pull['number']}:{pull['html_url']}")
    print(f"tour-update-live:files:{folder}/review.cpp:{folder}/secondary.cpp")
    return state


def own_comments(state: dict, floor: int) -> list[dict]:
    return [row for row in paged(f"{REPO}/pulls/{state['pull']}/comments", floor) if row["user"]["login"] == OWNER]


def describe(row: dict) -> dict:
    return {"id": row["id"], "path": row["path"], "line": row["line"], "start_line": row["start_line"], "original_line": row["original_line"],
            "original_start_line": row["original_start_line"], "commit": row["commit_id"], "original_commit": row["original_commit_id"],
            "review": row["pull_request_review_id"], "body": row["body"]}


def push(work: Path, floor: int, fewest: int) -> dict:
    state = load(work)
    if "pushed" in state:
        raise CourseFailure("already-pushed")
    identity(floor)
    before = [describe(row) for row in own_comments(state, floor)]
    on_file = [row for row in before if row["path"] == f"{state['folder']}/review.cpp"]
    if len(on_file) < fewest:
        raise CourseFailure(f"tour-not-published:found {len(on_file)} of your comments on review.cpp; publish the tour first (or pass --fewest)")
    state["before"] = before
    put = gh([f"{REPO}/contents/{state['folder']}/review.cpp", "--method", "PUT"], floor,
             {"message": "Tour update course: move, edit and remove toured lines", "branch": state["branch"], "sha": state["review.cpp"],
              "content": base64.b64encode(lines(True).encode()).decode()})
    state["pushed"] = put["commit"]["sha"]
    save(work, state)
    print(f"tour-update-live:pushed:{state['pushed'][:7]}")
    # GitHub places the comments again a moment after the push.
    after: list[dict] = []
    for _ in range(10):
        after = [describe(row) for row in own_comments(state, floor)]
        pull = gh([f"{REPO}/pulls/{state['pull']}"], floor)
        if pull["head"]["sha"] == state["pushed"] and all(row["commit"] == state["pushed"] or row["line"] is None for row in after if row["path"].endswith("/review.cpp")):
            break
        time.sleep(2)
    state["after"] = after
    save(work, state)
    for row in after:
        was = f"{row['original_start_line'] or row['original_line']}-{row['original_line']}"
        now = "outdated, no line" if row["line"] is None else f"{row['start_line'] or row['line']}-{row['line']} at {row['commit'][:7]}"
        print(f"tour-update-live:comment:{row['id']}:{row['path'].rsplit('/', 1)[-1]}:was {was}:now {now}")
    return state


def check(work: Path, floor: int, exact: bool = False) -> None:
    state = load(work)
    if "pushed" not in state:
        raise CourseFailure("not-pushed-yet")
    identity(floor)
    failures: list[str] = []
    now = {row["id"]: describe(row) for row in own_comments(state, floor)}
    earlier = state.get("after", [])
    for row in earlier:
        kept = now.get(row["id"])
        if kept is None:
            failures.append(f"an earlier comment is gone: {row['id']}")
        elif not kept["body"].strip():
            failures.append(f"an earlier comment was emptied: {row['id']}")
    known = {row["id"] for row in earlier}
    new = [row for row in now.values() if row["id"] not in known]
    if not new:
        failures.append("no stop was published again: nothing new stands on the pull request")
    for row in new:
        if row["original_commit"] != state["pushed"]:
            failures.append(f"a new comment was not written at the pushed head: {row['id']} at {row['original_commit'][:7]}")
        if row["line"] is None:
            failures.append(f"a new comment has no line: {row['id']}")
    continued = [row for row in earlier if "Continued at" in now.get(row["id"], {}).get("body", "")]
    if new and not continued:
        failures.append("no earlier comment says where its stop continues")
    reviews = [row for row in paged(f"{REPO}/pulls/{state['pull']}/reviews", floor) if row["user"]["login"] == OWNER]
    pending = [row for row in reviews if row["state"] == "PENDING"]
    if pending:
        failures.append(f"{len(pending)} review is left pending on GitHub")
    updates = {row["review"] for row in new}
    if new and len(updates) != 1:
        failures.append(f"the update's new stops are in {len(updates)} reviews, not one")
    for review in reviews:
        if review["id"] in updates and review["state"] != "COMMENTED":
            failures.append(f"the update's review is {review['state']}, not submitted")
    if exact:
        # The application's own course: stop 2 kept at its new place, stop 3
        # given the file's last line, stop 1 left to GitHub.
        places = sorted((row["start_line"] or row["line"], row["line"]) for row in new)
        if places != [(6, 7), (8, 8)]:
            failures.append(f"the update's stops stand on {places}, not lines 6-7 and 8")
        written = {row["original_line"]: row for row in earlier}
        for line in (6, 8):
            if written.get(line) is None or written[line]["id"] not in {row["id"] for row in continued}:
                failures.append(f"the earlier comment written on line {line} does not say where its stop continues")
        if written.get(3) is not None and "Continued at" in now.get(written[3]["id"], {}).get("body", ""):
            failures.append("the stop whose lines only moved was published again")
    state["checked"] = {"new": new, "continued": [row["id"] for row in continued], "failures": failures}
    save(work, state)
    print(f"tour-update-live:earlier:{len(earlier)}:kept:{sum(1 for row in earlier if row['id'] in now)}:continued:{len(continued)}:new:{len(new)}:reviews:{len(updates)}")
    for row in new:
        print(f"tour-update-live:new:{row['id']}:{row['path'].rsplit('/', 1)[-1]}:{row['start_line'] or row['line']}-{row['line']} at {row['commit'][:7]}")
    if failures:
        raise CourseFailure("update-not-as-expected:" + "; ".join(failures))
    print("tour-update-live:update:OK")


def close(work: Path, floor: int) -> None:
    path = state_path(work)
    if not path.is_file():
        print("tour-update-live:nothing-open")
        return
    state = json.loads(path.read_text())
    if "pull" in state:
        gh([f"{REPO}/pulls/{state['pull']}", "--method", "PATCH"], floor, {"state": "closed"})
    gh([f"{REPO}/git/refs/heads/{state['branch']}", "--method", "DELETE"], floor, missing_ok=True)
    path.rename(path.with_name(f"closed-{state['branch']}.json"))
    print(f"tour-update-live:closed:{state['branch']}")


def rehearse(work: Path, floor: int) -> None:
    state = open_pull(work, floor)
    try:
        file = f"{state['folder']}/review.cpp"
        comments = []
        for first, last, what in STOPS:
            comment = {"path": file, "side": "RIGHT", "line": last, "body": f"Stand-in tour stop: lines {first}-{last}, which the push leaves {what}."}
            if first != last:
                comment["start_line"] = first
                comment["start_side"] = "RIGHT"
            comments.append(comment)
        review = gh([f"{REPO}/pulls/{state['pull']}/reviews", "--method", "POST"], floor,
                    {"commit_id": state["head"], "event": "COMMENT", "body": "Stand-in for a published tour (tour update course rehearsal).", "comments": comments})
        print(f"tour-update-live:stand-in-review:{review['id']}:{review['state']}")
        state = push(work, floor, len(STOPS))
        by_line = {row["original_line"]: row for row in state["after"] if row["path"] == file}
        failures: list[str] = []
        moved, changed, gone = by_line.get(3), by_line.get(6), by_line.get(8)
        if moved is None or changed is None or gone is None:
            raise CourseFailure(f"stand-in-comments-missing:{sorted(by_line)}")
        if moved["line"] != 4 or moved["start_line"] != 3 or moved["commit"] != state["pushed"]:
            failures.append(f"the comment on lines that only moved did not follow them one line down: {moved}")
        for name, row in (("edited", changed), ("removed", gone)):
            if row["line"] is not None:
                failures.append(f"the comment on the {name} line was not left outdated: {row}")
            if row["original_commit"] != state["head"]:
                failures.append(f"the comment on the {name} line is not kept where it was written: {row}")
        if changed["original_start_line"] != 5 or changed["original_line"] != 6 or gone["original_line"] != 8:
            failures.append("an outdated comment lost the lines it was written on")
        if failures:
            raise CourseFailure("github-did-otherwise:" + "; ".join(failures))
        print("tour-update-live:github-as-the-fixture-serves-it:moved follows one line down; edited and removed are outdated where written")
    finally:
        close(work, floor)
    print(f"tour-update-live:rate-remaining:{LAST_REMAINING[0]}")
    print("tour-update-live:rehearsal:OK")


def app(work: Path, floor: int, tool: Path) -> None:
    if not tool.is_file():
        raise CourseFailure(f"no-tool:{tool}:build test_live_second_account_course")
    state = open_pull(work, floor)
    root = work / "app"
    root.mkdir()
    log_path = work / "app.log"
    try:
        with log_path.open("w", encoding="utf-8") as log:
            process = subprocess.Popen([str(tool), "--course", "tour-update", "--root", str(root), "--pull", str(state["pull"]),
                                        "--path", f"{state['folder']}/review.cpp"],
                                       stdout=log, stderr=subprocess.STDOUT, env=dict(environment(), QT_QPA_PLATFORM="offscreen"))
            try:
                pushed = False
                deadline = time.monotonic() + 1500
                while process.poll() is None:
                    if time.monotonic() > deadline:
                        raise CourseFailure("the application's course did not end")
                    if not pushed and (root / "at-push").exists():
                        state = push(work, floor, len(STOPS))
                        by_line = {row["original_line"]: row for row in state["after"]}
                        if sorted(by_line) != [3, 6, 8] or by_line[3]["line"] != 4 or by_line[6]["line"] is not None or by_line[8]["line"] is not None:
                            raise CourseFailure(f"github-did-otherwise-to-the-published-tour:{state['after']}")
                        (root / "go-push").write_text(state["pushed"] + "\n")
                        pushed = True
                    time.sleep(1)
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=30)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
        text = log_path.read_text(encoding="utf-8", errors="replace")
        for line in text.splitlines():
            if line.startswith(("tour-update:", "checkpoint:", "login:", "timeout:", "live-second-account-course:")):
                print(f"tour-update-live:app:{line[:600]}")
        if process.returncode != 0 or "live-second-account-course:tour-update:pass" not in text:
            raise CourseFailure(f"the application's course failed:{log_path}")
        check(work, floor, exact=True)
    finally:
        close(work, floor)
    print(f"tour-update-live:rate-remaining:{LAST_REMAINING[0]}")
    print("tour-update-live:app:OK")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("rehearse", "open", "push", "check", "close", "app"))
    parser.add_argument("--tool", type=Path, help="app: the built live_second_account_course")
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--rate-floor", type=int, default=500)
    parser.add_argument("--fewest", type=int, default=1, help="push: the fewest of your comments on review.cpp that count as a published tour")
    options = parser.parse_args()
    if not options.work.is_absolute():
        raise CourseFailure("the --work path must be absolute")
    floor = options.rate_floor
    if options.command == "rehearse":
        rehearse(options.work, floor)
    elif options.command == "app":
        if options.tool is None or not options.tool.is_absolute():
            raise CourseFailure("app needs --tool with an absolute path")
        app(options.work, floor, options.tool)
    elif options.command == "open":
        open_pull(options.work, floor)
        print("tour-update-live:next:publish a tour on this pull request with stops on review.cpp lines 2-3, 5-6 and 8, then run push")
    elif options.command == "push":
        push(options.work, floor, options.fewest)
        print("tour-update-live:next:refresh the pull request in the application, decide the listed stops, press Publish update, then run check")
    elif options.command == "check":
        check(options.work, floor)
    else:
        close(options.work, floor)
    if options.command not in ("rehearse", "app"):
        print(f"tour-update-live:rate-remaining:{LAST_REMAINING[0]}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except CourseFailure as failure:
        print(f"tour-update-live:FAILED:{failure}")
        sys.exit(1)
