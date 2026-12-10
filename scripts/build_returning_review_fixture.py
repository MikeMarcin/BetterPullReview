#!/usr/bin/env python3
"""RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). Writes the returning-review
contracts from conventional-comments-v1.

The same nested-folders pull request, read by `jiayin`, a reviewer who
reviewed it at its first head and commented in the line-12 thread there:

- `returning-review-v1`: the review and the comment are on the first head,
  `b20cb443`, which the next push's pack holds. Served under
  `--epoch-fixture-phase reuse`, the head is the next push and both returning
  questions are offered.

RFC-BPR-0128 ([[BPR-2165]]): Was this addressed? is asked of any thread, its
baseline the commit the thread started on (Q6). Every thread but README.md's
starts on the first head, by whoever wrote it; README.md's starts on the next
push, so nothing has followed it. The commit list is the next push's alone
(a rebased branch), so a press reads its threads without a commit count.

RFC-BPR-0140 ([[BPR-2559]]). Two babysat reviewed pull requests of
`bpr-fixtures/babysat-update`, read by `octo-reviewer`, who reviewed each at its first
head. Both updates merge the base branch in; see `babysat_update_build` below
and `tests/fixtures/github/pull-requests/babysat-update-v1/README.md`:

- `babysat-update-v1` (#31) at its first head, `babysat-update-later-v1` at
  its update: one file the update changes is new, and a file is uninteresting
  for each of the four reasons;
- `babysat-quiet-update-v1` (#32) and `babysat-quiet-update-later-v1`: every
  file the update changes is uninteresting.

Synthetic public test data; nothing is fetched. Two runs write the same
bytes.

    python3 scripts/build_returning_review_fixture.py tests/fixtures/github/contracts/v1
"""

import copy
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_nested_folders_fixture as nested  # noqa: E402
import build_recorded_pull_request_pack as pack  # noqa: E402
from contained_temporary_support import contained_temporary_directory  # noqa: E402

FIRST_HEAD = "b20cb443428212543f5911e091a0ffeb407d23cf"
NEXT_HEAD = "2222222222222222222222222222222222222222"
REVIEWER = {"login": "jiayin", "node_id": "U_fixture_jiayin"}
# The babysat update's reviewer is the account Home's discovery fixture serves
# as the viewer, so Home reads my own approval on the row.
BABYSAT_REVIEWER = {"login": "octo-reviewer", "node_id": "U_fixture_viewer"}


def write(path: Path, value) -> None:
    path.write_text(json.dumps(value, indent="\t", ensure_ascii=False) + "\n", encoding="utf-8")


