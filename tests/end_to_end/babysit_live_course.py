#!/usr/bin/env python3
"""RFC-BPR-0138 ([[BPR-2554]]): babysitting a real pull request of mine on
MikeMarcin/BPR-Test (github.com), with no human step.

Opt-in and run by hand on macOS; never a registered ctest row. It spends the
active `gh` account's rate limit and the test account's (MikeMarcinTest, by
`gh auth token --user MikeMarcinTest` per command; never `gh auth switch`).

What it does:

1. Opens a disposable pull request on `main` as the active account (the
   author babysitting is offered to): one new file, PREFIX/watch.txt.
2. Runs `live_second_account_course --course babysit` offscreen, signed in
   through the active `gh` account. The course presses Babysit, whose first
   read raises nothing, and stops at each checkpoint:
   - `at-failed`: this script posts a failing `bpr-required-check` status
     (the context `main`'s protection requires) on the head;
   - `at-reviewed`: the test account requests changes with three review
     comments in one review;
   - `at-approved`: the check passes and the test account approves.
   After each the course waits for the host's next read at its own cadence
   (60 seconds while a check runs, 300 otherwise) and writes what was
   decided into DIR/babysit.jsonl.
3. Checks the decisions against RFC-BPR-0138's table and writes
   DIR/evidence.json.
4. With `--cleanup`, closes the pull request and deletes its branch.

It reads `X-RateLimit-Remaining` from every response and stops below
`--minimum-rate` (default 500). Nothing outside MikeMarcin/BPR-Test is
touched, and the course itself writes nothing to GitHub.
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import make_contained_temporary_directory  # noqa: E402

REPOSITORY = "MikeMarcin/BPR-Test"
TEST_ACCOUNT = "MikeMarcinTest"
REQUIRED_CHECK = "bpr-required-check"
REMAINING: list[int] = []
MINIMUM = [500]


def api(method: str, path: str, body: dict | None = None, expect: tuple[int, ...] = (200, 201), token: str | None = None) -> tuple[int, object]:
    command = ["gh", "api", "-i", "-X", method, path]
    if body is not None:
        command += ["--input", "-"]
    environment = dict(os.environ)
    if token is not None:
        environment["GH_TOKEN"] = token
    result = subprocess.run(command, input=json.dumps(body) if body is not None else None, capture_output=True, text=True, env=environment)
    raw = result.stdout
    head, _, payload = raw.partition("\r\n\r\n")
    if not payload and "\n\n" in raw:
        head, _, payload = raw.partition("\n\n")
    lines = head.splitlines()
    status = int(lines[0].split()[1]) if lines and lines[0].startswith("HTTP/") else -1
    for line in lines[1:]:
        name, _, value = line.partition(":")
        if name.strip().lower() == "x-ratelimit-remaining" and token is None:
            REMAINING.append(int(value.strip()))
    data = json.loads(payload) if payload.strip() else None
    if status not in expect:
        raise SystemExit(f"{method} {path}: HTTP {status}: {payload[:400]} {result.stderr[:200]}")
    if REMAINING and REMAINING[-1] < MINIMUM[0]:
        raise SystemExit(f"rate limit low: {REMAINING[-1]} remaining")
    return status, data


def check(steps: dict[str, dict]) -> list[str]:
    """What RFC-BPR-0138's table says each step decides; empty when it holds."""
    problems = []

    def entries(step: str, kind: str | None = None) -> list[dict]:
        log = steps.get(step, {}).get("log", [])
        before = len(steps.get(previous[step], {}).get("log", [])) if previous.get(step) else 0
        return [e for e in log[before:] if kind is None or e["kind"] == kind]

    previous = {"babysat": None, "failed": "babysat", "reviewed": "failed", "approved": "reviewed"}
    for step in previous:
        if step not in steps:
            problems.append(f"no report for {step}")
    if problems:
        return problems
    if steps["babysat"]["raised"] != 0 or entries("babysat", "raise"):
        problems.append("the first read raised")
    if steps["babysat"]["reads"] < 1 or steps["babysat"]["read_at"] == 0:
        problems.append("Babysit did not read at once")
    for step in ("failed", "reviewed", "approved"):
        since = steps[step]["since_previous_read"]
        if not 0 < since <= 330:
            problems.append(f"{step}: the read came {since} s after the previous one, not within a cycle")
    raised = entries("failed", "raise")
    if len(raised) != 1 or REQUIRED_CHECK not in raised[0]["text"]:
        problems.append(f"a failing required check raises once: {raised}")
    title = steps["failed"].get("notification_title", "")
    if not title.startswith("#") or "Babysat" in title:
        problems.append(f"the raise is titled by number and title: {title!r}")
    raised = entries("reviewed", "raise")
    if len(raised) != 1:
        problems.append(f"three comments and a change request in one round raise once: {raised}")
    if not entries("approved"):
        problems.append("the approval and the passing check left no entry")
    section = steps["failed"].get("section")
    if not section or not section.get("unseen") or not section.get("raised"):
        problems.append(f"Home's Babysitting line marks the unseen raise: {section}")
    stopped = steps.get("stopped")
    if stopped is None or (stopped.get("babysat") and stopped.get("log", [{}])[-1].get("kind") != "lifecycle"):
        problems.append("Stop Babysitting did not end it")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--course", required=True, type=Path, help="build/dev/tests/end_to_end/live_second_account_course")
    parser.add_argument("--root", type=Path, help="a directory for the run, made here (it must not exist); default: a new private temporary directory")
    parser.add_argument("--minimum-rate", type=int, default=500)
    parser.add_argument("--cleanup", action="store_true")
    arguments = parser.parse_args()
    MINIMUM[0] = arguments.minimum_rate
    if arguments.root is None:
        root = make_contained_temporary_directory(prefix="babysit-live-").resolve()
    else:
        root = arguments.root.resolve()
        root.mkdir(mode=0o700)  # refuses a root that is already there
    os.chmod(root, 0o700)
    print(f"root: {root}", flush=True)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    prefix = f"babysit-live-{stamp}"
    path = f"{prefix}/watch.txt"
    branch = f"{prefix}/head"

    _, main_ref = api("GET", f"repos/{REPOSITORY}/git/ref/heads/main")
    root_sha = main_ref["object"]["sha"]
    _, root_commit = api("GET", f"repos/{REPOSITORY}/git/commits/{root_sha}")
    body = "".join(f"line {n}: babysitting watches this pull request\n" for n in range(1, 21))
    _, tree = api("POST", f"repos/{REPOSITORY}/git/trees", {"base_tree": root_commit["tree"]["sha"], "tree": [{"path": path, "mode": "100644", "type": "blob", "content": body}]})
    _, made = api("POST", f"repos/{REPOSITORY}/git/commits", {"message": f"{prefix}: a file to watch", "tree": tree["sha"], "parents": [root_sha]})
    head = made["sha"]
    api("POST", f"repos/{REPOSITORY}/git/refs", {"ref": f"refs/heads/{branch}", "sha": head})
    _, pull = api("POST", f"repos/{REPOSITORY}/pulls", {
        "title": f"Babysit live course {stamp}",
        "head": branch, "base": "main",
        "body": "Disposable pull request for the babysitting live course (RFC-BPR-0138). Closed by the course.",
    })
    number = pull["number"]
    # Never printed or logged; used per command for the test account.
    token = subprocess.run(["gh", "auth", "token", "--user", TEST_ACCOUNT], capture_output=True, text=True, check=True).stdout.strip()
    print(f"prepared: #{number} head={head} remaining={REMAINING[-1]}", flush=True)

    command = [str(arguments.course), "--course", "babysit", "--root", str(root), "--pull", str(number)]
    environment = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    log = (root / "course.log").open("w")
    process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=environment)
    print(f"course pid {process.pid}", flush=True)
    done: set[str] = set()
    try:
        while process.poll() is None:
            if "failed" not in done and (root / "at-failed").exists():
                api("POST", f"repos/{REPOSITORY}/statuses/{head}", {"state": "failure", "context": REQUIRED_CHECK, "description": "Babysit live course: failing on purpose"})
                done.add("failed")
                (root / "go-failed").write_text("failure\n")
                print("posted a failing required check", flush=True)
            if "reviewed" not in done and (root / "at-reviewed").exists():
                api("POST", f"repos/{REPOSITORY}/pulls/{number}/reviews", {
                    "commit_id": head, "event": "REQUEST_CHANGES", "body": "Babysit live course: a round of comments.",
                    "comments": [{"path": path, "line": line, "side": "RIGHT", "body": f"Comment {i} of the round."} for i, line in enumerate((3, 9, 15), start=1)],
                }, token=token)
                done.add("reviewed")
                (root / "go-reviewed").write_text("changes requested\n")
                print("the test account requested changes with three comments", flush=True)
            if "approved" not in done and (root / "at-approved").exists():
                api("POST", f"repos/{REPOSITORY}/statuses/{head}", {"state": "success", "context": REQUIRED_CHECK, "description": "Babysit live course: passing"})
                api("POST", f"repos/{REPOSITORY}/pulls/{number}/reviews", {"commit_id": head, "event": "APPROVE", "body": "Babysit live course: approved."}, token=token)
                done.add("approved")
                (root / "go-approved").write_text("approved\n")
                print("the check passed and the test account approved", flush=True)
            time.sleep(1)
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=60)
        log.close()
    print(f"course exit {process.returncode}", flush=True)

    steps: dict[str, dict] = {}
    report = root / "babysit.jsonl"
    if report.exists():
        for line in report.read_text().splitlines():
            if line.strip():
                entry = json.loads(line)
                steps[entry["step"]] = entry
    problems = check(steps)
    _, reviews = api("GET", f"repos/{REPOSITORY}/pulls/{number}/reviews")
    evidence = {
        "course_exit": process.returncode, "number": number, "head": head, "steps": steps, "problems": problems,
        "reviews": [{"user": r["user"]["login"], "state": r["state"]} for r in reviews],
        "rate_remaining": REMAINING[-1] if REMAINING else None,
    }
    (root / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n")
    for step, entry in steps.items():
        print(f"{step}: raised={entry.get('raised')} log={[e['kind'] + ':' + e['text'] for e in entry.get('log', [])]} section={entry.get('section')}", flush=True)
    print("problems: " + (json.dumps(problems) if problems else "none"), flush=True)

    if arguments.cleanup:
        api("PATCH", f"repos/{REPOSITORY}/pulls/{number}", {"state": "closed"})
        api("DELETE", f"repos/{REPOSITORY}/git/refs/heads/{branch}", expect=(204,))
        print(f"closed #{number}; deleted {branch}", flush=True)
    else:
        (root / "leftovers.json").write_text(json.dumps({"pull": number, "branch": branch}) + "\n")
        print(f"left open: #{number}; branch {branch}", flush=True)
    return 0 if process.returncode == 0 and not problems else 1


if __name__ == "__main__":
    sys.exit(main())
