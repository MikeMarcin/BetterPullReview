---
schema: "implement-rfc.card.v1"
id: "BPR-2682"
title: "Author's diff notice uses card C's exact second line"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: ["BPR-2678"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2682--BPR-2682--e75342ca33a4.json","frontend_design":"frontend-design:frontend-design loaded before any word or pixel was changed","renders":"/Users/jaeger/bpr-2682-renders","attended":{"session":"fa49198df4f85ad43c78981091e05a79","state":"/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2682-author-source-c-words-v001","lifecycle":"checked, initialized, prepared, two questions ready; not served; no verdict yet","frozen_root":"/Users/jaeger/bpr-2682-author-source-c-words-v001.j19yq7ga","frozen_commit":"e4d162c3b918"}}
acceptance: [{"criterion": "AC1: the core writes card C's headline and its exact second line, short commits included, for a diff behind its branch and for GitHub ahead, with no count in the headline", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_source$'", "detail": "Passes. Behind: \"This diff is behind your branch.\" / \"This diff shows your branch at aaaaaaa. It is now at ddddddd.\" GitHub ahead, counted or not: \"GitHub has commits your branch does not.\" / \"Your branch is at aaaaaaa. GitHub's is at eeeeeee.\" Behind the worktree, diverged, a full draft and a file with uncommitted changes take the same headline-and-line shape. No headline names a commit."}}, {"criterion": "AC2: in the window row A's look stays, the headline bold and the second line under it in the secondary ink, both wrapping; the commits are on the face, not a tooltip", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_local_draft_window_native_look|qt_local_draft_window_source_notice_native_look)$'", "detail": "All three pass: bold headline, non-bold line below it in a different ink, no tooltip, accessible description is headline then line, every control whole."}}, {"criterion": "AC3: end to end the behind and GitHub-ahead looks say card C's two lines with the real short commits and their buttons still remove the row", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_author_source_(desktop_public_path|look_current|look_behind|look_github-ahead)$'", "detail": "All four pass. The off-screen renders show the two lines inside the one row with Refresh and Fetch and Update beside them, as C drew them."}}, {"criterion": "AC4: the format and documentation gates pass", "outcome": "pass", "revision": "this card's commit", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; PYTHONPATH=<main checkout>/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Formatting check passed (clang-format 22.1.8, 2842 files). DOCUMENTATION_OK."}}]
---

# BPR-2682: Author's diff notice uses card C's exact second line

The owner rejected BPR-2678's paraphrase: "That's not the text as the C card showed." Keep row A's look, with a bold headline and a secondary second line, exactly as the C renders show:

- Behind: "This diff is behind your branch." / "This diff shows your branch at 05dfd00. It is now at e688cbf." (short commits)
- GitHub ahead: "GitHub has commits your branch does not." / "Your branch is at bdf0cca. GitHub's is at 24d5ac6."

The renders are `/Users/jaeger/bpr-2677-design-renders/C-card-behind.png` and `C-card-github-ahead.png`. This overrides BPR-2677's "no hashes on the face" rule for this second line.

## What changed

`frontend-design:frontend-design` was loaded first.

- `author_source_words` is now `Headline`, `Line` and `Offer`. The headline
  is card C's, with no commit and no count; the line is C's second line with
  the commits short (`short_commit_name`). The old `Detail` tooltip is gone:
  its commits are the line.
- The other notices take the same shape:

| Notice | Headline | Second line |
|---|---|---|
| Behind its branch | This diff is behind your branch. | This diff shows your branch at 05dfd00. It is now at e688cbf. |
| Behind its worktree | This diff is behind your worktree. | This diff shows your branch at 05dfd00. Your worktree has changed since it was captured. |
| GitHub ahead | GitHub has commits your branch does not. | Your branch is at bdf0cca. GitHub's is at 24d5ac6. |
| Diverged | Your branch and GitHub each have commits the other lacks. | Your branch is at bdf0cca. GitHub's is at 24d5ac6. Merge GitHub's branch into yours in your worktree. |
| Full draft | the behind headline | the behind line, then "This draft keeps 32 captures at most, so it cannot be refreshed." |
| File uncommitted | This file has uncommitted changes that this diff does not show. | This diff shows your branch at 05dfd00, as it was captured. Edit shows the changes. |

- `author_source_notice_view` shows the headline in the window's font made
  bold, and the line under it in the window's font with its text ink mixed
  38% toward the window colour. Both wrap. The mark sits beside the headline;
  the push button is centred at the row's end, the window's default as before.
  `detail()` is now `line()`, and `line_label()` is new.
- `docs/architecture/product-contract.md` and RFC-BPR-0114 quote the new words.

## Verification

At this card's commit, built with the dev preset through the jobserver:
`ctest --preset dev -R '^(core_author_source|qt_local_draft_window.*|application_author_source_.*)$'`,
8 of 8 pass. The format and documentation gates pass.

## Attended look

- Session `fa49198df4f85ad43c78981091e05a79`, a new short session in
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2682-author-source-c-words-v001`
  (manifest version 3, built by `/Users/jaeger/bpr-2682-renders/build_manifest.py`).
  Two Accept/Reject questions: `c-words-1-behind` and
  `c-words-2-github-ahead`. Each note carries the session line. Checked,
  initialized, prepared; both marked ready with their launcher's own
  `--check` as evidence. Not served; no verdict yet.
- Frozen root `/Users/jaeger/bpr-2682-author-source-c-words-v001.j19yq7ga`,
  frozen from `e4d162c3b918` by `scripts/freeze_attended_build.py freeze
  --name bpr-2682-author-source-c-words-v001 --fixture bot-threads-v1
  --open-file src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --also-author-source`. Tests on, the Fixture agent, no real agent program
  started. Remove the root with `scripts/freeze_attended_build.py remove`
  once the look is taken.
- The Now pictures are the course's own off-screen renders of this card's
  commit, kept in `/Users/jaeger/bpr-2682-renders/now`.

## Not verified

- The owner's judgement. An attended look asks one Accept/Reject question
  for each of behind and GitHub ahead.
- Windows and Linux: nothing was built or run there.

## Owner verdict

Attended session `fa49198df4f85ad43c78981091e05a79` (state `~/.mask/attended-review/owner-review-20261218-bpr2682-author-source-c-words-v001`), handed back 2026-12-18. Both `c-words-1-behind` and `c-words-2-github-ahead` accepted. Host stopped; frozen root removed.
