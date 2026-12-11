#!/usr/bin/env python3
"""RFC-BPR-0114 on Windows ([[BPR-2603]] AC5): the author's own Git commits
with a hook and pushes over HTTPS to MikeMarcin/BPR-Test (github.com).

Opt-in and run by hand; never a registered ctest row. It drives
`test_local_changes --live`, which opens `local_changes_host` on the clone
through the installed author-Git runner (on Windows: the handle restriction,
the kill-on-close job, no console window) and stages, commits, checks
GitHub and pushes exactly as Commit… and Push do in the window. The course:

1. Clones https://github.com/MikeMarcin/BPR-Test.git into a new contained
   temporary root, onto a new branch `bpr-winauthor-<time>-<random>`.
2. Installs a pre-commit and a pre-push hook that record that they ran and
   the shell that ran them (`uname -s`: MINGW64… is Git for Windows' sh).
3. Writes one new file and runs the driver.
4. Reads the branch back with `git ls-remote` and compares it with the
   clone's HEAD; checks both hook records.
5. Always, even after a failure: deletes the branch on BPR-Test if it is
   there, reads it again to see it is gone, and removes the root.

Credentials. With `--token-stdin` the first line of standard input is a
GitHub token. It is held in this process and given to Git only through the
environment of the processes the course starts: the configured credential
helpers are cleared for those processes and one helper that echoes the token
is set, both through `GIT_CONFIG_COUNT`, so nothing is written to the
Windows Credential Manager, a Git configuration file or the clone. Pipe it
in (`gh auth token --user MikeMarcin | ssh station python … --token-stdin`);
never put it on a command line. Without the option the course uses the
author's own helpers unchanged: on Windows that is Git Credential Manager,
whose sign-in window the owner answers (the attended wizard's step).

On Windows the driver needs what ctest gives the `local_changes` row: the
build's `Debug` folder and the pinned Qt's `bin` folder ahead on PATH.
Without them it ends before `main` (0xC00004BC) and the course fails.

It makes no REST call, so it spends none of the `gh` rate limit; Git's
HTTPS transfer is outside it. Nothing outside MikeMarcin/BPR-Test is
touched, and only the branch the course made is deleted.
"""
from __future__ import annotations

import argparse
import json
import os
import secrets
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import _retry_removal, make_contained_temporary_directory, rmtree_callback_arguments  # noqa: E402

URL = "https://github.com/MikeMarcin/BPR-Test.git"
PREFIX = "bpr-winauthor-"
PASS = "local-changes-live:pass"
TOKEN_VARIABLE = "BPR_LIVE_COURSE_TOKEN"
# Run by Git's shell; the token stays in the environment, never in argv.
HELPER = "!f() { test \"$1\" = get || exit 0; echo username=x-access-token; echo \"password=$" + TOKEN_VARIABLE + "\"; }; f"
HOOK = "#!/bin/sh\nprintf '%s %s\\n' \"{name}\" \"$(uname -s)\" >> \"$(git rev-parse --git-dir)/bpr-{name}-ran\"\n"


def environment(token: str | None) -> dict[str, str]:
    """The course's environment: the author's own, with only the token's helper added when given."""
    values = dict(os.environ)
    values["GIT_TERMINAL_PROMPT"] = "0"
    if token is not None:
        values[TOKEN_VARIABLE] = token
        values["GIT_CONFIG_COUNT"] = "2"
        values["GIT_CONFIG_KEY_0"] = "credential.helper"
        values["GIT_CONFIG_VALUE_0"] = ""
        values["GIT_CONFIG_KEY_1"] = "credential.helper"
        values["GIT_CONFIG_VALUE_1"] = HELPER
    return values


def git(executable: str, arguments: list[str], env: dict[str, str], cwd: Path | None = None, check: bool = True) -> str:
    completed = subprocess.run([executable, *arguments], cwd=cwd, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300, check=False)
    if check and completed.returncode != 0:
        raise RuntimeError(f"git {' '.join(arguments[:2])} failed ({completed.returncode}): {completed.stderr.strip()[:2000]}")
    return completed.stdout.strip()


