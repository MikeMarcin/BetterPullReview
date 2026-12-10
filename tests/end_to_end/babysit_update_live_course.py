#!/usr/bin/env python3
"""RFC-BPR-0140 ([[BPR-2560]]): an update to a pull request I reviewed, on
MikeMarcin/BPR-Test (github.com).

Opt-in and run by hand on macOS; never a registered ctest row. It spends the
active `gh` account's rate limit (the owner, MikeMarcin) and the test
account's (MikeMarcinTest, by `gh auth token --user MikeMarcinTest` per
command; never `gh auth switch`). It never touches `main` or a setting: the
pull request targets a base branch of its own. The course:

1. As the owner, makes a base branch PREFIX/base from main holding
   PREFIX/carried.txt and PREFIX/later.txt.
2. As the test account, makes PREFIX/head from it, adding a line to each
   file, opens the pull request onto PREFIX/base and requests the owner's
   review.
3. Runs `live_second_account_course --course babysit-update` offscreen as
   the owner: Settings' "Babysit every pull request I review" on, both files
   accepted, Approve. The submitted review starts babysitting.
4. Merge leg: as the owner, PREFIX/base moves one commit ahead (a line far
   from the pull request's in carried.txt, and a file of its own); as the
   test account, the base is merged into the head. Babysitting reads the
   update: every changed file shows the change I accepted, so the row is
   marked Seen with no press.
5. Change leg: as the test account, one real change to later.txt. Babysitting
   reads it: later.txt is new to me, carried.txt is not, and the row is in
   Needs me and not Seen.
6. Always, even after a failure: Stop Babysitting, close the pull request and
   delete both branches.

It reads `X-RateLimit-Remaining` from every response and stops below
`--minimum-rate` (default 500). Nothing outside MikeMarcin/BPR-Test is
touched, and the only write the application makes is the owner's approval.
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
R = f"repos/{REPOSITORY}"
OWNER = "MikeMarcin"
TEST_ACCOUNT = "MikeMarcinTest"
REMAINING: dict[str, int] = {}
MINIMUM = [500]


def api(method: str, path: str, body: dict | None = None, expect: tuple[int, ...] = (200, 201), token: str | None = None) -> tuple[int, object]:
    command = ["gh", "api", "-i", "-X", method, path]
    if body is not None:
        command += ["--input", "-"]
    environment = dict(os.environ)
    if token is not None:
        environment["GH_TOKEN"] = token
    result = subprocess.run(command, input=json.dumps(body) if body is not None else None, capture_output=True, text=True, env=environment)
    head, _, payload = result.stdout.replace("\r\n", "\n").partition("\n\n")
    lines = head.splitlines()
    status = int(lines[0].split()[1]) if lines and lines[0].startswith("HTTP/") else -1
    for line in lines[1:]:
        name, _, value = line.partition(":")
        if name.strip().lower() == "x-ratelimit-remaining":
            REMAINING["test" if token is not None else "owner"] = int(value.strip())
    data = json.loads(payload) if payload.strip() else None
    if status not in expect:
        raise RuntimeError(f"{method} {path}: HTTP {status}: {payload[:400]} {result.stderr[:200]}")
    if any(value < MINIMUM[0] for value in REMAINING.values()):
        raise RuntimeError(f"rate limit low: {REMAINING}")
    return status, data


def commit(parent: str, message: str, files: dict[str, str], token: str | None = None) -> str:
    _, parent_commit = api("GET", f"{R}/git/commits/{parent}", token=token)
    tree = [{"path": p, "mode": "100644", "type": "blob", "content": c} for p, c in files.items()]
    _, made_tree = api("POST", f"{R}/git/trees", {"base_tree": parent_commit["tree"]["sha"], "tree": tree}, token=token)
    _, made = api("POST", f"{R}/git/commits", {"message": message, "tree": made_tree["sha"], "parents": [parent]}, token=token)
    return made["sha"]


def lines(count: int, changed: dict[int, str] | None = None, after: dict[int, str] | None = None) -> str:
    out = []
    for number in range(1, count + 1):
        out.append((changed or {}).get(number, f"line {number} of the babysitting update course"))
        if number in (after or {}):
            out.append(after[number])
    return "\n".join(out) + "\n"


def wait(what: str, done, budget: float, every: float = 15.0, process=None):
    deadline = time.monotonic() + budget
    while time.monotonic() < deadline:
        value = done()
        if value:
            return value
        if process is not None and process.poll() is not None:
            raise RuntimeError(f"the course exited ({process.returncode}) while waiting for {what}")
        time.sleep(every)
    raise RuntimeError(f"timed out waiting for {what}")


def entries(root: Path) -> list[dict]:
    report = root / "update.jsonl"
    if not report.exists():
        return []
    return [json.loads(line) for line in report.read_text().splitlines() if line.strip()]


def decided(root: Path, head: str):
    for entry in reversed(entries(root)):
        update = entry.get("update")
        if update and update["head"] == head:
            return entry
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--course", required=True, type=Path, help="build/dev/tests/end_to_end/live_second_account_course")
    parser.add_argument("--root", type=Path, help="a directory for the run, made here (it must not exist); default: a new private temporary directory")
    parser.add_argument("--minimum-rate", type=int, default=500)
    arguments = parser.parse_args()
    MINIMUM[0] = arguments.minimum_rate
    if arguments.root is None:
        root = make_contained_temporary_directory(prefix="babysit-update-live-").resolve()
    else:
        root = arguments.root.resolve()
        root.mkdir(mode=0o700)
    os.chmod(root, 0o700)
    print(f"root: {root}", flush=True)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    prefix = f"babysit-update-live-{stamp}"
    base_branch = f"{prefix}/base"
    head_branch = f"{prefix}/head"
    carried = f"{prefix}/carried.txt"
    later = f"{prefix}/later.txt"
    evidence: dict = {"stamp": stamp, "base": base_branch, "head": head_branch}
    token = subprocess.run(["gh", "auth", "token", "--user", TEST_ACCOUNT], capture_output=True, text=True, check=True).stdout.strip()
    process = None
    log = None
    number = None
    made: list[str] = []
    try:
        _, main_ref = api("GET", f"{R}/git/ref/heads/main")
        evidence["main"] = main_ref["object"]["sha"]
        base = commit(evidence["main"], f"{prefix}: the base", {carried: lines(12), later: lines(6)})
        api("POST", f"{R}/git/refs", {"ref": f"refs/heads/{base_branch}", "sha": base})
        made.append(base_branch)
        first = commit(base, f"{prefix}: the change I review", {carried: lines(12, after={2: "added by the pull request"}), later: lines(6, after={3: "added by the pull request"})}, token=token)
        api("POST", f"{R}/git/refs", {"ref": f"refs/heads/{head_branch}", "sha": first}, token=token)
        made.append(head_branch)
        _, pull = api("POST", f"{R}/pulls", {"title": f"Babysit update live course {stamp}", "head": head_branch, "base": base_branch,
                                              "body": "Disposable pull request for an update to a reviewed pull request (RFC-BPR-0140). Closed by the course."}, token=token)
        number = pull["number"]
        api("POST", f"{R}/pulls/{number}/requested_reviewers", {"reviewers": [OWNER]}, token=token)
        evidence.update({"number": number, "first": first, "base_first": base, "author": pull["user"]["login"]})
        print(f"prepared: #{number} by {pull['user']['login']} head={first[:9]} base={base[:9]} remaining={REMAINING}", flush=True)

        command = [str(arguments.course), "--course", "babysit-update", "--root", str(root), "--pull", str(number), "--path", f"{carried},{later}"]
        log = (root / "course.log").open("w")
        process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=dict(os.environ, QT_QPA_PLATFORM="offscreen"))
        print(f"course pid {process.pid}", flush=True)
        reviewed = wait("my review to start babysitting", lambda: next((e for e in entries(root) if e["step"] == "reviewed"), None), 900, 5, process)
        evidence["reviewed"] = reviewed
        _, reviews = api("GET", f"{R}/pulls/{number}/reviews")
        evidence["reviews"] = [{"user": r["user"]["login"], "state": r["state"], "commit": r["commit_id"]} for r in reviews]
        print(f"reviewed: returning={reviewed.get('returning', '')[:9]} group={reviewed.get('group')} reviews={evidence['reviews']}", flush=True)

        # Merge leg: the base moves, and the author merges it in.
        moved = commit(base, f"{prefix}: the base moves", {carried: lines(12, changed={10: "line 10, changed on the base"}), f"{prefix}/base-only.txt": "only on the base\n"})
        api("PATCH", f"{R}/git/refs/heads/{base_branch}", {"sha": moved})
        _, merge = api("POST", f"{R}/merges", {"base": head_branch, "head": base_branch, "commit_message": f"{prefix}: merge the base in"}, token=token)
        merged = merge["sha"]
        evidence["merge"] = {"base": moved, "head": merged}
        print(f"merge leg: base {moved[:9]}, merged in as {merged[:9]}", flush=True)
        seen = wait("babysitting to decide the merge", lambda: decided(root, merged), 1500, 15, process)
        seen = wait("the row to settle on the decision", lambda: (lambda e: e if e and e.get("seen_head") == merged or (e and not e["update"]["seen"]) else None)(decided(root, merged)), 300, 10, process)
        evidence["merge"]["decided"] = seen
        print(f"merge decided: {seen.get('update')} group={seen.get('group')} seen_head={seen.get('seen_head', '')[:9]} note={seen.get('note')}", flush=True)

        # Change leg: one real change to later.txt.
        change = commit(merged, f"{prefix}: one real change", {later: lines(6, changed={5: "line 5, changed after my review"}, after={3: "added by the pull request"})}, token=token)
        api("PATCH", f"{R}/git/refs/heads/{head_branch}", {"sha": change}, token=token)
        print(f"change leg: {change[:9]}", flush=True)
        changed = wait("babysitting to decide the change", lambda: decided(root, change), 1500, 15, process)
        changed = wait("the row to settle", lambda: (lambda e: e if e and e.get("row_head") == change else None)(decided(root, change)), 300, 10, process)
        evidence["change"] = {"head": change, "decided": changed}
        print(f"change decided: {changed.get('update')} group={changed.get('group')} note={changed.get('note')}", flush=True)

        (root / "stop").write_text("stop\n")
        process.wait(timeout=180)
        evidence["course_exit"] = process.returncode
        _, final_reviews = api("GET", f"{R}/pulls/{number}/reviews")
        evidence["reviews_after"] = [{"user": r["user"]["login"], "state": r["state"], "commit": r["commit_id"]} for r in final_reviews]
    except Exception as error:  # noqa: BLE001 - recorded, then the cleanup runs
        evidence["error"] = str(error)
        print(f"FAILED: {error}", flush=True)
    finally:
        if process is not None and process.poll() is None:
            (root / "stop").write_text("stop\n")
            try:
                process.wait(timeout=120)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=60)
        if log is not None:
            log.close()
        cleanup = []
        steps = [("close", lambda: number is not None and api("PATCH", f"{R}/pulls/{number}", {"state": "closed"}, token=token))]
        steps += [(f"branch {name}", lambda name=name: api("DELETE", f"{R}/git/refs/heads/{name}", expect=(204, 422))) for name in reversed(made)]
        for step, call in steps:
            try:
                call()
                cleanup.append(f"{step}: ok")
            except Exception as error:  # noqa: BLE001
                cleanup.append(f"{step}: {error}")
        evidence["cleanup"] = cleanup
        print("cleanup: " + "; ".join(cleanup), flush=True)
        evidence["rate_remaining"] = dict(REMAINING)
        (root / "evidence.json").write_text(json.dumps(evidence, indent=1) + "\n")
    return 0 if "error" not in evidence and evidence.get("course_exit") == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
