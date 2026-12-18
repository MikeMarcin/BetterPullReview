---
schema: "implement-rfc.card.v1"
id: "BPR-2684"
title: "A pull request on GitHub is never a local draft and keeps its file progress"
status: "In Progress"
rfcs: ["RFC-BPR-0108"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2684--BPR-2684--4510fe3c630d.json", "found_by": "owner, 2026-12-18: \"I have a PR that I'm the author of and yes I do have a workspace locally but it is on GitHub already so I don't understand why it says local draft in my title header And even if it was properly a local draft, I don't understand why that's not a chip like draft is And it should probably just say local at that point. But the bigger issue is my accept and read States for each file and controls seem to be completely missing.\"", "frontend_design": "frontend-design:frontend-design loaded before any word or pixel was changed", "composition_digest": "resealed with a [[BPR-2684]] note in tests/end_to_end/application_review_round_trip_composition_contract.cmake (production manifest digest only)"}
---

# BPR-2684: A pull request on GitHub is never a local draft and keeps its file progress

The owner, 2026-12-18, on a pull request of theirs opened on its worktree:

> I have a PR that I'm the author of and yes I do have a workspace locally
> but it is on GitHub already so I don't understand why it says local draft
> in my title header And even if it was properly a local draft, I don't
> understand why that's not a chip like draft is And it should probably just
> say local at that point. But the bigger issue is my accept and read States
> for each file and controls seem to be completely missing.

Three defects, the last the biggest:

1. In Author on a published pull request with a worktree, the files' Seen,
   Read and Accepted marks and the bar's Seen, Read and Accept are missing.
2. The title row says "· Local draft" for a pull request that is on GitHub.
3. A real local draft says so in words trailing its title, not in a chip
   like Draft; the chip should say "Local".

## Root cause

RFC-BPR-0108's 2026-11-12 amendment shows two things on one surface: a local
draft, and a pull request opened by its author on their worktree. The window
had one flag for both (`LocalDraftShown`) and treated both as a local draft:

- `update_strip_identity` appended "  ·  Local draft" to the title for every
  draft surface, whether or not the draft was associated with a pull request.
- `apply_local_draft_surface` hid the progress track with everything else "a
  pull request's review has and a draft lacks", and `apply_author_surface`
  hid it in Author on a pull request itself ([[BPR-2196]]: "the author does
  not review their own work").
- `present_local_draft` replaced Files' rows and the overview with the
  draft's own, which carry no Read or Mark; the pull request's overview
  waited behind the draft, and receipt updates for it were written over the
  draft's rows by path or dropped.
- The window's receipt follows the pull request's selected file, which a
  worktree's file gestures never move, so the track had no receipt for the
  file in front.

## What changed

`frontend-design:frontend-design` was loaded first. The chip reuses the
Draft chip's own shape, ink and place: one vocabulary for "not open for
review yet", with the word saying which.

**Core** (`bpr/core/author_mode.hpp`), which now decides all three:

- `window_subject_of`: a draft associated with a pull request, or whose
  publication linked one, is that pull request's worktree; only a draft with
  no pull request is a local draft.
- `decide_title_identity`: the title row's chip and number. A local draft
  wears Local; a pull request's worktree is named by its number and wears
  Draft only when the pull request the window read is that one and GitHub
  says it is an open draft; never Local.
- `progress_refusal_of` and `decide_file_progress`: whether the bar's Seen,
  Read and Accept are shown, live, or resting and why, and whether the window
  asks for the file's progress.

**Window** (Qt):

- The title row drops the trailing words. A local draft shows its title and
  the chip, now `draft_state_chip::set_kind` (Draft or Local; accessible name
  "Local draft, not on GitHub"; tooltip "This draft is only on this computer.
  It has no pull request on GitHub until you create one."). A pull request's
  worktree shows the pull request's own name, exactly as the window names it
  when the worktree is not shown.
- The worktree's Files rows and overview take the pull request's Read and
  Mark by path (`present_local_overview`), from the overview kept behind the
  draft; receipt updates reach that overview and no longer overwrite the
  draft's rows.
- The progress track is shown and hidden in one place
  (`settle_file_progress`). It stays in Author on a pull request, and in the
  pull request's worktree in Review and Author. Compose review and its chip
  still step aside in Author.
- `Receipt` is the receipt of the file in front; `HeldReceipt` is whatever
  the host last published. In a worktree a receipt of another file never
  reaches the steps, and being scrolled through marks nothing read.
- `set_worktree_progress_dispatch`: the window asks the host for the
  progress of the pull request's file at the path in front, once per file,
  again (at most four times) when another file's receipt replaced it, and
  asks for the selected file's receipt back when the worktree is left.

**Host and composition:**

- `workbench_application_host::preparation_request(path)`: the request that
  would open one file by its presented path, wherever the cursor is.
- `observe_worktree_progress` (`window_review_ledger.cpp`) answers the
  window: it resolves that file's material off the lane, as preparation does
  for a file about to be opened, and has the review ledger retain and publish
  its receipt. An ask that comes before the pull request's comparison is
  available is kept, and asked again when preparation next looks at the
  window and on a bounded timer.

## What each surface shows now

| Surface | Title row | Files marks | Seen, Read, Accept |
|---|---|---|---|
| Pull request, Review | name, Draft chip if a draft | the pull request's | live |
| Pull request, Author | the same | the pull request's | live (were hidden) |
| Pull request's worktree, its pull request read | the pull request's name, Draft chip if a draft | the pull request's, by path | live for the file in front |
| The same, a file not pushed yet | the same | none for that file | resting: "This file is not in the pull request on GitHub yet: there is no review progress to keep for it." |
| Pull request's worktree, its pull request not read by the window | "owner/repo  #N title", no chip | none | resting: "Review progress waits until the pull request is read." |
| Local draft, no pull request | title and the chip Local | none | not shown |

Decided for a real local draft: no file progress and no track. Progress is
kept against a pull request's files on GitHub, and a local draft has none.
Home's In preparation rows still say "Local draft" (X03): they list only
drafts with no pull request.

## Tests, red first

`tests/adapters_qt/published_worktree_tests.cpp` (`qt_published_worktree`)
runs the window on the real core: a pull request read from GitHub, then its
author's worktree shown over it; and a local draft. Before the change it
failed on each defect:

- `FAILED: a pull request on GitHub is not called local (synthetic-owner/synthetic-repository  #41 Search ranking  ·  Local draft)`
- `FAILED: the accepted file is marked accepted in Files (-1)`
- `FAILED: the title row has no trailing words (synthetic-owner/synthetic-repository  Search ranking  ·  Local draft)`

The composed course is `application_author_worktree_public_path`'s new case:
the tests-on application, the viewer's own open pull request #418 of
`conversations-v1`, and a worktree of theirs on it made by
`tests/fixtures/author-worktree/make_pull_request_clone.py --worktree`. The
title row names the pull request and wears no chip; with one of its files in
front the track goes live; Accept, pressed, accepts the pull request's file
and its Files row says so.