def build(root: Path, name: str, reviewed: str) -> None:
    source = root / "conventional-comments-v1"
    target = root / name
    if target.exists():
        shutil.rmtree(target)
    shutil.copytree(source, target)
    responses = target / "responses"
    viewer = json.loads((responses / "viewer.json").read_text(encoding="utf-8"))
    viewer.update({"login": REVIEWER["login"], "name": REVIEWER["login"], "node_id": REVIEWER["node_id"]})
    write(responses / "viewer.json", viewer)
    write(responses / "reviews.json", [{
        "body": "suggestion: Clamp the resize before the next frame.",
        "commit_id": reviewed,
        "id": 7101,
        "node_id": "PRR_rr_1",
        "state": "COMMENTED",
        "user": copy.deepcopy(REVIEWER),
    }])
    threads = json.loads((responses / "review_threads.json").read_text(encoding="utf-8"))
    for thread in threads["data"]["repository"]["pullRequest"]["reviewThreads"]["nodes"]:
        for comment in thread["comments"]["nodes"]:
            # The reviewer's own comments: only the line-12 thread's carries
            # the commit it was written on, so only it is offered.
            if thread["id"] == "PRRT_cc_2" and comment["author"]["login"] == REVIEWER["login"]:
                comment["originalCommit"] = {"oid": reviewed}
                comment["commit"] = {"oid": reviewed}
    # Look ask-v002 (owner, 2026-11-14: "cant tell missing mock agent and
    # response"): the pull request's Was this addressed? reaches more threads
    # than Q5's five, so its confirmation shows. A seventh, on slider.cpp.
    connection = threads["data"]["repository"]["pullRequest"]["reviewThreads"]
    extra = copy.deepcopy(connection["nodes"][5])
    extra.update({"id": "PRRT_cc_7", "path": "src/ui/widgets/slider.cpp", "line": 3, "originalLine": 3})
    extra["comments"]["nodes"] = extra["comments"]["nodes"][:1]
    extra["comments"]["nodes"][0].update({
        "author": {"id": "U_fixture_tbutler", "login": "tbutler"},
        "bodyText": "issue: the slider accepts a value past its maximum.",
        "id": "PRRC_cc_7_1",
        "line": 3,
        "originalLine": 3,
        "path": "src/ui/widgets/slider.cpp",
    })
    extra["comments"]["pageInfo"] = {"endCursor": "Y3Vyc29yOlBSUkNfY2NfN18x", "hasNextPage": False}
    extra["comments"]["totalCount"] = 1
    connection["nodes"].append(extra)
    connection["totalCount"] = len(connection["nodes"])
    connection["pageInfo"]["endCursor"] = "Y3Vyc29yOlBSUlRfY2NfNw=="
    for thread in threads["data"]["repository"]["pullRequest"]["reviewThreads"]["nodes"]:
        first = thread["comments"]["nodes"][0]
        start = NEXT_HEAD if thread["path"] == "README.md" else reviewed
        first.setdefault("originalCommit", {"oid": start})
        first.setdefault("commit", {"oid": start})
    write(responses / "review_threads.json", threads)


# RFC-BPR-0140 ([[BPR-2559]]). The babysat-update repository.
#
#   B0 --------------- T             main: T presents with vsync and lands the
#    \\                  \\            pull request's legacy.cpp fix by itself
#     H1 (reviewed) --- M --- H2     #31: M merges main in, H2 ignores repeated
#                             \\           keys and regenerates the schema
#                              H2q   #32: H2q only regenerates the schema
#
# What each file of an update is, at the returning point H1 against B0 and at
# the new head against T:
#
# - src/app/render.cpp: the same change at both ends, main's vsync line
#   merged in around it: uninteresting, the same change as I saw;
# - generated/schema.pb.cc: regenerated, and `linguist-generated` in
#   .gitattributes: uninteresting, generated;
# - docs/notes.md: changed again; the course and the look exclude it first:
#   uninteresting, excluded;
# - src/app/legacy.cpp: main made the same fix, so the pull request no longer
#   changes it: uninteresting, no longer in the pull request;
# - src/input/keys.cpp (#31 only): a new line: interesting;
# - src/app/util.cpp: unchanged by either update.
BABYSAT_OWNER = "bpr-fixtures"
BABYSAT_NAME = "babysat-update"
BABYSAT_AUTHOR = "octo-author"
BABYSAT_PACK = "babysat-update-v1"
# What GitHub serves as each commit's date: the review on the first head,
# the update days later.
BABYSAT_DATES = {"H1": "2026-12-01T10:00:00Z", "M": "2026-12-03T09:30:00Z", "H2": "2026-12-03T09:45:00Z", "H2q": "2026-12-03T09:45:00Z"}


def code(*text: str) -> str:
    return "".join(f"{line}\n" for line in text)


RENDER_B0 = (
    '#include "render.hpp"', "", "namespace app {", "\tvoid renderer::begin_frame()", "\t{", "\t\t++Frame;", "\t\tCleared = false;", "\t}", "",
    "\tvoid renderer::resize(const int aWidth, const int aHeight)", "\t{", "\t\tWidth  = aWidth;", "\t\tHeight = aHeight;", "\t}", "",
    "\tvoid renderer::draw(const scene& aScene)", "\t{", "\t\tfor (const auto& item : aScene.Items) {", "\t\t\tBatch.add(item);", "\t\t}",
    "\t\tBatch.flush();", "\t}", "", "\tvoid renderer::present()", "\t{", "\t\tSwap.present();", "\t}", "}",
)


