#!/usr/bin/env python3
"""[[BPR-2316]]. The live freshness probe course on MikeMarcin/BPR-Test.

Run by hand, never by CTest. The owner designated MikeMarcin/BPR-Test as the
live GitHub target (2026-10-05); it is a constant here, not an argument. The
driver:

1. makes a branch, a one-file commit and a pull request with a review thread
   on its line 2;
2. runs `reaction_live_course --freshness-baseline` (configure with
   `-DBPR_BUILD_LIVE_REACTION_COURSE=ON`): the shipped full read, then the
   shipped probe, whose stamps must agree, each one's cost printed;
3. after each change below runs `--freshness-probe` against the baseline,
   which must answer as named, and takes a new baseline after a change:
   nothing (unchanged); a pull request comment by the second identity
   (changed); that identity's reaction on it and its edit of it (the gaps the
   card names: reported, not required); the thread resolved by the owner
   (changed); a reply in it by the second identity (changed); a push
   (changed); a commit status on the new head, pending and then success
   (changed each time; BPR-Test runs no CI to finish a check run);
4. closes the pull request and deletes the branch.

The second identity (`MikeMarcinTest`) acts through `GH_TOKEN` in the
child's environment, never printed. Every `gh` call reads
`X-RateLimit-Remaining` and the course stops below `--rate-floor`.

    python3 tests/scripts/freshness_live_course.py \\
        --tool /abs/build/dev/tests/github_contract/reaction_live_course \\
        --work /abs/scratch/freshness-live
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import subprocess
import sys
import time
from pathlib import Path

if sys.version_info < (3, 13):
    sys.exit(f"Python 3.13 or newer is required; found {sys.version.split()[0]} at {sys.executable}")

OWNER = "MikeMarcin"
REPOSITORY = "BPR-Test"
SECOND = "MikeMarcinTest"


class CourseFailure(RuntimeError):
    pass


def environment(second: bool) -> dict[str, str]:
    env = dict(os.environ)
    env.pop("GH_TOKEN", None)
    env.pop("GITHUB_TOKEN", None)
    if second:
        token = subprocess.run(["gh", "auth", "token", "--user", SECOND], capture_output=True, text=True, check=False)
        if token.returncode != 0 or not token.stdout.strip():
            raise CourseFailure("second-identity-token-unavailable")
        env["GH_TOKEN"] = token.stdout.strip()
    return env


def gh(arguments: list[str], floor: int, payload: dict | None = None, second: bool = False) -> object:
    command = ["gh", "api", "-i", *arguments]
    if payload is not None:
        command += ["--input", "-"]
    result = subprocess.run(command, input=None if payload is None else json.dumps(payload), capture_output=True, text=True,
                            check=False, env=environment(second))
    head, _, body = result.stdout.partition("\r\n\r\n")
    if not body:
        head, _, body = result.stdout.partition("\n\n")
    remaining = None
    for line in head.splitlines():
        name, _, value = line.partition(":")
        if name.strip().lower() == "x-ratelimit-remaining":
            remaining = int(value.strip())
    if result.returncode != 0:
        raise CourseFailure(f"gh-failed:{arguments[0]}:{head.splitlines()[0] if head else ''}:{body[:200]}")
    if remaining is not None and remaining < floor:
        raise CourseFailure(f"rate-limit-below-floor:{remaining}")
    return json.loads(body) if body.strip() else None


def run_tool(tool: Path, mode: str, config: Path, output: Path, floor: int) -> str:
    output.mkdir(parents=True, exist_ok=True)
    result = subprocess.run([str(tool), mode, str(config), str(output), str(floor)], capture_output=True, text=True, check=False,
                            env=environment(False))
    sys.stdout.write(result.stdout)
    if result.returncode != 0 or "REACTION_LIVE:OK" not in result.stdout:
        raise CourseFailure(f"tool-{mode}-failed:{result.stderr[-400:]}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tool", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--rate-floor", type=int, default=500)
    options = parser.parse_args()
    if not options.tool.is_absolute() or not options.work.is_absolute():
        raise CourseFailure("paths-must-be-absolute")
    options.work.mkdir(parents=True, exist_ok=True)
    floor = options.rate_floor
    repo = f"repos/{OWNER}/{REPOSITORY}"

    owner = gh(["user"], floor)
    second = gh(["user"], floor, second=True)
    if owner["login"] != OWNER or second["login"] != SECOND:
        raise CourseFailure("unexpected-identities")
    repository = gh([repo], floor)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    branch = f"bpr-freshness-{stamp}"
    path = f"freshness-course/{stamp}.txt"
    main_sha = gh([f"{repo}/git/ref/heads/main"], floor)["object"]["sha"]
    gh([f"{repo}/git/refs", "--method", "POST"], floor, {"ref": f"refs/heads/{branch}", "sha": main_sha})
    pull = None
    answers = options.work / "answers"
    try:
        text = "\n".join(f"Freshness course line {line}." for line in range(1, 6)) + "\n"
        created = gh([f"{repo}/contents/{path}", "--method", "PUT"], floor,
                     {"message": "Freshness course file", "branch": branch, "content": base64.b64encode(text.encode()).decode()})
        pull = gh([f"{repo}/pulls", "--method", "POST"], floor,
                  {"title": f"Freshness course {stamp}", "head": branch, "base": "main",
                   "body": "Made by tests/scripts/freshness_live_course.py; closed and its branch deleted when the course ends."})
        number = pull["number"]
        head = pull["head"]["sha"]
        thread_root = gh([f"{repo}/pulls/{number}/comments", "--method", "POST"], floor,
                         {"body": "Freshness course: a review thread.", "commit_id": head, "path": path, "line": 2, "side": "RIGHT"})
        threads = gh(["graphql", "-f", f"query=query{{repository(owner:\"{OWNER}\",name:\"{REPOSITORY}\"){{pullRequest(number:{number}){{reviewThreads(first:5){{nodes{{id comments(first:1){{nodes{{id}}}}}}}}}}}}}}"], floor)
        thread = next(node["id"] for node in threads["data"]["repository"]["pullRequest"]["reviewThreads"]["nodes"]
                      if node["comments"]["nodes"][0]["id"] == thread_root["node_id"])
        base = {
            "owner": OWNER, "name": REPOSITORY, "number": number,
            "repositoryDatabaseId": repository["id"], "repositoryNode": repository["node_id"],
            "pullRequestDatabaseId": pull["id"], "pullRequestNode": pull["node_id"],
            "actorId": owner["id"], "actorNode": owner["node_id"], "actorLogin": owner["login"],
            # The tool's write session wants a target; the freshness modes
            # write nothing, so the opening head stands for every step.
            "head": head, "base": pull["base"]["sha"], "baseRef": "main", "headRef": branch,
            "stampFile": str(options.work / "baseline-stamp.txt"),
        }
        steps = 0

        def tool(mode: str, step: str, expect: str) -> str:
            nonlocal steps
            steps += 1
            config = options.work / f"{steps:02d}-{step}.json"
            config.write_text(json.dumps(dict(base, step=step, expect=expect)))
            return run_tool(options.tool, mode, config, answers / f"{steps:02d}-{step}", floor)

        def baseline(step: str) -> None:
            # GitHub can move a pull request's update time a few seconds after
            # the change that caused it (seen after a thread reply), so a full
            # read and the probe just after it can straddle that move. The
            # product then rereads once more; the course takes the baseline
            # again, at most three times, and says how often it had to.
            for attempt in range(1, 4):
                try:
                    tool("--freshness-baseline", step, "unchanged")
                    print(f"freshness-live:{step}:baseline-attempts={attempt}")
                    return
                except CourseFailure:
                    if attempt == 3:
                        raise
                    time.sleep(5)

        def probe(step: str, expect: str) -> None:
            output = tool("--freshness-probe", step, expect)
            answer = next((line.split("answer=")[1].split()[0] for line in output.splitlines() if "freshness-probe:" in line and "answer=" in line), "none")
            print(f"freshness-live:{step}:expected={expect}:answered={answer}")

        baseline("opened")
        probe("nothing", "unchanged")
        issue = gh([f"{repo}/issues/{number}/comments", "--method", "POST"], floor, {"body": "Freshness course: a comment by another reviewer."}, second=True)
        time.sleep(2)
        probe("comment", "changed")
        baseline("after-comment")
        gh([f"{repo}/issues/comments/{issue['id']}/reactions", "--method", "POST"], floor, {"content": "heart"}, second=True)
        time.sleep(2)
        probe("reaction", "observe")
        baseline("after-reaction")
        gh([f"{repo}/issues/comments/{issue['id']}", "--method", "PATCH"], floor, {"body": "Freshness course: a comment by another reviewer, edited."}, second=True)
        time.sleep(2)
        probe("comment-edit", "observe")
        baseline("after-comment-edit")
        gh(["graphql", "-f", f"query=mutation{{resolveReviewThread(input:{{threadId:\"{thread}\"}}){{thread{{isResolved}}}}}}"], floor)
        time.sleep(2)
        probe("thread-resolved", "changed")
        baseline("after-resolution")
        gh([f"{repo}/pulls/{number}/comments/{thread_root['id']}/replies", "--method", "POST"], floor, {"body": "Freshness course: a reply."}, second=True)
        time.sleep(2)
        probe("thread-reply", "changed")
        baseline("after-reply")
        pushed = gh([f"{repo}/contents/{path}", "--method", "PUT"], floor,
                    {"message": "Freshness course push", "branch": branch, "sha": created["content"]["sha"],
                     "content": base64.b64encode((text + "Pushed.\n").encode()).decode()})
        time.sleep(2)
        probe("push", "changed")
        baseline("after-push")
        # A check that starts and then finishes. BPR-Test runs no CI, so a
        # commit status on the head stands for one: a new context, then the
        # same context's success.
        status = f"{repo}/statuses/{pushed['commit']['sha']}"
        gh([status, "--method", "POST"], floor, {"state": "pending", "context": "bpr-freshness-course"})
        time.sleep(2)
        probe("status-pending", "changed")
        baseline("after-status-pending")
        gh([status, "--method", "POST"], floor, {"state": "success", "context": "bpr-freshness-course"})
        time.sleep(2)
        probe("status-success", "changed")
        print(f"freshness-live:pull:{number}")
    finally:
        if pull is not None:
            gh([f"{repo}/pulls/{pull['number']}", "--method", "PATCH"], floor, {"state": "closed"})
        gh([f"{repo}/git/refs/heads/{branch}", "--method", "DELETE"], floor)
        print(f"freshness-live:cleaned:{branch}")
    print("freshness-live:OK")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except CourseFailure as failure:
        print(f"freshness-live:FAILED:{failure}")
        sys.exit(1)
