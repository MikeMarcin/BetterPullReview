#!/usr/bin/env python3
"""Writes the constructed bot-threads contract the product can serve.

BPR-2504. The owner, 2026-12-04: "In the threads view, I would like to be able
to hide bot threads with no human comments as a filter option."

conversations-v1 (BPR-1293, `bpr-fixtures/conversations#418`, read by
fixture-author) has no bot in it. This copies that contract
(`tests/fixtures/github/contracts/v1/conversations-v1`) and adds five review
threads only, written by two made-up GitHub Apps, `fixture-lint` and
`fixture-coverage`. Their logins carry `[bot]`, the form the read gives an
App's account (BPR-1321: GraphQL's typed `Bot` gains it, REST already has it),
and Discuss and Threads call them bots by that. The contract's thread authors
are untyped `{id, login}` as every other fixture's are: the fixture read path
refuses a `__typename` there.

- `PRRT_bt_lint1`: one lint warning, nobody answered. Bots alone.
- `PRRT_bt_cov1`: a coverage note and a lint note under it. Bots alone.
- `PRRT_bt_lint2`: one lint warning, resolved. Bots alone.
- `PRRT_bt_mixed1`: a lint warning a person (jiayin) answered. Kept.
- `PRRT_bt_ghost1`: a coverage note answered by a deleted account (GitHub's
  null author, shown as ghost). Kept: a deleted account is not a bot.

BPR-2576 adds two comments on the pull request itself, on no file: one by
jiayin and one by `fixture-lint`, so the List shows rows for a comment not on
a file, a person's and a bot's.

Every thread conversations-v1 already had is a person's. The pull request has
twenty-six threads, three of them the bots' alone. The pack, the files and
every other response are conversations-v1's, so the window serves the same
pull request. `read_state.json` beside the pack is conversations-v1's with the
new threads read to their end. Nothing here was fetched, and no identity is
real.

Usage:
    build_bot_threads_fixture.py <repository root>
"""

from __future__ import annotations

import base64
import json
import shutil
import sys
from pathlib import Path

SOURCE = "tests/fixtures/github/contracts/v1/conversations-v1"
TARGET = "tests/fixtures/github/contracts/v1/bot-threads-v1"
READ_SOURCE = "tests/fixtures/github/pull-requests/conversations-v1/read_state.json"
READ_TARGET = "tests/fixtures/github/pull-requests/bot-threads-v1/read_state.json"

LINT = {"id": "BOT_fixture-lint", "login": "fixture-lint[bot]"}
COVERAGE = {"id": "BOT_fixture-coverage", "login": "fixture-coverage[bot]"}
JIAYIN = {"id": "U_fixture_jiayin", "login": "jiayin"}
DELETED = None

CARDS = "src/adapters/qt/src/conversation_cards_view.cpp"
MAP = "src/adapters/qt/src/github_thread_map.cpp"
PANEL = "src/adapters/qt/src/github_conversation_panel.cpp"

THREADS = (
    {
        "id": "PRRT_bt_lint1",
        "path": CARDS,
        "line": 500,
        "resolved": False,
        "posts": [(LINT, "warning: `card_gap` shadows the member of the same name (readability-shadow).")],
    },
    {
        "id": "PRRT_bt_cov1",
        "path": MAP,
        "line": 350,
        "resolved": False,
        "posts": [
            (COVERAGE, "Coverage: lines 340 to 360 are not reached by any test."),
            (LINT, "note: the same function also exceeds `readability-function-size`."),
        ],
    },
    {
        "id": "PRRT_bt_lint2",
        "path": CARDS,
        "line": 1300,
        "resolved": True,
        "posts": [(LINT, "warning: `<QTimer>` is included and unused.")],
    },
    {
        "id": "PRRT_bt_mixed1",
        "path": PANEL,
        "line": 700,
        "resolved": False,
        "posts": [
            (LINT, "warning: this lambda captures `this` and can outlive the panel."),
            (JIAYIN, "Fixed: it captures a QPointer now."),
        ],
    },
    {
        "id": "PRRT_bt_ghost1",
        "path": CARDS,
        "line": 800,
        "resolved": False,
        "posts": [
            (COVERAGE, "Coverage: this branch is never taken."),
            (DELETED, "Removed the branch."),
        ],
    },
)

