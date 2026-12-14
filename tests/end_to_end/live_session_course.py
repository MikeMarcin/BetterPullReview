#!/usr/bin/env python3
"""RFC-BPR-0099 AC08 and RFC-BPR-0105 AC08: the agent-run live session on
MikeMarcin/BPR-Test (github.com), with no human step.

Opt-in and run by hand on macOS; never a registered ctest row. It spends the
active `gh` account's rate limit and, with `--agent`, the installed Claude
Code account (one short Haiku question).

For the BPR-2569 reminder check use --reminder --cleanup --approve none.
Only the disposable draft is used. The test account reviews it, the author
requests that review again and the app presses Ask again once. This spends
no model turns. The app's own press record and the two users' independent
reads establish the request, without assuming a second notification.

For the website navigation check on BPR-1222, use --navigation with
--approve none. It publishes two stops at the original head. It never
pushes the second revision, runs an agent or approves a pull request.
Use --off-hunk to require a single review with unchanged lines 29 and 30
in retry.cpp on a draft. With --conversation-stops, require the explicit
separate-comment plan for that range instead. Neither accepts the other.
Add --maintenance for a draft, one synthetic MikeMarcinTest reply and two
explicit order updates. Both accounts check the three submitted versions.

What it does:

1. Builds a disposable pull request with the Git data API: a base branch
   holding PREFIX/retry.cpp and PREFIX/helper.cpp (40 numbered lines each), a
   head that changes retry.cpp lines 10-11 and helper.cpp lines 20 and 35,
   and a prepared next commit that puts helper.cpp line 20 back, so stop 2
   (helper.cpp lines 21-22, context of the line-20 change) is left at an
   earlier version while its lines stay the same. The pull request is opened
   by the active account (the tour's author).
2. With `--approve new`, opens a second disposable pull request as the test
   account (`gh auth token --user MikeMarcinTest`, per command; never
   `gh auth switch`), from its fork MikeMarcinTest/BPR-Test (the test account
   is not a collaborator), for the active account to approve. `--approve N`
   approves an existing pull request instead.
3. Runs `live_second_account_course --course live-session` offscreen, signed
   in through the active `gh` account, in a tests-enabled build composed with
   `DesignatedLivePublication` (publication only to MikeMarcin/BPR-Test, only
   through the window's own Publish and Approve). When the course writes
   `at-push` it fast-forwards the head to the prepared commit and answers
   `go-push`.
4. Reads GitHub's own answer with `gh` and writes DIR/evidence.json: the tour
   pull request's reviews, review comments, conversation comments and body;
   the approved pull request's reviews.
5. With `--cleanup`, closes the pull requests it opened and deletes their
   branches.

It reads `X-RateLimit-Remaining` from every response and stops below
`--minimum-rate` (default 500). Nothing outside MikeMarcin/BPR-Test is
touched.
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

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import make_contained_temporary_directory  # noqa: E402

REPOSITORY = "MikeMarcin/BPR-Test"
TEST_ACCOUNT = "MikeMarcinTest"
# The test account is not a collaborator: it opens pull requests from its fork.
TEST_FORK = "MikeMarcinTest/BPR-Test"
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
        if name.strip().lower() == "x-ratelimit-remaining":
            REMAINING.append(int(value.strip()))
    data = json.loads(payload) if payload.strip() else None
    if status not in expect:
        raise SystemExit(f"{method} {path}: HTTP {status}: {payload[:400]} {result.stderr[:200]}")
    if REMAINING and REMAINING[-1] < MINIMUM[0]:
        raise SystemExit(f"rate limit low: {REMAINING[-1]} remaining")
    return status, data


def pushed_head_visible(number: int, expected: str) -> bool:
    """Wait to press Refresh until both pull-request APIs report this push."""
    _, pull = api("GET", f"repos/{REPOSITORY}/pulls/{number}")
    if pull["head"]["sha"] != expected:
        return False
    _, response = api("POST", "graphql", {
        "query": """query($number: Int!) {
            repository(owner: "MikeMarcin", name: "BPR-Test") {
                pullRequest(number: $number) { id headRefOid }
            }
        }""",
        "variables": {"number": number},
    })
    if response.get("errors"):
        return False
    repository = (response.get("data") or {}).get("repository")
    observed = (repository or {}).get("pullRequest")
    return bool(observed and observed.get("id") == pull["node_id"] and observed.get("headRefOid") == expected)


def numbered(name: str, changes: dict[int, str]) -> str:
    lines = [f"int {name}_{n}() {{ return {n}; }}" for n in range(1, 41)]
    for line, text in changes.items():
        lines[line - 1] = text
    return "\n".join(lines) + "\n"


def commit(parent: str, base_tree: str, files: dict[str, str], message: str, repository: str = REPOSITORY, token: str | None = None) -> str:
    tree = [{"path": path, "mode": "100644", "type": "blob", "content": content} for path, content in files.items()]
    _, made = api("POST", f"repos/{repository}/git/trees", {"base_tree": base_tree, "tree": tree}, token=token)
    _, created = api("POST", f"repos/{repository}/git/commits", {"message": message, "tree": made["sha"], "parents": [parent]}, token=token)
    return created["sha"]


def tree_of(sha: str, repository: str = REPOSITORY, token: str | None = None) -> str:
    _, data = api("GET", f"repos/{repository}/git/commits/{sha}", token=token)
    return data["tree"]["sha"]


def maintenance_snapshot(number: int, head: str, root_id: int, paths: list[str], reply: dict | None, token: str | None) -> dict:
    """Read the one original index and two anchors in the expected order."""
    route = f"repos/{REPOSITORY}/pulls/{number}"
    _, pull = api("GET", route, token=token)
    if (not pull["draft"] or pull["state"] != "open" or pull["head"]["sha"] != head
            or pull["user"]["login"] != "MikeMarcin" or pull["head"]["repo"]["full_name"] != REPOSITORY
            or pull["base"]["repo"]["full_name"] != REPOSITORY):
        raise ValueError("the designated draft or head changed")
    _, reviews = api("GET", route + "/reviews", token=token)
    _, comments = api("GET", route + "/comments", token=token)
    index, = [r for r in reviews if r["id"] == root_id]
    if index["state"] != "COMMENTED" or index["user"]["login"] != "MikeMarcin" or index["commit_id"] != head:
        raise ValueError("the original COMMENT review changed")
    if len(comments) != 2 + int(reply is not None):
        raise ValueError("unexpected review comment count")
    if reply is not None:
        found, = [c for c in comments if c["id"] == reply["id"]]
        if (found["user"]["login"] != TEST_ACCOUNT or found["body"] != reply["body"]
                or found.get("in_reply_to_id") != reply["in_reply_to_id"]):
            raise ValueError("the original reply changed")
    page = f"https://github.com/{REPOSITORY}/pull/{number}"
    stops = []
    for path in paths:
        c, = [c for c in comments if c["path"] == path and not c.get("in_reply_to_id")]
        if (c["user"]["login"] != "MikeMarcin" or c["pull_request_review_id"] != root_id or c["commit_id"] != head
                or f"[Tour overview]({page}#pullrequestreview-{root_id})" not in c["body"]):
            raise ValueError("a stop lost its original review")
        stops.append({"id": c["id"], "path": path, "body": c["body"]})
    first, last = [f"{page}/files#r{c['id']}" for c in stops]
    body = index["body"]
    if (body.index(first) >= body.index(last) or f"[Next]({last})" not in stops[0]["body"]
            or f"[Previous]({first})" not in stops[1]["body"]):
        raise ValueError("the index and stop links do not follow the requested order")
    return {"root": root_id, "index": body, "stops": stops, "description": pull["body"]}


def check_maintenance(number: int, head: str, root_id: int, paths: list[str], observations: list[dict],
                      reply: dict | None, token: str) -> dict:
    """The reviewer replies once. Only the application's Publish edits the tour."""
    def observe(actor: str | None) -> dict:
        return maintenance_snapshot(number, head, root_id, paths, reply, actor)

    current = observe(None)
    if current != observe(token):
        raise ValueError("author and reviewer saw different tours")
    if not observations:
        parent = current["stops"][0]["id"]
        body = "Synthetic reviewer reply. Keep this discussion when the order changes."
        _, posted = api("POST", f"repos/{REPOSITORY}/pulls/{number}/comments/{parent}/replies", {"body": body}, token=token)
        reply = {"id": posted["id"], "body": body, "in_reply_to_id": parent}
        if current != observe(token):
            raise ValueError("the tour changed alongside the reply")
    else:
        original = observations[0]
        if (current["root"] != original["root"] or current["description"] != original["description"]
                or [(s["id"], s["path"]) for s in current["stops"]]
                != [(s["id"], s["path"]) for s in reversed(observations[-1]["stops"])]):
            raise ValueError("maintenance replaced a discussion, index or description")
    observations.append(current)
    return reply