def render(clamp: bool, vsync: bool) -> str:
    lines = list(RENDER_B0)
    if clamp:
        lines[11] = "\t\tWidth  = std::max(aWidth, 1);"
        lines[12] = "\t\tHeight = std::max(aHeight, 1);"
    if vsync:
        lines[25] = "\t\tSwap.present(VSync);"
    return code(*lines)


def keys(clamp: bool, repeat: bool) -> str:
    lines = ['#include "keys.hpp"', "", "namespace input {", "\tauto key_state::press(const key aKey) -> bool", "\t{",
             "\t\tconst auto index = static_cast<std::size_t>(aKey);", "\t\tDown[index] = true;", "\t\treturn true;", "\t}", "}"]
    if clamp:
        lines[5:6] = ["\t\tconst auto index = std::min(static_cast<std::size_t>(aKey), Down.size() - 1U);"]
    if repeat:
        lines[6:8] = ["\t\tconst auto repeated = Down[index];", "\t\tDown[index] = true;", "\t\treturn !repeated;"]
    return code(*lines)


def legacy(fixed: bool) -> str:
    return code("namespace app {", "\t// The old software path, kept for headless runs.", "\tauto legacy_scale(const int aValue) -> int", "\t{",
                "\t\treturn aValue / 2;" if not fixed else "\t\treturn aValue > 1 ? aValue / 2 : 1;", "\t}", "}")


def util(clamped: bool) -> str:
    return code("namespace app {", "\tauto clamp_size(const int aValue) -> int", "\t{",
                "\t\treturn aValue;" if not clamped else "\t\treturn aValue < 1 ? 1 : aValue;", "\t}", "}")


def schema(revision: int) -> str:
    fields = ["frame", "width", "height", "vsync", "repeat"][: 2 + revision]
    lines = ["// Generated by protoc from schema.proto. Do not edit.", f"// revision {revision}", "namespace schema {"]
    lines += [f"\tconst char* const field_{index} = \"{name}\";" for index, name in enumerate(fields)]
    lines += ["}"]
    return code(*lines)


def notes(stage: int) -> str:
    text = ["# Frame notes", "", "The renderer clears once per frame."]
    if stage >= 1:
        text += ["", "Sizes are clamped to one pixel before the frame starts."]
    if stage >= 2:
        text += ["", "Repeated keys are ignored until the key is released."]
    return code(*text)


ATTRIBUTES = code("generated/** linguist-generated")


def babysat_git(repository: str, *arguments: str) -> str:
    result = pack.run(repository, *arguments)
    if result.returncode != 0:
        raise RuntimeError(f"git {' '.join(arguments)}: {result.stderr}")
    return result.stdout.strip()


def babysat_write(repository: str, files: dict[str, str]) -> None:
    for path, text in files.items():
        target = Path(repository) / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(text.encode("utf-8"))


def babysat_commit(repository: str, files: dict[str, str], message: str) -> str:
    babysat_write(repository, files)
    babysat_git(repository, "add", "-A")
    babysat_git(repository, "commit", "-q", "-m", message)
    return babysat_git(repository, "rev-parse", "HEAD")


