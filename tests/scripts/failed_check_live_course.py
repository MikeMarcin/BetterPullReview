#!/usr/bin/env python3
"""Exercise the failing-check control on MikeMarcin/BPR-Test ([[BPR-2081]]).

Run explicitly, outside CTest. The test creates its own draft pull request,
checks its exact commit locally and reports both results on GitHub. The
offscreen reader opens Checks and stops before invoking any agent. Closing
the pull request and removing the course branch run even on a reader failure.
"""

import argparse
import os
from pathlib import Path
import subprocess
import sys
import uuid

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from scripts.contained_temporary_support import contained_temporary_directory
from feedback_response_live_course import CourseFailure, GitHub, content, environment


REPO = "repos/MikeMarcin/BPR-Test"
REMOTE = "https://github.com/MikeMarcin/BPR-Test.git"
FILE = "synthetic/checks.cpp"
TEXT = "int count();\nint parse();\nint read_value() { return 0; }  \nint emit();\n"


def checkout(folder: Path, branch: str, head: str, base: str) -> None:
    env = {k: v for k, v in environment(False).items() if not k.startswith("GIT_")}
    env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT="0")

    def git(*args: str, cwd: Path = folder, check: bool = True) -> subprocess.CompletedProcess[str]:
        return subprocess.run(["git", "-c", "core.hooksPath=/nonexistent", *args], cwd=cwd,
                              env=env, capture_output=True, text=True, timeout=90, check=check)

    git("clone", "--quiet", "--single-branch", "--no-tags", "--branch", branch, REMOTE, str(folder), cwd=folder.parent)
    git("fetch", "--quiet", "origin", "refs/heads/main:refs/remotes/origin/main")
    git("symbolic-ref", "refs/remotes/origin/HEAD", "refs/remotes/origin/main")
    if git("rev-parse", "HEAD").stdout.strip() != head or git("rev-parse", "origin/main").stdout.strip() != base:
        raise CourseFailure("the published refs moved")
    if (folder / FILE).read_text() != TEXT:
        raise CourseFailure("the expected sample file is missing")
    lint = git("diff", "--check", base, head, "--", FILE, check=False)
    if lint.returncode != 2 or f"{FILE}:3:" not in lint.stdout:
        raise CourseFailure("the whitespace check did not flag exactly the intended line")


def publish_checks(github: GitHub, head: str) -> None:
    for name, result, description in (
        ("bpr-whitespace", "failure", "git diff --check found trailing whitespace on synthetic/checks.cpp line 3"),
        ("bpr-file-present", "success", "synthetic/checks.cpp has the expected four lines"),
    ):
        status = github.api("-X", "POST", f"{REPO}/statuses/{head}",
                            body={"state": result, "context": name, "description": description,
                                  "target_url": f"https://github.com/MikeMarcin/BPR-Test/blob/{head}/{FILE}#L3"})
        if status["state"] != result or status["context"] != name:
            raise CourseFailure("reported status mismatch")
    combined = github.api(f"{REPO}/commits/{head}/status")
    if combined["sha"] != head or combined["state"] != "failure":
        raise CourseFailure("GitHub has not observed the failing check")


def course(folder: Path, exercise) -> None:
    github = GitHub(700)
    if github.api("user")["login"] != "MikeMarcin":
        raise CourseFailure("the designated owner must already be active")
    branch = f"bpr-check-course/{uuid.uuid4().hex[:12]}"
    base = github.api(f"{REPO}/branches/main")["commit"]["sha"]
    number = None
    head = base
    created = github.api("-X", "POST", f"{REPO}/git/refs", "-f", f"ref=refs/heads/{branch}", "-f", f"sha={base}")
    if created.get("ref") != f"refs/heads/{branch}":
        raise CourseFailure("unexpected branch")
    try:
        made = github.api("-X", "PUT", f"{REPO}/contents/{FILE}",
                          body={"message": "Exercise the whitespace check", "content": content(TEXT), "branch": branch})
        head = made["commit"]["sha"]
        checkout(folder, branch, head, base)
        pull = github.api("-X", "POST", f"{REPO}/pulls", body={
            "title": "Disposable BetterPullReview check sample", "head": branch, "base": "main", "draft": True,
            "body": "Synthetic source with deliberate trailing whitespace. This course closes its own draft."})
        number = pull["number"]
        if pull["head"]["sha"] != head:
            raise CourseFailure("unexpected pull request head")
        print(f"FAILED_CHECK:pull={number} head={head} branch={branch}", flush=True)
        publish_checks(github, head)
        exercise(github, number, head, folder)
        after = github.api(f"{REPO}/pulls/{number}")
        if after["head"]["sha"] != head or after["head"]["ref"] != branch:
            raise CourseFailure("the course changed the hosted head")
    finally:
        if number is not None:
            closed = github.api("-X", "PATCH", f"{REPO}/pulls/{number}", "-f", "state=closed")
            if closed.get("state") != "closed":
                raise CourseFailure("sample pull request did not close")
        ref = github.api(f"{REPO}/git/ref/heads/{branch}")
        if ref["object"]["sha"] != head:
            raise CourseFailure(f"preserving changed branch {branch}")
        github.api("-X", "DELETE", f"{REPO}/git/refs/heads/{branch}")
        print(f"FAILED_CHECK:cleaned pull={number} branch={branch}", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tool", type=Path, required=True)
    options = parser.parse_args()
    tool = options.tool.resolve(strict=True)

    def inspect(github: GitHub, number: int, head: str, folder: Path) -> None:
        profile = folder.parent / "profile"
        profile.mkdir(mode=0o700)
        before = github.api(f"{REPO}/pulls/{number}")
        env = environment(False)
        env.update(QT_QPA_PLATFORM="offscreen", GIT_CONFIG_GLOBAL=os.devnull,
                   GIT_CONFIG_NOSYSTEM="1", GIT_TERMINAL_PROMPT="0")
        run = subprocess.run([str(tool), "--course", "failed-check", "--root", str(profile), "--pull", str(number),
                              "--login", "MikeMarcin"], env=env, stdin=subprocess.DEVNULL, capture_output=True,
                             text=True, timeout=440, check=False)
        for line in run.stdout.splitlines():
            if "failed-check:" in line or "live-second-account-course:fail" in line:
                print(line, flush=True)
        if run.returncode or "live-second-account-course:failed-check:pass" not in run.stdout:
            raise CourseFailure(f"the application reader exited {run.returncode}")
        after = github.api(f"{REPO}/pulls/{number}")
        if before["head"]["sha"] != head or any(before[key] != after[key] for key in ("comments", "review_comments", "state")):
            raise CourseFailure("the reader changed the review")

    with contained_temporary_directory(prefix="bpr-checks-") as root:
        course(Path(root).resolve() / "sample", inspect)


if __name__ == "__main__":
    main()
