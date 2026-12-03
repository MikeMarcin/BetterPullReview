#!/usr/bin/env python3
"""Writes the constructed Threads-you're-in contract the product can serve.

BPR-2471. The owner, 2026-12-02: "more commonly what I want to see is all
threads i commented on, even if there are no new replies sometimes my comments
get outdated because people make changes without posting replies and those are
hard to find. Or sometimes I can't recall if I have open questions that havent
been addressed."

conversations-v1 (BPR-1293, `bpr-fixtures/conversations#418`, read by
fixture-author) has threads its viewer wrote in, two of them resolved, but
none outdated and no question of the viewer's that nobody answered. This
copies that contract (`tests/fixtures/github/contracts/v1/conversations-v1`)
and changes its review threads only:

- two threads whose last post is the viewer's, nobody answering (n826 and
  p168), are outdated: the code under them changed with no reply;
- the viewer asks two questions nobody has answered: one on a current line of
  `conversation_cards_view.cpp` (`PRRT_ti_q1`), one on
  `github_conversation_model.cpp` whose line has since changed, so outdated
  (`PRRT_ti_q2`).

The viewer is then in thirteen of twenty-three threads: two resolved, three
outdated, two of them open questions with no reply. The pack, the files and
every other response are conversations-v1's, so the window serves the same
pull request. `read_state.json` beside the pack is conversations-v1's with the
two new threads read to their end: the viewer wrote every post in them.
Nothing here was fetched, and no identity is real.

Usage:
    build_threads_im_in_fixture.py <repository root>
"""

from __future__ import annotations

import base64
import json
import shutil
import sys
from pathlib import Path

SOURCE = "tests/fixtures/github/contracts/v1/conversations-v1"
TARGET = "tests/fixtures/github/contracts/v1/threads-im-in-v1"
READ_SOURCE = "tests/fixtures/github/pull-requests/conversations-v1/read_state.json"
READ_TARGET = "tests/fixtures/github/pull-requests/threads-im-in-v1/read_state.json"

ME = {"id": "U_fixture-author", "login": "fixture-author"}
OUTDATED = ("PRRT_cv_n826", "PRRT_cv_p168")
QUESTIONS = (
    {
        "id": "PRRT_ti_q1",
        "path": "src/adapters/qt/src/conversation_cards_view.cpp",
        "line": 1135,
        "outdated": False,
        "body": "question: If this thread is deleted while its card is open, does Open move to the next card or to nothing?",
    },
    {
        "id": "PRRT_ti_q2",
        "path": "src/adapters/qt/src/github_conversation_model.cpp",
        "line": 405,
        "outdated": True,
        "body": "question: Is `resolved_role` read before a local resolve is applied? If so the card shows the old state for a frame.",
    },
)


def write(path: Path, document: object) -> None:
    path.write_text(json.dumps(document, indent="\t", sort_keys=True) + "\n", encoding="utf-8", newline="")


def cursor(identity: str) -> str:
    return base64.b64encode(f"cursor:{identity}".encode("utf-8")).decode("ascii")


def question(entry: dict) -> dict:
    comment = entry["id"].replace("PRRT_", "PRRC_") + "_1"
    return {
        "id": entry["id"],
        "isResolved": False,
        "isOutdated": entry["outdated"],
        "viewerCanResolve": True,
        "viewerCanUnresolve": False,
        "viewerCanReply": True,
        "subjectType": "LINE",
        "path": entry["path"],
        "diffSide": "RIGHT",
        "line": entry["line"],
        "originalLine": entry["line"],
        "comments": {
            "totalCount": 1,
            "nodes": [{
                "id": comment,
                "bodyText": entry["body"],
                "path": entry["path"],
                "line": entry["line"],
                "originalLine": entry["line"],
                "outdated": entry["outdated"],
                "author": dict(ME),
                "replyTo": None,
            }],
            "pageInfo": {"hasNextPage": False, "endCursor": cursor(comment)},
        },
    }


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    root = Path(sys.argv[1])
    target = root / TARGET
    if target.exists():
        shutil.rmtree(target)
    shutil.copytree(root / SOURCE, target)
    threads_path = target / "responses/review_threads.json"
    document = json.loads(threads_path.read_text(encoding="utf-8"))
    threads = document["data"]["repository"]["pullRequest"]["reviewThreads"]
    nodes = threads["nodes"]
    for node in nodes:
        if node["id"] in OUTDATED:
            if node["comments"]["nodes"][-1]["author"]["login"] != ME["login"]:
                raise ValueError(f"{node['id']}: its last post is not the viewer's")
            node["isOutdated"] = True
            for comment in node["comments"]["nodes"]:
                comment["outdated"] = True
    nodes.extend(question(entry) for entry in QUESTIONS)
    threads["totalCount"] = len(nodes)
    threads["pageInfo"] = {"endCursor": cursor(nodes[-1]["id"]), "hasNextPage": False}
    write(threads_path, document)

    read = json.loads((root / READ_SOURCE).read_text(encoding="utf-8"))
    for entry in QUESTIONS:
        read["threads"][f"review-thread:{entry['id']}"] = "review-comment:" + entry["id"].replace("PRRT_", "PRRC_") + "_1"
    read_target = root / READ_TARGET
    read_target.parent.mkdir(parents=True, exist_ok=True)
    write(read_target, read)

    mine = [node for node in nodes if any(comment["author"]["login"] == ME["login"] for comment in node["comments"]["nodes"])]
    outdated = sum(1 for node in mine if node["isOutdated"])
    resolved = sum(1 for node in mine if node["isResolved"])
    print(f"THREADS_IM_IN_FIXTURE_OK:{len(nodes)}:{len(mine)}:{outdated}:{resolved}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