def babysat_history(repository: str) -> dict[str, str]:
    subprocess.run(["git", "init", "-q", "--initial-branch=main", repository], check=True, capture_output=True,
                   env={**os.environ, **pack.FIXTURE_ENVIRONMENT})
    commits = {}
    commits["B0"] = babysat_commit(repository, {
        ".gitattributes": ATTRIBUTES, "src/app/render.cpp": render(False, False), "src/input/keys.cpp": keys(False, False),
        "src/app/legacy.cpp": legacy(False), "src/app/util.cpp": util(False), "generated/schema.pb.cc": schema(0), "docs/notes.md": notes(0),
    }, "Start the frame loop")
    commits["T"] = babysat_commit(repository, {"src/app/render.cpp": render(False, True), "src/app/legacy.cpp": legacy(True)},
                                  "Present with vsync and fix the legacy scale")
    babysat_git(repository, "checkout", "-q", "-b", "clamp-sizes", commits["B0"])
    commits["H1"] = babysat_commit(repository, {
        "src/app/render.cpp": render(True, False), "src/input/keys.cpp": keys(True, False), "src/app/legacy.cpp": legacy(True),
        "src/app/util.cpp": util(True), "generated/schema.pb.cc": schema(1), "docs/notes.md": notes(1),
    }, "Clamp sizes and keys before the frame")
    babysat_git(repository, "merge", "-q", "--no-ff", "-m", "Merge branch 'main' into clamp-sizes", commits["T"])
    commits["M"] = babysat_git(repository, "rev-parse", "HEAD")
    commits["H2"] = babysat_commit(repository, {"src/input/keys.cpp": keys(True, True), "generated/schema.pb.cc": schema(3), "docs/notes.md": notes(2)},
                                   "Ignore repeated keys")
    babysat_git(repository, "checkout", "-q", commits["M"])
    commits["H2q"] = babysat_commit(repository, {"generated/schema.pb.cc": schema(2), "docs/notes.md": notes(2)}, "Regenerate the schema")
    return commits


def babysat_files(repository: str, base: str, head: str) -> list[dict]:
    """GitHub's Files changed for `base...head`, contents included."""
    merge_base = babysat_git(repository, "merge-base", base, head)
    names = babysat_git(repository, "diff", "--name-only", merge_base, head).splitlines()
    files = []
    for path in sorted(names):
        before = pack.run(repository, "show", f"{merge_base}:{path}")
        after = babysat_git(repository, "show", f"{head}:{path}") + "\n"
        old = before.stdout if before.returncode == 0 else None
        text, additions, deletions = nested.patch(old, after)
        entry = {"additions": additions, "changes": additions + deletions, "deletions": deletions, "filename": path,
                 "head_content_base64": nested.encode(after), "patch": text, "sha": nested.blob_sha(after),
                 "status": "added" if old is None else "modified"}
        if old is not None:
            entry["base_content_base64"] = nested.encode(old)
        files.append(entry)
    return files


def babysat_construction(repository: str, commits: dict[str, str], number: int, title: str, head: str, base: str, listed: list[str],
                         ref: str) -> dict:
    files = babysat_files(repository, commits[base], commits[head])
    history = []
    for name in listed:
        sha = commits[name]
        parents = babysat_git(repository, "rev-list", "--parents", "-n", "1", sha).split()[1:]
        message = babysat_git(repository, "log", "-1", "--format=%s", sha)
        history.append({"author": {"date": "2020-01-01T00:00:00Z", "name": BABYSAT_AUTHOR}, "committer": {"date": BABYSAT_DATES[name]},
                        "message": message, "parents": parents, "sha": sha})
    return {
        "commits": history,
        "constructed": "Synthetic RFC-BPR-0140 babysat update written by scripts/build_returning_review_fixture.py; not a recording",
        "files": files,
        "packed_history": True,
        "serve_parents": True,
        "pull_request": {
            "additions": sum(entry["additions"] for entry in files), "author": {"login": BABYSAT_AUTHOR},
            "base": {"ref": "main", "sha": commits[base]},
            "body": "Synthetic course: a reviewed pull request whose update merges the base branch in.\n",
            "changed_files": len(files), "commits": len(history), "deletions": sum(entry["deletions"] for entry in files),
            "head": {"ref": ref, "sha": commits[head]}, "number": number, "state": "open", "title": title,
        },
        "repository": {"name": BABYSAT_NAME, "owner": BABYSAT_OWNER},
    }


