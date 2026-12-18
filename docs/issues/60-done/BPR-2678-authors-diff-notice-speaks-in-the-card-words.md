---
schema: "implement-rfc.card.v1"
id: "BPR-2678"
title: "Author's diff notice keeps row A's look with card C's words"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: ["BPR-2677"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json","frontend_design":"frontend-design:frontend-design loaded before any word was changed","renders":"/Users/jaeger/bpr-2678-renders","attended":{"session":"6473b8477e5383cb4ffa41397ab7650a","state":"/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2678-author-source-words-v001","lifecycle":"checked, initialized, prepared, two questions ready; not served; no verdict yet","frozen_root":"/Users/jaeger/bpr-2678-author-source-words-v001.q8ud4hgf","frozen_commit":"9103e0d79cbc"}}
acceptance: [{"criterion": "AC1: the core writes card C's second line, without its commits, after the sentence of a diff behind its branch or worktree and of GitHub ahead; the detail keeps the commits", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_source$'", "detail": "Passes. Behind its branch: \"This diff is behind your branch. Your branch has moved since this diff was captured.\" Behind its worktree: \"This diff is behind your worktree. Your worktree has changed since this diff was captured.\" GitHub ahead, counted or not: \"GitHub has 3 commits your branch does not. Your branch is behind GitHub's.\" No sentence names a commit; the details are unchanged. Diverged, a full draft and a file with uncommitted changes keep their words."}}, {"criterion": "AC2: in the window the row keeps A's look (mark, amber ground, one push button) and its words wrap inside it", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_local_draft_window_native_look|qt_local_draft_window_source_notice_native_look)$'", "detail": "All three pass with the new words, the commits still the tooltip and accessible description, and every control whole."}}, {"criterion": "AC3: end to end the behind and GitHub-ahead looks say the new words and their buttons still remove the row", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_author_source_(desktop_public_path|look_current|look_behind|look_github-ahead)$'", "detail": "All four pass. The course's off-screen renders show the two sentences wrapping to two lines inside the one row, with Refresh and Fetch and Update beside them."}}, {"criterion": "AC4: the format and documentation gates pass", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; PYTHONPATH=<main checkout>/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Formatting check passed (clang-format 22.1.8, 2842 files). DOCUMENTATION_OK."}}]
---

# BPR-2678: Author's diff notice keeps row A's look with card C's words

Owner verdict on BPR-2677: keep candidate A (one row over the code, amber, one native button) but use candidate C's phrasing for the behind and GitHub-ahead notices. The C wording is in the BPR-2677 renders `C-card-behind.png` and `C-card-github-ahead.png` and in the candidate builder. Change only the words `author_source_words_of` writes (and the tests and contract that quote them); do not bring back hashes on the face of the row.

## What C said

`frontend-design:frontend-design` was loaded first. Read against A in the
kept renders, C's headline is the same sentence as A's. What C adds is its
second line:

| Notice | C's headline | C's second line |
|---|---|---|
| Behind | This diff is behind your branch. | This diff shows your branch at 05dfd00. It is now at e688cbf. |
| GitHub ahead | GitHub has commits your branch does not. | Your branch is at bdf0cca. GitHub's is at 24d5ac6. |

C was not code: BPR-2677 drew it in the real window and kept only the renders,
and its second line is A's tooltip (`author_source_words_of`'s detail) put on
the card's face. The owner's notes were "I like the style of A with the
content of C" and, on both notices, "prefers the phrasing of C".

So the row now says C's second line too, in words where C named commits:

| Notice | The row |
|---|---|
| Behind its branch | This diff is behind your branch. Your branch has moved since this diff was captured. |
| Behind its worktree | This diff is behind your worktree. Your worktree has changed since this diff was captured. |
| GitHub ahead | GitHub has 3 commits your branch does not. Your branch is behind GitHub's. (no number where GitHub's head is not fetched) |

The commits stay in the tooltip and the accessible description, unchanged.
Diverged history, a full draft and a file with uncommitted changes keep their
words. The row's look is A's; two sentences wrap to two lines inside it at the
window's default size.

## What changed

- `src/core/src/author_source.cpp`: `notice_words` adds the second sentence
  for `capture_behind` and `github_ahead`.
- `tests/core/author_source_tests.cpp`,
  `tests/adapters_qt/local_draft_window_tests.cpp`,
  `tests/end_to_end/author_source_desktop_public_path.cpp`: the quoted words.
- `docs/architecture/product-contract.md`, RFC-BPR-0114: the quoted words.

## Verification

At this card's commit, built with the dev preset through the jobserver:
`ctest --preset dev -R '^(core_author_source|qt_local_draft_window.*|application_author_source_.*)$'`,
8 of 8 pass. Format and documentation gates pass. The course's renders are
copied to `/Users/jaeger/bpr-2678-renders/now`.

## Attended look

- Session `6473b8477e5383cb4ffa41397ab7650a`, a new short session in
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2678-author-source-words-v001`
  (manifest version 3, built by `/Users/jaeger/bpr-2678-renders/build_manifest.py`).
  Two Accept/Reject questions: `words-1-behind` and `words-2-github-ahead`.
  Each note carries the session line. Checked, initialized, prepared; both
  marked ready with their launcher's own `--check` as evidence. Not served; no
  verdict yet.
- Frozen root `/Users/jaeger/bpr-2678-author-source-words-v001.q8ud4hgf`,
  frozen from `9103e0d79cbc` by `scripts/freeze_attended_build.py freeze
  --name bpr-2678-author-source-words-v001 --fixture bot-threads-v1
  --open-file src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --also-author-source`. Tests on, the Fixture agent, no real agent program
  started. Remove the root with `scripts/freeze_attended_build.py remove`
  once the look is taken.
- The Now pictures are the course's own off-screen renders at `9103e0d79cbc`.

## Not verified

- The owner's judgement of the words. The face cannot carry C's second line
  verbatim without its commits, so the second sentences are this card's
  rewording of it. An attended look asks one Accept/Reject question for each.
- Windows and Linux: nothing was built or run there.

## Owner verdict

Attended session `6473b8477e5383cb4ffa41397ab7650a` (state `~/.mask/attended-review/owner-review-20261218-bpr2678-author-source-words-v001`), handed back 2026-12-18. Host stopped; frozen root removed.

- `words-1-behind`: rejected. "That's not the text as the C card showed."
- `words-2-github-ahead`: rejected. "That's not the text as the C card showed."

The owner wants C's second line exactly as rendered, short commits included: "This diff shows your branch at 05dfd00. It is now at e688cbf." and "Your branch is at bdf0cca. GitHub's is at 24d5ac6." Follow-up: BPR-2682.