def linked_stops(comments: list[dict], number: int, head: str, retry: str, helper: str) -> bool:
    """Two distinct source ranges, one index and the four exact navigation links."""
    if len(comments) != 3 or any(c["user"]["login"] != "MikeMarcin" for c in comments):
        return False
    files = f"https://github.com/{REPOSITORY}/blob/{head}/"
    page = f"https://github.com/{REPOSITORY}/pull/{number}#issuecomment-"
    a, b, index = comments
    first, second, root = [page + str(c["id"]) for c in comments]
    return (len({first, second, root}) == 3
            and a["body"].startswith(f"{files}{retry}#L29-L30\n")
            and b["body"].startswith(f"{files}{helper}#L21-L22\n")
            and f"[Tour overview]({root})" in a["body"] and f"[Tour overview]({root})" in b["body"]
            and f"[Next]({second})" in a["body"] and f"[Previous]({first})" in b["body"]
            and 0 <= index["body"].find(first) < index["body"].find(second))


def babysit_reminder(root: Path, course: Path, reviewer: str) -> int:
    """BPR-2569. Press Ask again on one new author draft. Always close it."""
    repo = f"repos/{REPOSITORY}"
    if api("GET", repo)[1]["id"] != 1328277631:
        raise SystemExit("unexpected test repository")
    if api("GET", f"{repo}/actions/permissions")[1]["enabled"]:
        raise SystemExit("this sample expects Actions disabled")
    branch = f"bpr-reminder-{time.time_ns()}"
    base = api("GET", f"{repo}/git/ref/heads/main")[1]["object"]["sha"]
    head = commit(base, tree_of(base), {branch + ".txt": "Disposable review reminder\n"}, "Synthetic reminder")
    number = None
    process = None
    receipt = root / "leftovers.json"
    api("POST", f"{repo}/git/refs", {"ref": "refs/heads/" + branch, "sha": head}, expect=(201,))
    try:
        receipt.write_text(json.dumps({"branch": branch, "head": head}))
        pull = api("POST", f"{repo}/pulls", {"head": branch, "base": "main", "draft": True,
                   "title": "BPR-2569 review reminder", "body": "Disposable Ask again course."}, expect=(201,))[1]
        number = pull["number"]
        path = f"{repo}/pulls/{number}"
        receipt.write_text(json.dumps({"pull": number, "branch": branch, "head": head}))
        print(f"reminder #{number} head={head} remaining={REMAINING[-1]}", flush=True)

        def check(expected: list[str]) -> None:
            for credential in (None, reviewer):
                current = api("GET", path, token=credential)[1]
                if (current["head"]["sha"] != head or current["head"]["ref"] != branch or not current["draft"]
                        or current["state"] != "open" or current["user"]["login"] != "MikeMarcin"
                        or current["requested_teams"] or [u["login"] for u in current["requested_reviewers"]] != expected):
                    raise SystemExit("unexpected head, author, state or reviewer set")

        def reached(step: str) -> None:
            marker = root / ("at-" + step)
            deadline = time.monotonic() + 300
            while time.monotonic() < deadline and process.poll() is None:
                if marker.exists() and marker.read_text().strip() == head:
                    return
                time.sleep(0.25)
            raise SystemExit(f"did not reach {step} on the expected head")

        check([])
        # Previously reviewed is distinct from a first-time request.
        review = api("POST", path + "/reviews", {"commit_id": head, "event": "COMMENT",
                     "body": "Reviewed the synthetic reminder sample."}, token=reviewer)[1]
        if review["user"]["login"] != TEST_ACCOUNT or review["state"] != "COMMENTED":
            raise SystemExit("expected the test account's own review")
        with (root / "course.log").open("w") as log:
            process = subprocess.Popen([str(course), "--course", "babysit-reminder", "--root", str(root),
                                        "--login", "MikeMarcin", "--pull", str(number), "--expected-head", head],
                                       env=dict(os.environ, QT_QPA_PLATFORM="offscreen"), stdout=log, stderr=subprocess.STDOUT)
        reached("baseline")
        check([])
        # Use the same single-user request as the People picker.
        result = api("POST", "graphql", {"query": """
          mutation RequestReviews($pull: ID!, $reviewer: ID!) {
            requestReviews(input: {pullRequestId: $pull, userIds: [$reviewer], union: true}) {
              pullRequest { id }
            }
          }""", "variables": {"pull": pull["node_id"], "reviewer": review["user"]["node_id"]}})[1]
        if result.get("errors") or result["data"]["requestReviews"]["pullRequest"]["id"] != pull["node_id"]:
            raise SystemExit("the initial reviewer request was not confirmed")
        check([TEST_ACCOUNT])
        (root / "go-baseline").touch()
        reached("reminded")
        check([TEST_ACCOUNT])
        (root / "go-reminded").touch()
        if process.wait(timeout=240) != 0:
            raise SystemExit("the post-reminder read failed")
        check([TEST_ACCOUNT])
        if [r["id"] for r in api("GET", path + "/reviews")[1]] != [review["id"]]:
            raise SystemExit("the review changed")
        for endpoint in (path + "/comments", f"{repo}/issues/{number}/comments"):
            if api("GET", endpoint)[1]:
                raise SystemExit("unexpected review or comment")
        (root / "evidence.json").write_text(json.dumps({"number": number, "head": head, "reviewer": TEST_ACCOUNT,
                                                        "remaining": REMAINING[-1]}, indent=2) + "\n")
        return 0
    finally:
        if process and process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=30)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        if number is not None:
            latest = api("GET", path)[1]
            if latest["head"]["ref"] != branch or latest["head"]["sha"] != head or latest["user"]["login"] != "MikeMarcin":
                raise SystemExit("unexpected draft identity, retaining it")
            api("PATCH", path, {"state": "closed"})
            for credential in (None, reviewer):
                if api("GET", path, token=credential)[1]["state"] != "closed":
                    raise SystemExit("draft closure not confirmed")
        ref = f"{repo}/git/ref/heads/{branch}"
        if api("GET", ref)[1]["object"]["sha"] != head:
            raise SystemExit("sample branch moved, retaining it")
        api("DELETE", f"{repo}/git/refs/heads/{branch}", expect=(204,))
        for credential in (None, reviewer):
            api("GET", ref, expect=(404,), token=credential)
        receipt.unlink(missing_ok=True)
        print(f"cleaned reminder #{number} remaining={REMAINING[-1]}", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--course", required=True, type=Path, help="build/dev/tests/end_to_end/live_second_account_course")
    parser.add_argument("--root", type=Path, help="a directory for the run, made here (it must not exist); default: a new private temporary directory")
    parser.add_argument("--reads", default="1,2,3,43", help="pull requests opened first (read only)")
    parser.add_argument("--approve", default="new", help="'new' (a disposable pull request by the test account), a number, or 'none'")
    parser.add_argument("--agent", default="", help="installed Claude Code to ask one question (empty: no agent)")
    parser.add_argument("--minimum-rate", type=int, default=500)
    parser.add_argument("--cleanup", action="store_true")
    parser.add_argument("--navigation", action="store_true", help="exercise Files changed links at a single head (requires --approve none and no --agent)")
    parser.add_argument("--maintenance", action="store_true", help="add a reviewer reply and reorder the two stops twice (requires --navigation)")
    parser.add_argument("--off-hunk", action="store_true", help="put the first stop outside the patch (requires --navigation)")
    parser.add_argument("--conversation-stops", action="store_true", help="allow only the explicit separate-comment off-hunk plan")
    parser.add_argument("--reminder", action="store_true", help="only the disposable Ask again course, with --cleanup --approve none")
    arguments = parser.parse_args()
    if arguments.reminder and (arguments.approve != "none" or not arguments.cleanup or arguments.agent or arguments.navigation):
        parser.error("--reminder requires --cleanup --approve none without a tour or agent")
    if arguments.conversation_stops and (not arguments.off_hunk or arguments.maintenance):
        parser.error("--conversation-stops requires --off-hunk without --maintenance")
    if arguments.off_hunk and not arguments.navigation:
        parser.error("--off-hunk requires --navigation")
    if arguments.maintenance and not arguments.navigation:
        parser.error("--maintenance requires --navigation")
    if arguments.navigation and (arguments.agent or arguments.approve != "none"):
        parser.error("--navigation requires --approve none and no --agent")
    MINIMUM[0] = arguments.minimum_rate
    reviewer = None
    if arguments.maintenance or arguments.reminder:
        reviewer = subprocess.run(["gh", "auth", "token", "--user", TEST_ACCOUNT], capture_output=True, text=True, check=True).stdout.strip()
        if not reviewer:
            raise SystemExit("the second account is unavailable")
        for credential, login in ((None, "MikeMarcin"), (reviewer, TEST_ACCOUNT)):
            before = len(REMAINING)
            _, user = api("GET", "user", token=credential)
            if user["login"] != login or len(REMAINING) == before or REMAINING[-1] < MINIMUM[0]:
                raise SystemExit("course requires both expected users and sufficient quota")
    if arguments.root is None:
        root = make_contained_temporary_directory(prefix="live-session-").resolve()
    else:
        root = arguments.root.resolve()
        root.mkdir(mode=0o700)  # refuses a root that is already there
    os.chmod(root, 0o700)
    print(f"root: {root}", flush=True)
    if arguments.reminder:
        return babysit_reminder(root, arguments.course, reviewer)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    prefix = f"live-session-{stamp}"
    retry, helper = f"{prefix}/retry.cpp", f"{prefix}/helper.cpp"

    _, repository = api("GET", f"repos/{REPOSITORY}")
    _, main_ref = api("GET", f"repos/{REPOSITORY}/git/ref/heads/{repository['default_branch']}")
    root_sha = main_ref["object"]["sha"]
    base = commit(root_sha, tree_of(root_sha), {retry: numbered("retry", {}), helper: numbered("helper", {})}, f"{prefix}: base")
    head = commit(base, tree_of(base), {
        retry: numbered("retry", {10: "int retry_10() { return 10 << 1; }  // bounded", 11: "int retry_11() { return 11 << 1; }  // bounded"}),
        helper: numbered("helper", {20: "int helper_20() { return 20 * 2; }", 35: "int helper_35() { return 35 * 2; }"}),
    }, f"{prefix}: bound the doubling")
    after = None if arguments.navigation else commit(head, tree_of(head), {helper: numbered("helper", {35: "int helper_35() { return 35 * 2; }"})}, f"{prefix}: keep helper_20 as it was")
    branches = [f"{prefix}/base", f"{prefix}/tour"]
    api("POST", f"repos/{REPOSITORY}/git/refs", {"ref": f"refs/heads/{branches[0]}", "sha": base})
    api("POST", f"repos/{REPOSITORY}/git/refs", {"ref": f"refs/heads/{branches[1]}", "sha": head})
    _, tour_pull = api("POST", f"repos/{REPOSITORY}/pulls", {
        "title": f"Live session course {stamp}: tour",
        **({"draft": True} if arguments.maintenance or arguments.off_hunk else {}),
        "head": branches[1], "base": branches[0],
        "body": "Disposable pull request for the agent-run live session (RFC-BPR-0099 AC08). Closed by the course.",
    })
    opened = [tour_pull["number"]]
    approve = 0
    fork_branch = ""
    token = None
    if arguments.approve == "new":
        # Never printed or logged; used per command for the test account.
        token = subprocess.run(["gh", "auth", "token", "--user", TEST_ACCOUNT], capture_output=True, text=True, check=True).stdout.strip()
        _, fork_main = api("GET", f"repos/{TEST_FORK}/git/ref/heads/main", token=token)
        fork_root = fork_main["object"]["sha"]
        approve_head = commit(fork_root, tree_of(fork_root, TEST_FORK, token), {f"{prefix}/approve.txt": "approve me\n"}, f"{prefix}: for approval", TEST_FORK, token)
        fork_branch = f"{prefix}/approve"
        api("POST", f"repos/{TEST_FORK}/git/refs", {"ref": f"refs/heads/{fork_branch}", "sha": approve_head}, token=token)
        _, approve_pull = api("POST", f"repos/{REPOSITORY}/pulls", {
            "title": f"Live session course {stamp}: approve",
            "head": f"{TEST_ACCOUNT}:{fork_branch}", "base": repository["default_branch"],
            "body": "Disposable pull request for the agent-run live session (RFC-BPR-0105 AC08), opened by the test account.",
        }, token=token)
        approve = approve_pull["number"]
        opened.append(approve)
    elif arguments.approve != "none":
        approve = int(arguments.approve)
    print(f"prepared: tour=#{tour_pull['number']} approve=#{approve} head={head} next={after} remaining={REMAINING[-1]}", flush=True)

    command = [str(arguments.course), "--course", "live-session", "--root", str(root), "--pull", str(tour_pull["number"]),
               "--path", retry, "--second", helper, "--first-stop", "28" if arguments.off_hunk else "9", "--second-stop", "20", "--reads", arguments.reads]
    if arguments.navigation:
        case = "maintenance" if arguments.maintenance else "navigation"
        command += ["--tour-case", "off-hunk-comments" if arguments.conversation_stops else case]
    if approve:
        command += ["--approve", str(approve)]
    if arguments.agent:
        command += ["--agent", arguments.agent]
    environment = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    log = (root / "course.log").open("w")
    observations: list[dict] = []
    reply = None
    maintenance_error = None
    if arguments.maintenance or arguments.off_hunk:
        # Preserve cleanup identities even if the live client is interrupted.
        (root / "leftovers.json").write_text(json.dumps({"pulls": opened, "branches": branches, "fork_branch": fork_branch}) + "\n")
    process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=environment)
    print(f"course pid {process.pid}", flush=True)
    pushed = False
    deadline = None
    try:
        while process.poll() is None:
            if reviewer is not None and len(observations) < 2:
                step = f"maintenance-{len(observations) + 1}"
                marker = root / f"at-{step}"
                if marker.exists() and (raw := marker.read_text()).endswith("\n"):
                    order = [helper, retry] if observations else [retry, helper]
                    reply = check_maintenance(tour_pull["number"], head, int(raw), order, observations, reply, reviewer)
                    (root / f"go-{step}").write_text("checked\n")
            if after is not None and not pushed and (root / "at-push").exists():
                api("PATCH", f"repos/{REPOSITORY}/git/refs/heads/{branches[1]}", {"sha": after, "force": False})
                pushed = True
                print(f"pushed {after}", flush=True)
                # BPR-1222. A Git ref may advance before the REST and GraphQL
                # pull reads agree. The application refuses mixed identities.
                deadline = time.monotonic() + 90
            if deadline is not None:
                if pushed_head_visible(tour_pull["number"], after):
                    (root / "go-push").write_text(after + "\n")
                    print("both pull-request APIs observed the push", flush=True)
                    deadline = None
                elif time.monotonic() >= deadline:
                    print("pushed head did not converge before Refresh", flush=True)
                    break
            time.sleep(1)
        if reviewer is not None and process.returncode == 0:
            if len(observations) != 2:
                raise ValueError("the application skipped the maintenance checkpoints")
            check_maintenance(tour_pull["number"], head, observations[0]["root"], [retry, helper], observations, reply, reviewer)
    except (ValueError, KeyError, TypeError, SystemExit) as error:
        if reviewer is None:
            raise
        maintenance_error = str(error)
        print(f"maintenance check failed: {maintenance_error}", file=sys.stderr)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        log.close()
    print(f"course exit {process.returncode}", flush=True)

    number = tour_pull["number"]
    _, pull = api("GET", f"repos/{REPOSITORY}/pulls/{number}")
    _, reviews = api("GET", f"repos/{REPOSITORY}/pulls/{number}/reviews")
    _, review_comments = api("GET", f"repos/{REPOSITORY}/pulls/{number}/comments")
    _, conversation = api("GET", f"repos/{REPOSITORY}/issues/{number}/comments")
    evidence = {
        "course_exit": process.returncode, "tour_case": "navigation" if arguments.navigation else "mixed",
        "tour": {
            "number": number, "head": pull["head"]["sha"], "pushed": pushed, "body": pull["body"],
            "reviews": [{"id": r["id"], "user": r["user"]["login"], "state": r["state"], "commit": r["commit_id"], "body": r["body"]} for r in reviews],
            "review_comments": [{"id": c["id"], "user": c["user"]["login"], "path": c["path"], "line": c.get("line"), "side": c.get("side"), "commit": c["commit_id"], "review": c.get("pull_request_review_id"), "body": c["body"]} for c in review_comments],
            "conversation": [{"id": c["id"], "user": c["user"]["login"], "body": c["body"], "url": c["html_url"]} for c in conversation],
        },
    }
    if arguments.off_hunk:
        # [[BPR-1222]]. A permalink fallback is not a native line. Verify
        # the final remote range, its batch, draft and untouched description.
        lines = [c for c in review_comments if not c.get("in_reply_to_id")]
        matched = (pull["draft"] and pull["head"]["sha"] == head and pull["base"]["sha"] == base
                   and pull["body"] == tour_pull["body"] and len(reviews) == 1 and len(lines) == 2
                   and reviews[0]["state"] == "COMMENTED" and reviews[0]["commit_id"] == head
                   and all(c["pull_request_review_id"] == reviews[0]["id"] and c["commit_id"] == head
                           and c.get("subject_type") == "line" and c.get("side") == "RIGHT" for c in lines)
                   and any(c["path"] == retry and c.get("start_side") == "RIGHT"
                           and c.get("start_line") == 29 and c.get("line") == 30 for c in lines)
                   and any(c["path"] == helper for c in lines))
        evidence["off_hunk"] = {"matched": matched, "base": base, "draft": pull["draft"],
                                "description_unchanged": pull["body"] == tour_pull["body"],
                                "lines": [{k: c.get(k) for k in ("id", "start_line", "line", "side", "subject_type",
                                                                 "pull_request_review_id")} for c in lines]}
        if arguments.conversation_stops:
            evidence["tour_case"] = "off-hunk-comments"
            evidence["conversation_stops"] = (not reviews and not review_comments and pull["draft"]
                                              and pull["head"]["sha"] == head and pull["base"]["sha"] == base
                                              and pull["body"] == tour_pull["body"]
                                              and linked_stops(conversation, number, head, retry, helper))
    if reviewer is not None:
        evidence["tour_case"] = "maintenance"
        evidence["maintenance"] = {"versions": observations, "reply": reply, "error": maintenance_error}
    if approve:
        _, approve_reviews = api("GET", f"repos/{REPOSITORY}/pulls/{approve}/reviews")
        _, approve_pull = api("GET", f"repos/{REPOSITORY}/pulls/{approve}")
        evidence["approve"] = {"number": approve, "author": approve_pull["user"]["login"],
                               "reviews": [{"id": r["id"], "user": r["user"]["login"], "state": r["state"], "commit": r["commit_id"], "submitted_at": r["submitted_at"]} for r in approve_reviews]}
    evidence["rate_remaining"] = REMAINING[-1] if REMAINING else None
    (root / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n")
    print(json.dumps({k: v for k, v in evidence.items() if k not in ("tour", "maintenance")} | {"tour_reviews": evidence["tour"]["reviews"], "tour_comments": len(evidence["tour"]["review_comments"]), "conversation": len(evidence["tour"]["conversation"])}, indent=1)[:4000])

    if arguments.cleanup:
        for opened_number in opened:
            api("PATCH", f"repos/{REPOSITORY}/pulls/{opened_number}", {"state": "closed"})
        for branch in reversed(branches):
            api("DELETE", f"repos/{REPOSITORY}/git/refs/heads/{branch}", expect=(204,))
        if fork_branch:
            api("DELETE", f"repos/{TEST_FORK}/git/refs/heads/{fork_branch}", expect=(204,), token=token)
        if reviewer is not None or arguments.off_hunk:
            (root / "leftovers.json").unlink()
        print(f"closed {opened}; deleted {branches} and {TEST_FORK}:{fork_branch}", flush=True)
    else:
        (root / "leftovers.json").write_text(json.dumps({"pulls": opened, "branches": branches, "fork_branch": fork_branch}) + "\n")
        print(f"left open: {opened}; branches {branches}", flush=True)
    if arguments.conversation_stops:
        return 0 if process.returncode == 0 and evidence["conversation_stops"] else 1
    if arguments.off_hunk and not evidence["off_hunk"]["matched"]:
        print("The native off-hunk range and batch were not confirmed.", file=sys.stderr)
        return 1
    return 0 if process.returncode == 0 and maintenance_error is None else 1


if __name__ == "__main__":
    sys.exit(main())
