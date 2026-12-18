---
schema: "implement-rfc.card.v1"
id: "BPR-2684"
title: "A pull request on GitHub is never a local draft and keeps its file progress"
status: "Done"
rfcs: ["RFC-BPR-0108"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2684--BPR-2684--4510fe3c630d.json", "found_by": "owner, 2026-12-18: \"I have a PR that I'm the author of and yes I do have a workspace locally but it is on GitHub already so I don't understand why it says local draft in my title header And even if it was properly a local draft, I don't understand why that's not a chip like draft is And it should probably just say local at that point. But the bigger issue is my accept and read States for each file and controls seem to be completely missing.\"", "frontend_design": "frontend-design:frontend-design loaded before any word or pixel was changed", "composition_digest": "resealed with a [[BPR-2684]] note in tests/end_to_end/application_review_round_trip_composition_contract.cmake (production manifest digest only), recomputed after main (BPR-2679) was merged into the lane", "renders": "/Users/jaeger/bpr-2684-renders", "attended": {"session": "99cec4027df199ec36233bcc31ebd7bf", "state": "/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2684-published-not-local-v001", "lifecycle": "checked, initialized, prepared, three questions ready; not served; no verdict yet", "frozen_root": "/Users/jaeger/bpr-2684-published-not-local-v001.293xu8tf", "frozen_commit": "e8948e994dfe503b2d3dea7e86180a41f02b4de6"}}
acceptance: [{"criterion": "AC1: the core decides whether the window shows a pull request, its worktree or a local draft, what the title row names and wears, and where the bar's Seen, Read and Accept stand", "outcome": "pass", "revision": "854f3a852 on the lane, verified again at its merge with main e8948e994", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_mode$'", "detail": "Passes. An associated or linked draft is a pull request's worktree and is never Local; a draft with no pull request wears Local; Draft is worn only for the read pull request GitHub says is a draft; progress is refused for a local draft, waits for the read in a worktree, and is live, resting or asked for by file."}}, {"criterion": "AC2: on a published pull request with its author's worktree the title row names the pull request with no Local words, the files wear the pull request's marks, and the bar keeps Seen, Read and Accept in Review and Author acting on the pull request's file in front", "outcome": "pass", "revision": "854f3a852 on the lane, verified again at its merge with main e8948e994", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_published_worktree$'", "detail": "Passes, and failed first on the unchanged window: \"a pull request on GitHub is not called local (… #41 Search ranking  ·  Local draft)\" and \"the accepted file is marked accepted in Files (-1)\". Also covers Author on the pull request itself, a file not pushed yet, a receipt of another file never reaching the steps, the bounded re-asks and leaving the worktree."}}, {"criterion": "AC3: a local draft with no pull request wears a chip saying Local, shaped as the Draft chip and in its place, with no words trailing its title, and keeps no file progress", "outcome": "pass", "revision": "854f3a852 on the lane, verified again at its merge with main e8948e994", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_published_worktree|application_local_draft_desktop_public_path)$'", "detail": "Both pass. The window test failed first with \"the title row has no trailing words (…  ·  Local draft)\". The desktop course's AC01 now reads the chip: no Local in the title text, the chip shown and saying Local."}}, {"criterion": "AC4: in the application itself, the viewer's open pull request on a worktree of theirs is named as the pull request with no chip, and Accept pressed in the worktree accepts the pull request's file", "outcome": "pass", "revision": "854f3a852 on the lane, verified again at its merge with main e8948e994", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_author_worktree_public_path$'", "detail": "Passes. The new case prints ATTENDED_AUTHOR_WORKTREE_PROGRESS with title=bpr-fixtures/conversations  #418 …, chip=none and accepted=0, then ATTENDED_AUTHOR_WORKTREE_ACCEPTED with mark=3. The case alone ran 12 of 12 after the bounded retry was added; before it, an ask that arrived ahead of the pull request's comparison was sometimes never answered."}}, {"criterion": "AC5: what the change touches still passes: Author, the local draft window, Discuss in every mode, the drawers' fit, the title row and review bar at 100%, Address feedback, Author's diff notice, the host's requests, the composition contract, the boundary gates and the waits contract", "outcome": "pass", "revision": "e8948e994 (the lane with main merged)", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|core_author_source|application_workbench_host|qt_published_worktree|qt_local_draft_window.*|qt_discuss_every_mode|qt_hide_drawers_every_mode|qt_drawer_surfaces_fit.*|qt_workbench_window_scale_100|application_author_worktree_public_path|application_address_feedback_public_path|application_local_draft_desktop_public_path|application_author_source_.*|application_review_round_trip_composition_contract|architecture_boundaries|core_dependency_boundary|test_waits_contract)$'", "detail": "24 of 24 pass on the merged tree. qt_workbench_window_scale_100 failed once on the way (\"the handoff is Publish update…, waiting for a worktree\"): with the track kept in Author the bar was not fitted again when the handoff appeared; apply_author_surface now refits it."}}, {"criterion": "AC6: the format and documentation gates pass", "outcome": "pass", "revision": "e8948e994 (the lane with main merged)", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; PYTHONPATH=<main checkout>/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Formatting check passed (clang-format 22.1.8, 2849 files). DOCUMENTATION_OK."}}, {"criterion": "AC7: the owner accepts the three looks: the file progress controls on their own pull request, no Local draft on a pull request that is on GitHub, and the Local chip on a real local draft", "outcome": "pending", "revision": "e8948e994dfe", "evidence": {"kind": "observation", "detail": "Session 99cec4027df199ec36233bcc31ebd7bf, three Accept or Reject questions ready, not served. No verdict has been asked for or given."}}]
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