def hosted_tip(executable: str, branch: str, env: dict[str, str], cwd: Path) -> str:
    listed = git(executable, ["ls-remote", "--heads", "--", URL, f"refs/heads/{branch}"], env, cwd)
    return listed.split("\t", 1)[0] if listed else ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--course", required=True, type=Path, help="the build's test_local_changes executable")
    parser.add_argument("--git", default=shutil.which("git"), help="the author's Git, as the application finds it (default: the first on PATH)")
    parser.add_argument("--token-stdin", action="store_true", help="read a GitHub token from standard input's first line")
    parser.add_argument("--report", type=Path, help="write the result here as JSON")
    arguments = parser.parse_args()
    if not arguments.git:
        print("author-git-live-course: no Git on PATH; name it with --git", file=sys.stderr)
        return 2

    token = None
    if arguments.token_stdin:
        token = sys.stdin.readline().strip()
        if not token:
            print("author-git-live-course: no token on standard input", file=sys.stderr)
            return 2
    env = environment(token)
    branch = f"{PREFIX}{time.strftime('%Y%m%d-%H%M%S', time.gmtime())}-{secrets.token_hex(3)}"
    root = make_contained_temporary_directory(prefix="author-git-live-").resolve()
    clone = root / "BPR-Test"
    report: dict[str, object] = {"branch": branch, "platform": sys.platform, "credential": "token helper" if token else "author's own helpers"}
    pushed = False
    try:
        report["git_version"] = git(arguments.git, ["--version"], env)
        git(arguments.git, ["clone", "--quiet", "--", URL, str(clone)], env, root)
        git(arguments.git, ["checkout", "--quiet", "-b", branch], env, clone)
        hooks = Path(git(arguments.git, ["rev-parse", "--git-path", "hooks"], env, clone))
        hooks = hooks if hooks.is_absolute() else clone / hooks
        for name in ("pre-commit", "pre-push"):
            (hooks / name).write_bytes(HOOK.replace("{name}", name).encode())
            (hooks / name).chmod(0o755)
        (clone / PREFIX.rstrip("-")).mkdir()
        (clone / PREFIX.rstrip("-") / f"{branch}.txt").write_bytes(f"Disposable, from the author-Git live course on {sys.platform}.\r\nDeleted after the course.\n".encode())

        started = time.monotonic()
        run = subprocess.run([str(arguments.course), "--live", arguments.git, str(clone), branch], env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=900, check=False)
        report["driver_seconds"] = round(time.monotonic() - started, 1)
        report["driver_exit"] = run.returncode
        report["driver_output"] = [line for line in run.stdout.splitlines() if line.startswith(("LIVE_", "local-changes-live", "FAIL", "expect"))][:20]
        if run.returncode != 0 or PASS not in run.stdout:
            report["driver_stderr"] = run.stderr[-2000:]
        head = git(arguments.git, ["rev-parse", "HEAD"], env, clone)
        tip = hosted_tip(arguments.git, branch, env, clone)
        pushed = bool(tip)
        git_dir = Path(git(arguments.git, ["rev-parse", "--absolute-git-dir"], env, clone))
        records = {name: (git_dir / f"bpr-{name}-ran").read_text().strip() if (git_dir / f"bpr-{name}-ran").exists() else "" for name in ("pre-commit", "pre-push")}
        report.update({"head": head, "hosted_tip": tip, "hooks": records, "subject": git(arguments.git, ["log", "-1", "--format=%s"], env, clone)})
        checks = {
            "driver passed": run.returncode == 0 and PASS in run.stdout,
            "the pre-commit hook ran": bool(records["pre-commit"]),
            "the pre-push hook ran": bool(records["pre-push"]),
            "GitHub's branch is the clone's HEAD": tip == head,
        }
        report["checks"] = checks
        report["passed"] = all(checks.values())
    except Exception as error:  # noqa: BLE001 - reported, then cleaned up
        report["error"] = str(error)
        report["passed"] = False
    finally:
        try:
            # Only the branch this course named, and only when it is there.
            if (pushed or hosted_tip(arguments.git, branch, env, root)) and (clone / ".git").exists():
                git(arguments.git, ["push", "--quiet", "--no-verify", "--", URL, f":refs/heads/{branch}"], env, clone)
            report["branch_deleted"] = not hosted_tip(arguments.git, branch, env, root)
        except Exception as error:  # noqa: BLE001
            report["cleanup_error"] = str(error)
            report["branch_deleted"] = False
        shutil.rmtree(root, **rmtree_callback_arguments(_retry_removal))
    text = json.dumps(report, indent=2)
    if arguments.report:
        arguments.report.write_text(text + "\n")
    print(text)
    print("author-git-live-course:" + ("pass" if report["passed"] and report.get("branch_deleted") else "fail"))
    return 0 if report["passed"] and report.get("branch_deleted") else 1


if __name__ == "__main__":
    sys.exit(main())