PULL_REQUEST_COMMENTS = (
    ("IC_bt_1", JIAYIN, "Before this lands: does Discuss keep its place when the panel narrows? The PR description says yes; the notes don't."),
    ("IC_bt_2", LINT, "fixture-lint summary: 2 warnings in 2 files, 1 resolved. See the threads on the files."),
)


def write(path: Path, document: object) -> None:
    path.write_text(json.dumps(document, indent="\t", sort_keys=True) + "\n", encoding="utf-8", newline="")


def cursor(identity: str) -> str:
    return base64.b64encode(f"cursor:{identity}".encode("utf-8")).decode("ascii")


def comment_id(thread: str, index: int) -> str:
    return thread.replace("PRRT_", "PRRC_") + f"_{index + 1}"


def thread(entry: dict) -> dict:
    nodes = []
    for index, (author, body) in enumerate(entry["posts"]):
        nodes.append({
            "id": comment_id(entry["id"], index),
            "bodyText": body,
            "path": entry["path"],
            "line": entry["line"],
            "originalLine": entry["line"],
            "outdated": False,
            "author": dict(author) if author is not None else None,
            "replyTo": None if index == 0 else {"id": comment_id(entry["id"], 0)},
        })
    return {
        "id": entry["id"],
        "isResolved": entry["resolved"],
        "isOutdated": False,
        "viewerCanResolve": not entry["resolved"],
        "viewerCanUnresolve": entry["resolved"],
        "viewerCanReply": True,
        "subjectType": "LINE",
        "path": entry["path"],
        "diffSide": "RIGHT",
        "line": entry["line"],
        "originalLine": entry["line"],
        "comments": {
            "totalCount": len(nodes),
            "nodes": nodes,
            "pageInfo": {"hasNextPage": False, "endCursor": cursor(nodes[-1]["id"])},
        },
    }


def bots_alone(node: dict) -> bool:
    authors = [comment["author"] for comment in node["comments"]["nodes"]]
    return bool(authors) and all(author is not None and author["login"].endswith("[bot]") for author in authors)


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
    if any(bots_alone(node) for node in nodes):
        raise ValueError("conversations-v1 already has a thread only bots wrote in")
    nodes.extend(thread(entry) for entry in THREADS)
    threads["totalCount"] = len(nodes)
    threads["pageInfo"] = {"endCursor": cursor(nodes[-1]["id"]), "hasNextPage": False}
    write(threads_path, document)
    comments_path = target / "responses/issue_comments.json"
    comments = json.loads(comments_path.read_text(encoding="utf-8"))
    if comments:
        raise ValueError("conversations-v1 already has comments on the pull request")
    comments.extend({"body": body, "node_id": identity, "user": {"login": author["login"], "node_id": author["id"]}}
                    for identity, author, body in PULL_REQUEST_COMMENTS)
    write(comments_path, comments)

    read = json.loads((root / READ_SOURCE).read_text(encoding="utf-8"))
    for entry in THREADS:
        read["threads"][f"review-thread:{entry['id']}"] = "review-comment:" + comment_id(entry["id"], len(entry["posts"]) - 1)
    read_target = root / READ_TARGET
    read_target.parent.mkdir(parents=True, exist_ok=True)
    write(read_target, read)

    alone = sum(1 for node in nodes if bots_alone(node))
    print(f"BOT_THREADS_FIXTURE_OK:{len(nodes)}:{alone}")
    print(f"BOT_THREADS_PULL_REQUEST_COMMENTS:{len(comments)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
