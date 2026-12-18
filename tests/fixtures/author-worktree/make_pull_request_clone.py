#!/usr/bin/env python3
"""Makes a local clone of a fixture pull request's repository, without its branch.

[[BPR-2460]]. Author's worktree row sets a worktree up for a pull request that
was opened somewhere else: the owner's was a draft a remote agent had opened,
whose branch no local clone had. A tests-on build serves such a pull request
from `tests/fixtures/github/pull-requests/NAME`; this writes the local half,
from that fixture's own `objects.pack` and `construction.json`, so the
commits are the pull request's commits exactly:

    ROOT/hosted.git   "GitHub": a bare repository holding the base branch and
                      the pull request's head branch
    ROOT/REPOSITORY   a clone of it on the base branch. Its `origin` names the
                      fixture's host and repository, and its own configuration
                      rewrites that address to ROOT/hosted.git, so a fetch
                      reaches it without a network and no real repository is
                      touched. It has never fetched the pull request's branch.

[[BPR-2684]]. With `--worktree BRANCH` the author already has a worktree of
the clone on the pull request, as the owner had on 2026-12-18 ("yes I do have
a workspace locally but it is on GitHub already"): the clone fetches the pull
request's branch and ROOT/worktrees/BRANCH is added on a local branch of that
name tracking it, at the pull request's head.

Nothing is fetched from anywhere, nothing outside ROOT is written, and ROOT
must not exist yet: a path already there is never removed or reused.

Usage:
    make_pull_request_clone.py --fixture NAME --root ROOT [--git GIT] [--host HOST] [--worktree BRANCH]

Prints `CLONE:<path>`, `HOSTED:<path>`, `HEAD:<branch> <sha>` and
`BASE:<branch> <sha>` (and `WORKTREE:<path>` with `--worktree`), or
`MAKE_FAILED:<reason>` and exits 1.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

FIXTURES = Path(__file__).resolve().parents[1] / "github"


class failed(Exception):
    pass


def git(executable: str, directory: Path, *arguments: str, stdin: bytes | None = None) -> str:
    # The fixture's own identity and no hook, signing or line-ending setting
    # of the person running it; the clone made here keeps none of these but
    # the ones written into its own configuration below.
    command = [
        executable, "-c", "core.hooksPath=/nonexistent", "-c", "commit.gpgsign=false", "-c", "core.autocrlf=false",
        "-c", "init.defaultBranch=main", "-c", "protocol.file.allow=always", "-C", str(directory), *arguments,
    ]
    environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    environment["GIT_CONFIG_NOSYSTEM"] = "1"
    environment["GIT_CONFIG_GLOBAL"] = os.devnull
    environment["GIT_TERMINAL_PROMPT"] = "0"
    done = subprocess.run(command, input=stdin, capture_output=True, env=environment, check=False)
    if done.returncode != 0:
        raise failed(f"git {' '.join(arguments[:3])}: {done.stderr.decode(errors='replace').strip()[:300]}")
    return done.stdout.decode(errors="replace").strip()


def make(fixture: str, root: Path, executable: str, host: str | None, worktree: str | None = None) -> list[str]:
    source = FIXTURES / "pull-requests" / fixture
    pack = source / "objects.pack"
    construction = source / "construction.json"
    manifest = FIXTURES / "contracts" / "v1" / fixture / "manifest.json"
    for needed in (pack, construction, manifest):
        if not needed.is_file():
            raise failed(f"the fixture has no {needed.name}: {needed}")
    described = json.loads(construction.read_text(encoding="utf-8"))
    pull_request = described["pull_request"]
    repository = described["repository"]
    head, base = pull_request["head"], pull_request["base"]
    host = host or json.loads(manifest.read_text(encoding="utf-8"))["host"]
    address = f"https://{host}/{repository['owner']}/{repository['name']}.git"

    root.mkdir(parents=True, exist_ok=False)
    root = root.resolve()
    hosted = root / "hosted.git"
    hosted.mkdir()
    git(executable, hosted, "init", "--quiet", "--bare")
    git(executable, hosted, "index-pack", "--stdin", "--fix-thin", stdin=pack.read_bytes())
    git(executable, hosted, "update-ref", f"refs/heads/{base['ref']}", base["sha"])
    git(executable, hosted, "update-ref", f"refs/heads/{head['ref']}", head["sha"])
    git(executable, hosted, "symbolic-ref", "HEAD", f"refs/heads/{base['ref']}")
    git(executable, hosted, "fsck", "--connectivity-only")

    clone = root / repository["name"]
    git(executable, root, "clone", "--quiet", "--branch", base["ref"], str(hosted), str(clone))
    git(executable, clone, "remote", "set-url", "origin", address)
    git(executable, clone, "config", f"url.{hosted}.insteadOf", address)
    git(executable, clone, "config", "user.name", "BPR fixture")
    git(executable, clone, "config", "user.email", "fixture@example.invalid")
    git(executable, clone, "config", "commit.gpgsign", "false")
    # The clone was made before the pull request's branch existed on "GitHub".
    git(executable, clone, "update-ref", "-d", f"refs/remotes/origin/{head['ref']}")
    lines = [f"CLONE:{clone}", f"HOSTED:{hosted}", f"HEAD:{head['ref']} {head['sha']}", f"BASE:{base['ref']} {base['sha']}"]
    if worktree:
        # The author's own worktree, on a branch named their way that tracks the pull request's.
        folder = root / "worktrees" / worktree
        folder.parent.mkdir()
        git(executable, clone, "fetch", "--quiet", "origin", f"+refs/heads/{head['ref']}:refs/remotes/origin/{head['ref']}")
        git(executable, clone, "worktree", "add", "--quiet", "--track", "-b", worktree, str(folder), f"origin/{head['ref']}")
        lines.append(f"WORKTREE:{folder}")
    return lines


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fixture", required=True)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--git", default="git")
    parser.add_argument("--host", default=None, help="the host origin names; the fixture's own by default")
    parser.add_argument("--worktree", default=None, metavar="BRANCH", help="also add the author's worktree on the pull request, on this local branch")
    options = parser.parse_args()
    if not options.root.is_absolute():
        print("MAKE_FAILED:--root must be an absolute path")
        return 1
    if options.root.exists():
        print(f"MAKE_FAILED:{options.root} is already there; it is not removed or reused")
        return 1
    try:
        lines = make(options.fixture, options.root, options.git, options.host, options.worktree)
    except (failed, OSError, KeyError, ValueError) as error:
        print(f"MAKE_FAILED:{error}")
        return 1
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