def babysat_contract(source: Path, root: Path, construction: dict, name: str, reviewed: str, fixture: Path) -> None:
    recording = fixture / f"{name}.json"
    recording.write_text(json.dumps(construction, indent="\t", sort_keys=True) + "\n", encoding="utf-8", newline="\n")
    target = root / name
    if target.exists():
        shutil.rmtree(target)
    subprocess.run([sys.executable, str(source / "scripts/build_recorded_pull_request_contract.py"), str(recording), str(target)],
                   check=True, capture_output=True)
    responses = target / "responses"
    write(responses / "viewer.json", {"id": 1, "login": BABYSAT_REVIEWER["login"], "name": BABYSAT_REVIEWER["login"], "node_id": BABYSAT_REVIEWER["node_id"]})
    write(responses / "reviews.json", [{
        "body": "Looks right; one question on the key clamp.",
        "commit_id": reviewed,
        "id": 7301 + construction["pull_request"]["number"],
        "node_id": f"PRR_bu_{construction['pull_request']['number']}",
        "state": "COMMENTED",
        "user": copy.deepcopy(BABYSAT_REVIEWER),
    }])


def babysat_update_build(root: Path) -> int:
    source = Path(__file__).resolve().parents[1]
    fixture = root.parent.parent / "pull-requests" / BABYSAT_PACK
    fixture.mkdir(parents=True, exist_ok=True)
    with contained_temporary_directory() as repository:
        commits = babysat_history(repository)
        checks = {
            "render.cpp is the same change": babysat_git(repository, "diff", commits["B0"], commits["H1"], "--", "src/app/render.cpp").split("@@")[-1]
            == babysat_git(repository, "diff", commits["T"], commits["H2"], "--", "src/app/render.cpp").split("@@")[-1],
            "legacy.cpp leaves the pull request": not babysat_git(repository, "diff", commits["T"], commits["H2"], "--", "src/app/legacy.cpp"),
            "the update merges main": babysat_git(repository, "merge-base", commits["T"], commits["H2"]) == commits["T"],
        }
        failed = [name for name, held in checks.items() if not held]
        if failed:
            print(f"BABYSAT_UPDATE_REFUSED:{failed}", file=sys.stderr)
            return 1
        builds = (
            (31, "Clamp sizes and keys before the frame", "clamp-sizes", (("babysat-update-v1", "H1", "B0", ["H1"]),
                                                                         ("babysat-update-later-v1", "H2", "T", ["H1", "M", "H2"])), 
             ),
            (32, "Clamp sizes before the frame", "clamp-sizes-quiet", (("babysat-quiet-update-v1", "H1", "B0", ["H1"]),
                                                                       ("babysat-quiet-update-later-v1", "H2q", "T", ["H1", "M", "H2q"]))),
        )
        for number, title, ref, contracts in builds:
            for name, head, base, listed in contracts:
                babysat_contract(source, root, babysat_construction(repository, commits, number, title, head, base, listed, ref), name, commits["H1"], fixture)
        listing = babysat_git(repository, "rev-list", "--objects", commits["H2"], commits["H2q"], commits["T"])
        objects = subprocess.run(["git", "-C", repository, "pack-objects", "--stdout"], input=(listing + "\n").encode(), capture_output=True,
                                 env={**os.environ, **pack.FIXTURE_ENVIRONMENT}, check=True).stdout
    (fixture / "objects.pack").write_bytes(objects)
    print("BABYSAT_UPDATE_FIXTURE_OK:" + ":".join(f"{name}={sha}" for name, sha in commits.items()) + f":{len(objects)}")
    return 0


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    root = Path(sys.argv[1])
    build(root, "returning-review-v1", FIRST_HEAD)
    print("RETURNING_REVIEW_FIXTURE_OK")
    return babysat_update_build(root)


if __name__ == "__main__":
    sys.exit(main())
