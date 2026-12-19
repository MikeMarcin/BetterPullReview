#!/usr/bin/env python3
"""[[BPR-2680]]. Publishing a tour over a review left pending, on GitHub itself.

Run by hand, never by CTest. MikeMarcin/BPR-Test is a constant, not an
argument; nothing else is touched. The owner, 2026-12-18, of the banner that
only said a review was unsent: "It tells me a problem but not how to fix it."

GitHub keeps one pending review per person on a pull request, and a tour is
published as a review, so a review the author started on the website and
never sent keeps the tour from being published. This course makes that
state and has the application get out of it both ways.

    python3 /abs/tests/end_to_end/tour_leftover_live_course.py discard --work /abs/scratch/tour-leftover-discard \\
        --tool /abs/build/dev/tests/end_to_end/live_second_account_course
    python3 /abs/tests/end_to_end/tour_leftover_live_course.py submit --work /abs/scratch/tour-leftover-submit \\
        --tool /abs/build/dev/tests/end_to_end/live_second_account_course

Each command, with its own `--work` (one pull request a directory):

1. opens a pull request as `tour_update_live_course.py` does (two files of
   eight numbered lines);
2. leaves the author a pending review on it through `gh`: two comments on
   `secondary.cpp`, no summary, never submitted;
3. runs the shipped composition offscreen (`live_second_account_course
   --course tour-update` with `BPR_LIVE_TOUR_LEFTOVER` set): it writes and
   accepts three stops, presses Publish, meets the banner, and discards the
   review (answering the question) or submits it through the banner's own
   buttons; the same publication then goes on;
4. reads GitHub back. After `discard`: the pending review and both its
   comments are gone, and the tour is the author's one review, submitted,
   with its three stops. After `submit`: the review is submitted as a
   comment review with no summary and both comments standing, and the tour
   is a second review, submitted, with its three stops. Either way no review
   is left pending;
5. closes the pull request and deletes its branch, whatever happened.

Every `gh` call reads `X-RateLimit-Remaining` and the course stops below
`--rate-floor`. It acts as the active `gh` account, which must be the
repository's owner, and never switches accounts or reads a token.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import time
from pathlib import Path

if sys.version_info < (3, 13):
    sys.exit(f"Python 3.13 or newer is required; found {sys.version.split()[0]} at {sys.executable}")

sys.path.insert(0, str(Path(__file__).resolve().parent))

import tour_update_live_course as base  # noqa: E402  (the same pull request, files and gh discipline)

LEFT = ("nit: this name hides what it counts", "Why is the limit 8 here?")


def own_reviews(state: dict, floor: int) -> list[dict]:
    return [row for row in base.paged(f"{base.REPO}/pulls/{state['pull']}/reviews", floor) if row["user"]["login"] == base.OWNER]


def leave_pending(state: dict, floor: int) -> dict:
    file = f"{state['folder']}/secondary.cpp"
    comments = [{"path": file, "side": "RIGHT", "line": 2 + 3 * index, "body": body} for index, body in enumerate(LEFT)]
    review = base.gh([f"{base.REPO}/pulls/{state['pull']}/reviews", "--method", "POST"], floor, {"commit_id": state["head"], "comments": comments})
    if review["state"] != "PENDING":
        raise base.CourseFailure(f"the stand-in review is {review['state']}, not pending")
    held = base.gh([f"{base.REPO}/pulls/{state['pull']}/reviews/{review['id']}/comments?per_page=100"], floor)
    if sorted(row["body"] for row in held) != sorted(LEFT):
        raise base.CourseFailure(f"the pending review does not hold its two comments: {[row['body'] for row in held]}")
    print(f"tour-leftover-live:pending-review:{review['id']}:{len(held)} comments, no summary")
    return review


def check(state: dict, leftover: dict, choice: str, floor: int) -> None:
    failures: list[str] = []
    reviews = own_reviews(state, floor)
    for row in reviews:
        print(f"tour-leftover-live:review:{row['id']}:{row['state']}:body {len(row['body'])} bytes")
    pending = [row for row in reviews if row["state"] == "PENDING"]
    if pending:
        failures.append(f"{len(pending)} review is left pending on GitHub")
    comments = [row for row in base.paged(f"{base.REPO}/pulls/{state['pull']}/comments", floor) if row["user"]["login"] == base.OWNER]
    theirs = [row for row in comments if row["pull_request_review_id"] == leftover["id"]]
    tours = [row for row in reviews if row["id"] != leftover["id"]]
    if len(tours) != 1 or tours[0]["state"] != "COMMENTED":
        failures.append(f"the tour is not one submitted review: {[(row['id'], row['state']) for row in tours]}")
    else:
        stops = [row for row in comments if row["pull_request_review_id"] == tours[0]["id"]]
        places = sorted((row["start_line"] or row["line"], row["line"]) for row in stops)
        if places != [(2, 3), (5, 6), (8, 8)] or any(not row["path"].endswith("/review.cpp") for row in stops):
            failures.append(f"the tour's stops stand on {places}, not review.cpp lines 2-3, 5-6 and 8")
        if "Review tour" not in tours[0]["body"]:
            failures.append("the tour's review does not carry its route")
    kept = next((row for row in reviews if row["id"] == leftover["id"]), None)
    if choice == "discard":
        if kept is not None:
            failures.append(f"the discarded review is still listed as {kept['state']}")
        if theirs:
            failures.append(f"{len(theirs)} of the discarded review's comments still stand")
        if base.gh([f"{base.REPO}/pulls/{state['pull']}/reviews/{leftover['id']}"], floor, missing_ok=True) is not None:
            failures.append("the discarded review can still be read")
    else:
        if kept is None or kept["state"] != "COMMENTED":
            failures.append(f"the submitted review is {kept['state'] if kept else 'gone'}, not a comment review")
        elif kept["body"]:
            failures.append("the submitted review gained a summary it did not have")
        if sorted(row["body"] for row in theirs) != sorted(LEFT):
            failures.append(f"the submitted review's comments are not the two it held: {[row['body'] for row in theirs]}")
    print(f"tour-leftover-live:{choice}:reviews:{len(reviews)}:pending:{len(pending)}:leftover-comments:{len(theirs)}:tour-reviews:{len(tours)}")
    if failures:
        raise base.CourseFailure("github-not-as-expected:" + "; ".join(failures))
    print(f"tour-leftover-live:{choice}:github:OK")


def run(choice: str, work: Path, floor: int, tool: Path) -> None:
    if not tool.is_file():
        raise base.CourseFailure(f"no-tool:{tool}:build test_live_second_account_course")
    state = base.open_pull(work, floor)
    root = work / "app"
    root.mkdir()
    log_path = work / "app.log"
    try:
        leftover = leave_pending(state, floor)
        with log_path.open("w", encoding="utf-8") as log:
            process = subprocess.Popen([str(tool), "--course", "tour-update", "--root", str(root), "--pull", str(state["pull"]),
                                        "--path", f"{state['folder']}/review.cpp"],
                                       stdout=log, stderr=subprocess.STDOUT,
                                       env=dict(base.environment(), QT_QPA_PLATFORM="offscreen", BPR_LIVE_TOUR_LEFTOVER=choice))
            try:
                deadline = time.monotonic() + 1500
                while process.poll() is None:
                    if time.monotonic() > deadline:
                        raise base.CourseFailure("the application's course did not end")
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
                print(f"tour-leftover-live:app:{line[:900]}")
        if process.returncode != 0 or "live-second-account-course:tour-update:pass" not in text:
            raise base.CourseFailure(f"the application's course failed:{log_path}")
        check(state, leftover, choice, floor)
    finally:
        # A review still pending would outlive the pull request's closing.
        try:
            for row in own_reviews(state, floor):
                if row["state"] == "PENDING":
                    base.gh([f"{base.REPO}/pulls/{state['pull']}/reviews/{row['id']}", "--method", "DELETE"], floor, missing_ok=True)
                    print(f"tour-leftover-live:cleanup:deleted pending review {row['id']}")
        finally:
            base.close(work, floor)
    print(f"tour-leftover-live:rate-remaining:{base.LAST_REMAINING[0]}")
    print(f"tour-leftover-live:{choice}:OK")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("discard", "submit"))
    parser.add_argument("--tool", required=True, type=Path, help="the built live_second_account_course")
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--rate-floor", type=int, default=500)
    options = parser.parse_args()
    if not options.work.is_absolute() or not options.tool.is_absolute():
        raise base.CourseFailure("the --work and --tool paths must be absolute")
    run(options.command, options.work, options.rate_floor, options.tool)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except base.CourseFailure as failure:
        print(f"tour-leftover-live:FAILED:{failure}")
        sys.exit(1)
