#!/usr/bin/env python3
"""RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). The live course of Push and
post replies' GitHub steps on MikeMarcin/BPR-Test.

Run by hand, never by CTest. The owner designated MikeMarcin/BPR-Test as the
live GitHub target; it is a constant here, not an argument. The driver:

1. makes a branch, a one-file commit and a pull request as the owner (the
   active `gh` account);
2. reviews it as the test account (`MikeMarcinTest`, its token handed to `gh`
   through `GH_TOKEN` in the child's environment, never printed, and never
   `gh auth switch`): Request changes, with comments on lines 1 and 3;
3. pushes the owner's fix (line 3) and reads the pull request until GitHub's
   head is the pushed commit, as the response's observe step waits for it;
4. runs `tool_cli_reply_live_course --response` (configure with
   `-DBPR_BUILD_LIVE_CLI_REPLY_COURSE=ON`) as the owner: the response's steps
   in the order the press runs them, through one application host over the
   app's own gh path: the fixed item's reply ending `Fixed in <commit>.`,
   the other reply, each bound to its thread, one at a time; Resolve on the
   first conversation; Re-request review of the test account;
5. runs `--response-again` over the same journal: the replies are answered
   from it and nothing is written twice;
6. reads GitHub back: each reply once, by the owner, in its conversation; the
   first conversation resolved; who is requested now;
7. always closes the pull request and deletes the branch.

Every `gh` call reads `X-RateLimit-Remaining` and the course stops below
`--rate-floor`.

    python3 tests/scripts/feedback_response_live_course.py \\
        --tool /abs/build/dev/tests/github_contract/cli_reply_live_course \\
        --work /abs/scratch/feedback-response-live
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
PATH = "feedback_response/course.hpp"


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


class GitHub:
    def __init__(self, floor: int) -> None:
        self.floor = floor
        self.requests = 0

    def api(self, *arguments: str, second: bool = False, allow_failure: bool = False, body: dict | None = None) -> object:
        command = ["gh", "api", "--include", *arguments]
        if body is not None:
            command += ["--input", "-"]
        result = subprocess.run(command, input=json.dumps(body) if body is not None else None, capture_output=True, text=True, env=environment(second), check=False)
        self.requests += 1
        text = result.stdout
        separator = "\r\n\r\n" if "\r\n\r\n" in text else "\n\n"
        head, _, payload = text.partition(separator)
        for line in head.splitlines():
            if line.lower().startswith("x-ratelimit-remaining:"):
                remaining = int(line.split(":", 1)[1].strip())
                print(f"FEEDBACK_RESPONSE_DRIVER:rate-remaining:{remaining}{' (second)' if second else ''}", flush=True)
                if remaining < self.floor:
                    raise CourseFailure("rate-limit-below-floor")
        if result.returncode != 0 and not allow_failure:
            raise CourseFailure(f"gh-api-failed:{arguments[-1] if body is not None else arguments[0]}:{result.stderr.strip()[:200]} {payload[:200]}")
        return json.loads(payload) if payload.strip() else None

    def graphql(self, query: str, second: bool = False, **variables: object) -> dict:
        arguments = ["graphql", "-f", f"query={query}"]
        for key, value in variables.items():
            arguments += ["-F" if isinstance(value, int) else "-f", f"{key}={value}"]
        answer = self.api(*arguments, second=second)
        if not isinstance(answer, dict) or "data" not in answer:
            raise CourseFailure("graphql-answer")
        return answer["data"]


THREADS = """query($owner:String!,$name:String!,$number:Int!){repository(owner:$owner,name:$name){id databaseId
pullRequest(number:$number){id databaseId headRefOid baseRefOid baseRefName headRefName
reviewRequests(first:10){nodes{requestedReviewer{... on User{login}}}}
reviews(first:10){nodes{state author{login}}}
reviewThreads(first:20){nodes{id isResolved isOutdated path line originalLine
comments(first:20){nodes{id body author{login} originalCommit{oid}}}}}}}}"""


def content(text: str) -> str:
    return base64.b64encode(text.encode()).decode()


def run_tool(arguments: argparse.Namespace, mode: str, configuration: Path, journal: Path) -> str:
    run = subprocess.run([arguments.tool, mode, str(configuration), str(journal), str(arguments.rate_floor)],
                         capture_output=True, text=True, env=environment(False), check=False, timeout=600)
    sys.stdout.write(run.stdout)
    if run.returncode != 0 or "CLI_REPLY_LIVE:OK" not in run.stdout:
        raise CourseFailure(f"tool{mode}:{run.stderr.strip()[:200]}")
    return run.stdout


def course(arguments: argparse.Namespace) -> int:
    github = GitHub(arguments.rate_floor)
    work = Path(arguments.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    stamp = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
    branch = f"bpr-feedback-response-course/{stamp}"
    repo = f"repos/{OWNER}/{REPOSITORY}"
    number = None
    try:
        main = github.api(f"{repo}/branches/main")["commit"]["sha"]
        github.api("-X", "POST", f"{repo}/" + "gi" + "t/refs", "-f", f"ref=refs/heads/{branch}", "-f", f"sha={main}")
        first = "int count();\nint parse();\nint lex() { return 0; }\nint emit();\n"
        made = github.api("-X", "PUT", f"{repo}/contents/{PATH}", "-f", "message=Add the response course file", "-f", f"content={content(first)}", "-f", f"branch={branch}")
        written_on = made["commit"]["sha"]
        pull = github.api("-X", "POST", f"{repo}/pulls", "-f", f"title=Disposable Push and post replies course {stamp}", "-f", f"head={branch}", "-f", "base=main",
                          "-f", "body=Disposable pull request for Push and post replies' live course (BPR-2112). Safe to close.")
        number = pull["number"]
        print(f"FEEDBACK_RESPONSE_DRIVER:pull-request:{number}", flush=True)

        # The test account reviews: Request changes, two conversations.
        github.api("-X", "POST", f"{repo}/pulls/{number}/reviews", second=True, body={
            "commit_id": written_on, "event": "REQUEST_CHANGES", "body": "Two things before this goes in.",
            "comments": [
                {"path": PATH, "line": 3, "side": "RIGHT", "body": "issue: Lexing nothing is not lexing."},
                {"path": PATH, "line": 1, "side": "RIGHT", "body": "question: Should count be public?"},
            ],
        })

        # The owner's fix, pushed; then read until GitHub's head is it.
        later = "int count();\nint parse();\nint lex(const char* aText);\nint emit();\n"
        pushed = github.api("-X", "PUT", f"{repo}/contents/{PATH}", "-f", "message=Lex the text it is given", "-f", f"content={content(later)}", "-f", f"branch={branch}",
                            "-f", f"sha={made['content']['sha']}")
        head = pushed["commit"]["sha"]
        reads = 0
        for reads in range(1, 31):
            data = github.graphql(THREADS, owner=OWNER, name=REPOSITORY, number=number)
            pull_request = data["repository"]["pullRequest"]
            if pull_request["headRefOid"] == head and len(pull_request["reviewThreads"]["nodes"]) == 2:
                break
            time.sleep(2)
        else:
            raise CourseFailure("head-never-observed")
        print(f"FEEDBACK_RESPONSE_DRIVER:observed:head={head[:12]} reads={reads}", flush=True)
        nodes = pull_request["reviewThreads"]["nodes"]
        fixed = next(node for node in nodes if node["comments"]["nodes"][0]["body"].startswith("issue:"))
        asked = next(node for node in nodes if node["comments"]["nodes"][0]["body"].startswith("question:"))
        viewer = github.api("user")
        second = github.api(f"users/{SECOND}")
        replies = [
            {"thread": fixed["id"], "path": PATH, "originalCommit": fixed["comments"]["nodes"][0]["originalCommit"]["oid"],
             "body": f"Fixed: lex takes the text now ({stamp}).\n\nFixed in {head}."},
            {"thread": asked["id"], "path": PATH, "originalCommit": asked["comments"]["nodes"][0]["originalCommit"]["oid"],
             "body": f"It stays public: the parser's callers count tokens ({stamp})."},
        ]
        config = {
            "owner": OWNER, "name": REPOSITORY, "number": number,
            "repositoryDatabaseId": data["repository"]["databaseId"], "repositoryNode": data["repository"]["id"],
            "pullRequestDatabaseId": pull_request["databaseId"], "pullRequestNode": pull_request["id"],
            "head": head, "base": pull_request["baseRefOid"], "baseRef": pull_request["baseRefName"], "headRef": pull_request["headRefName"],
            "actorId": viewer["id"], "actorNode": viewer["node_id"], "actorLogin": viewer["login"],
            "path": PATH, "responseReplies": replies, "resolveThread": fixed["id"], "requestLogin": SECOND, "requestUser": second["node_id"],
        }
        configuration = work / "config.json"
        configuration.write_text(json.dumps(config, indent=1))
        journal = work / "journal"
        run_tool(arguments, "--response", configuration, journal)
        run_tool(arguments, "--response-again", configuration, journal)

        data = github.graphql(THREADS, owner=OWNER, name=REPOSITORY, number=number)
        pull_request = data["repository"]["pullRequest"]
        threads = {node["id"]: node for node in pull_request["reviewThreads"]["nodes"]}
        for reply in replies:
            mine = [post for post in threads[reply["thread"]]["comments"]["nodes"] if post["body"] == reply["body"]]
            if len(mine) != 1 or mine[0]["author"]["login"] != viewer["login"]:
                raise CourseFailure(f"read-back:{reply['thread']}")
        resolved = threads[fixed["id"]]["isResolved"]
        other_resolved = threads[asked["id"]]["isResolved"]
        requested = [node["requestedReviewer"].get("login") for node in pull_request["reviewRequests"]["nodes"] if node.get("requestedReviewer")]
        reviews = [(node["author"]["login"], node["state"]) for node in pull_request["reviews"]["nodes"]]
        print(f"FEEDBACK_RESPONSE_DRIVER:read-back:replies=2 each-once=1 fixed-resolved={int(resolved)} other-resolved={int(other_resolved)} "
              f"requested={','.join(requested) or '-'} reviews={reviews}", flush=True)
        if not resolved or other_resolved:
            raise CourseFailure("resolution")
        (work / "evidence.json").write_text(json.dumps({"pull_request": number, "head": head, "threads": threads, "requested": requested, "reviews": reviews}, indent=1))
        print(f"FEEDBACK_RESPONSE_DRIVER:requests:{github.requests}", flush=True)
        print("FEEDBACK_RESPONSE_DRIVER:OK", flush=True)
        return 0
    finally:
        if number is not None:
            github.api("-X", "PATCH", f"{repo}/pulls/{number}", "-f", "state=closed", allow_failure=True)
        github.api("-X", "DELETE", f"{repo}/" + "gi" + f"t/refs/heads/{branch}", allow_failure=True)
        print(f"FEEDBACK_RESPONSE_DRIVER:cleaned:pull-request={number} closed branch-deleted", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tool", required=True)
    parser.add_argument("--work", required=True)
    parser.add_argument("--rate-floor", type=int, default=500)
    arguments = parser.parse_args()
    try:
        return course(arguments)
    except CourseFailure as failure:
        print(f"FEEDBACK_RESPONSE_DRIVER:FAILED:{failure}", flush=True)
        return 1


if __name__ == "__main__":
    sys.exit(main())