## Verification

On the lane with main merged (`e8948e994`), built with the dev preset through
the jobserver: the 24 tests of AC5 pass, and the format and documentation
gates pass. The architecture gate's engine is not deployed in a worktree; it
was linked from the main checkout's pinned copy for the run and the link
removed afterwards.

Main moved while the look was frozen (BPR-2683 and BPR-2686 merged). It was
merged into the lane a second time with no conflict and no change under
`src/app`: the same 24 tests and both gates pass again there, and the frozen
build stays the build of `e8948e994`.

The production manifest digest in
`tests/end_to_end/application_review_round_trip_composition_contract.cmake`
is resealed with a [[BPR-2684]] note, recomputed after the merge; BPR-2679's
note is kept above it.

## Left for the owner

A look on one frozen tests-on build, with the Fixture agent only and no agent
started. One Accept or Reject question each:

| Candidate | Asks | Opens |
|---|---|---|
| `published-1-file-progress` | Are your files' Seen, Read and Accept back on your pull request? | `launch.py` |
| `published-2-not-local` | Is your pull request on GitHub no longer called a local draft? | `launch.py` |
| `local-3-chip` | Does a real local draft wear a Local chip like Draft? | `launch-source-behind.py` |

- Attended session `99cec4027df199ec36233bcc31ebd7bf`, its own new session, state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2684-published-not-local-v001`, initialized against the checkout
  `/Users/jaeger/Documents/GitHub/BetterPullReview` (manifest version 3,
  built by `/Users/jaeger/bpr-2684-renders/build_manifest.py`). Each note
  carries the session line.
- Lifecycle: checked, initialized, prepared, and all three marked ready on
  2026-12-18 with the launchers' own `--check` as evidence. Not served, and
  no verdict has been asked for or given.
- Frozen root `/Users/jaeger/bpr-2684-published-not-local-v001.293xu8tf`, frozen from `e8948e994dfe` by
  `scripts/freeze_attended_build.py freeze --name
  bpr-2684-published-not-local-v001 --fixture conversations-v1
  --open-pull-request --argument=--attended-author-worktree
  --argument=--author-clone-folder --argument={build}/bpr-2684-look
  --argument=--author-worktree-open --generate "python3
  tests/fixtures/author-worktree/make_pull_request_clone.py --fixture
  conversations-v1 --root $PWD/build/app-release-tests/bpr-2684-look
  --worktree my-review" --ready ATTENDED_AUTHOR_WORKTREE_SET_UP --wait 300
  --also-author-source`. Remove it with `scripts/freeze_attended_build.py
  remove` once the look is taken.
- Frozen from e8948e994dfe “BPR-2684 Merge main into the lane: a pull request on GitHub is never a local draft” (2026-12-18T12:57:59-08:00), HEAD of worktree-agent-a7e24bd85ba72f025 at freeze.

`launch.py` opens the fixture's own pull request #418, open on GitHub, finds
the worktree made for it and shows that worktree in Author.
`launch-source-behind.py` opens a local draft with no pull request.

## Known limits

- A split file (RFC-BPR-0089 M3) and a binary file get no progress in a
  worktree: the track rests there.
- A window that shows a pull request's worktree without having read the pull
  request shows the track resting ("Review progress waits until the pull
  request is read."). Whether such a window should read the pull request is
  not decided here.
- While one file stays in front, the window asks again for its progress at
  most four times when the pull request's own selection is read again behind
  the worktree; after that the track rests until another file is picked.

## Owner verdict

Attended session `99cec4027df199ec36233bcc31ebd7bf` (state `~/.mask/attended-review/owner-review-20261218-bpr2684-published-not-local-v001`), handed back 2026-12-18. All three candidates accepted: `published-1-file-progress`, `published-2-not-local`, `local-3-chip`. Host stopped; frozen root removed.
