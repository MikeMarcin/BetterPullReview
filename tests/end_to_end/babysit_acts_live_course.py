#!/usr/bin/env python3
"""RFC-BPR-0139 AC11 ([[BPR-2557]]): babysitting's two acts on a real pull
request of mine on MikeMarcin/BPR-Test (github.com).

Opt-in and run by hand on macOS; never a registered ctest row. It spends the
active `gh` account's rate limit and the test account's (MikeMarcinTest, by
`gh auth token --user MikeMarcinTest` per command; never `gh auth switch`).

BPR-Test runs no GitHub Actions and does not require branches to be up to
date, so nothing there can be rerun and no pull request is ever behind. The
owner allowed turning both on for this run only (2026-12-09: "you can do an
action but turn it back off after you're done testing"). The course:

1. Records Actions permissions, the workflow permissions, main's protection,
   the rulesets and the repository's merge settings into DIR/before.json.
2. Turns on GitHub Actions and main's "require branches to be up to date",
   and nothing else.
3. Opens a disposable pull request on `main` as the active account with a
   workflow whose `bpr-required-check` job times out while PREFIX/slow exists.
4. Runs `live_second_account_course --course babysit-acts` offscreen: Babysit,
   then Rerun checks: Checks that did not finish and Merge the base in, in
   Babysitting Options….
5. Rerun leg: reads the check runs of the head itself until the timed-out job
   was rerun once and timed out again, and a later read sent no third run.
6. Merge leg: pushes a commit removing PREFIX/slow, waits for the check to
   pass, approves as the test account, then moves main one commit ahead. Reads
   the pull request until its head is a merge of that main commit, and a later
   read made no second update.
7. Always, even after a failure: closes the pull request, deletes its branch
   and its workflow runs, restores both settings, reads everything again into
   DIR/after.json and compares the settings with DIR/before.json.

Main stays one commit ahead after the merge leg. Its protection refuses a
force update for every account (`allow_force_pushes: false`), so main cannot
be put back without a third setting, which the owner did not allow; on
2026-12-09 the owner kept the first run's commit (`7a0056dd2`, [[BPR-2557]]).
Each run adds one commit, PREFIX/base.txt, and records where main was and is.

It reads `X-RateLimit-Remaining` from every response and stops below
`--minimum-rate` (default 500). Nothing outside MikeMarcin/BPR-Test is
touched.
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
TEST_ACCOUNT = "MikeMarcinTest"
REQUIRED_CHECK = "bpr-required-check"
REMAINING: dict[str, int] = {}
MINIMUM = [500]
UNFINISHED = {"timed_out", "cancelled", "startup_failure", "stale"}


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


def settings() -> dict:
    snapshot = {}
    for name, suffix in (("perm", "/actions/permissions"), ("workflow", "/actions/permissions/workflow"), ("protection", "/branches/main/protection"), ("rulesets", "/rulesets"), ("repo", "")):
        _, data = api("GET", R + suffix)
        if name == "repo":
            data = {k: data.get(k) for k in ("allow_update_branch", "allow_merge_commit", "allow_squash_merge", "allow_rebase_merge", "default_branch", "delete_branch_on_merge")}
        snapshot[name] = data
    _, ref = api("GET", f"{R}/git/ref/heads/main")
    snapshot["main"] = ref["object"]["sha"]
    return snapshot


def commit(parent: str, message: str, files: dict[str, str | None]) -> str:
    _, parent_commit = api("GET", f"{R}/git/commits/{parent}")
    tree = [{"path": p, "mode": "100644", "type": "blob", **({"content": c} if c is not None else {"sha": None})} for p, c in files.items()]
    _, made_tree = api("POST", f"{R}/git/trees", {"base_tree": parent_commit["tree"]["sha"], "tree": tree})
    _, made = api("POST", f"{R}/git/commits", {"message": message, "tree": made_tree["sha"], "parents": [parent]})
    return made["sha"]


def runs_of(sha: str) -> list[dict]:
    _, data = api("GET", f"{R}/commits/{sha}/check-runs?check_name={REQUIRED_CHECK}&filter=all&per_page=50")
    return sorted(({"id": r["id"], "status": r["status"], "conclusion": r["conclusion"], "started_at": r["started_at"]} for r in data["check_runs"]), key=lambda r: r["id"])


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
    report = root / "acts.jsonl"
    if not report.exists():
        return []
    return [json.loads(line) for line in report.read_text().splitlines() if line.strip()]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--course", required=True, type=Path, help="build/dev/tests/end_to_end/live_second_account_course")
    parser.add_argument("--root", type=Path, help="a directory for the run, made here (it must not exist); default: a new private temporary directory")
    parser.add_argument("--minimum-rate", type=int, default=500)
    arguments = parser.parse_args()
    MINIMUM[0] = arguments.minimum_rate
    if arguments.root is None:
        root = make_contained_temporary_directory(prefix="babysit-acts-live-").resolve()
    else:
        root = arguments.root.resolve()
        root.mkdir(mode=0o700)
    os.chmod(root, 0o700)
    print(f"root: {root}", flush=True)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    prefix = f"babysit-acts-live-{stamp}"
    branch = f"{prefix}/head"
    workflow = f".github/workflows/{prefix}.yml"
    evidence: dict = {"stamp": stamp, "branch": branch}

    before = settings()
    (root / "before.json").write_text(json.dumps(before, indent=1, sort_keys=True) + "\n")
    print(f"before: actions={before['perm']} strict={before['protection']['required_status_checks']['strict']} main={before['main']} remaining={REMAINING}", flush=True)
    process = None
    log = None
    number = None
    try:
        # Only what AC11 needs.
        api("PUT", f"{R}/actions/permissions", {"enabled": True, "allowed_actions": "all"}, expect=(204,))
        api("PATCH", f"{R}/branches/main/protection/required_status_checks", {"strict": True})
        print("turned on: GitHub Actions; main requires branches to be up to date", flush=True)

        yaml = (
            f"name: {prefix}\n"
            "on: pull_request\n"
            "permissions:\n  contents: read\n"
            "jobs:\n"
            "  required:\n"
            f"    name: {REQUIRED_CHECK}\n"
            "    runs-on: ubuntu-latest\n"
            "    timeout-minutes: 1\n"
            "    steps:\n"
            "      - uses: actions/checkout@v4\n"
            "      - run: |\n"
            f"          if [ -f {prefix}/slow ]; then echo 'slow, past the timeout'; sleep 180; fi\n"
            "          echo done\n"
        )
        head = commit(before["main"], f"{prefix}: a check that times out", {workflow: yaml, f"{prefix}/slow": "While this file exists the required check times out.\n"})
        api("POST", f"{R}/git/refs", {"ref": f"refs/heads/{branch}", "sha": head})
        _, pull = api("POST", f"{R}/pulls", {"title": f"Babysit acts live course {stamp}", "head": branch, "base": "main",
                                              "body": "Disposable pull request for babysitting's two acts (RFC-BPR-0139 AC11). Closed by the course."})
        number = pull["number"]
        evidence["number"] = number
        token = subprocess.run(["gh", "auth", "token", "--user", TEST_ACCOUNT], capture_output=True, text=True, check=True).stdout.strip()
        print(f"prepared: #{number} head={head} remaining={REMAINING}", flush=True)

        command = [str(arguments.course), "--course", "babysit-acts", "--root", str(root), "--pull", str(number)]
        log = (root / "course.log").open("w")
        process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=dict(os.environ, QT_QPA_PLATFORM="offscreen"))
        print(f"course pid {process.pid}", flush=True)
        wait("both acts on", lambda: any(e["step"] == "on" for e in entries(root)), 600, 5, process)
        print("babysitting with both acts on", flush=True)

        # Rerun leg: the first run times out; babysitting reruns it once.
        two = wait("a rerun of the timed-out check, timed out again",
                   lambda: (lambda runs: runs if len(runs) >= 2 and all(r["status"] == "completed" for r in runs) else None)(runs_of(head)), 1500, 20, process)
        print(f"rerun leg: check runs on {head[:9]}: {two}", flush=True)
        reads = len(entries(root))
        wait("two more babysat reads", lambda: len(entries(root)) >= reads + 2, 900, 15, process)
        after_reads = runs_of(head)
        evidence["rerun"] = {"head": head, "runs": two, "runs_after_two_more_reads": after_reads}
        print(f"after two more reads: {len(after_reads)} runs", flush=True)

        # Merge leg: the check passes, the test account approves, main moves.
        fixed = commit(head, f"{prefix}: the check passes", {f"{prefix}/slow": None})
        api("PATCH", f"{R}/git/refs/heads/{branch}", {"sha": fixed})
        wait("the check to pass on the new head", lambda: any(r["conclusion"] == "success" for r in runs_of(fixed)), 900, 15, process)
        api("POST", f"{R}/pulls/{number}/reviews", {"commit_id": fixed, "event": "APPROVE", "body": "Babysit acts live course: approved."}, token=token)
        base = commit(before["main"], f"{prefix}: main moves ahead", {f"{prefix}/base.txt": "main moved for the babysitting merge course; removed after it.\n"})
        api("PATCH", f"{R}/git/refs/heads/main", {"sha": base})
        print(f"merge leg: head {fixed[:9]} green and approved; main moved to {base[:9]}", flush=True)

        def merged():
            _, current = api("GET", f"{R}/pulls/{number}")
            sha = current["head"]["sha"]
            if sha == fixed:
                return None
            _, made = api("GET", f"{R}/git/commits/{sha}")
            return {"head": sha, "parents": [p["sha"] for p in made["parents"]], "message": made["message"], "author": made["author"]["name"]}

        update = wait("the head to become a merge of main", merged, 1200, 20, process)
        print(f"merged: {update}", flush=True)
        reads = len(entries(root))
        wait("two more babysat reads", lambda: len(entries(root)) >= reads + 2, 900, 15, process)
        _, commits = api("GET", f"{R}/pulls/{number}/commits?per_page=50")
        _, final = api("GET", f"{R}/pulls/{number}")
        evidence["merge"] = {"fixed": fixed, "base": base, "update": update, "head_after_two_more_reads": final["head"]["sha"],
                             "commits": [{"sha": c["sha"], "parents": [p["sha"] for p in c["parents"]], "message": c["commit"]["message"].splitlines()[0]} for c in commits]}

        (root / "stop").write_text("stop\n")
        process.wait(timeout=180)
        evidence["course_exit"] = process.returncode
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
        evidence["log"] = entries(root)[-1].get("log") if entries(root) else None
        cleanup = []
        for step, call in (
            ("close", lambda: number is not None and api("PATCH", f"{R}/pulls/{number}", {"state": "closed"})),
            ("runs", lambda: [api("DELETE", f"{R}/actions/runs/{run['id']}", expect=(204,)) for run in api("GET", f"{R}/actions/runs?per_page=100")[1]["workflow_runs"] if run["head_branch"] == branch]),
            ("branch", lambda: api("DELETE", f"{R}/git/refs/heads/{branch}", expect=(204, 422))),
            ("strict", lambda: api("PATCH", f"{R}/branches/main/protection/required_status_checks", {"strict": before["protection"]["required_status_checks"]["strict"]})),
            ("actions", lambda: api("PUT", f"{R}/actions/permissions", {"enabled": before["perm"]["enabled"]}, expect=(204,))),
        ):
            try:
                call()
                cleanup.append(f"{step}: ok")
            except Exception as error:  # noqa: BLE001
                cleanup.append(f"{step}: {error}")
        evidence["cleanup"] = cleanup
        print("cleanup: " + "; ".join(cleanup), flush=True)
        MINIMUM[0] = 0
        after = settings()
        (root / "after.json").write_text(json.dumps(after, indent=1, sort_keys=True) + "\n")
        evidence["main"] = {"before": before["main"], "after": after["main"]}
        evidence["restored"] = {k: v for k, v in after.items() if k != "main"} == {k: v for k, v in before.items() if k != "main"}
        evidence["rate_remaining"] = dict(REMAINING)
        (root / "evidence.json").write_text(json.dumps(evidence, indent=1) + "\n")
        print(f"settings restored exactly: {evidence['restored']}; main {before['main'][:9]} -> {after['main'][:9]} (kept)", flush=True)
    return 0 if "error" not in evidence and evidence.get("restored") and evidence.get("course_exit") == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
