---
schema: "implement-rfc.card.v1"
id: "BPR-2691"
title: "A published pull request is not called a draft in Workflow or Home"
status: "Done"
rfcs: []
depends_on: ["BPR-2684"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2691--BPR-2691--9aa93dbbaad6.json", "frontend_design": "frontend-design:frontend-design loaded before any word or pixel was changed", "composition_digest": "production app source pin resealed with a [[BPR-2691]] note in tests/end_to_end/application_review_round_trip_composition_contract.cmake", "renders": "/Users/jaeger/bpr-2691-renders", "attended": {"session": "04046753d6cd4efb48f196e0c0768768", "state": "/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2691-published-words-v001", "lifecycle": "checked, initialized, prepared, two questions ready; not served; no verdict yet", "frozen_root": "/Users/jaeger/bpr-2691-published-words-v001.itsnwr35", "frozen_commit": "dcdcf9fb823557e5bd98bca1eb0b1814e7a6fa2e"}}
acceptance: [{"criterion": "AC1: the core decides the words. A pull request's worktree is a draft only when GitHub says so (the window's read, or a draft its publication from here linked). Only a draft with no pull request says Local on Home", "outcome": "pass", "revision": "dcdcf9fb8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_mode$'", "detail": "Passes. test_a_published_pull_request_is_not_called_a_draft covers draft_author_case (the owner's open #418 read: open_pull_request; read as a draft: draft_pull_request; associated and unread: open; published as a draft and unread: draft; read since as ready: open) and decide_preparation_row (Local chip; Pull request #52 and #418, never Local or Draft)."}}, {"criterion": "AC2: Workflow on an open pull request's worktree says Revising my pull request #N and The pull request is on GitHub, offers Publish update…, and still says Draft pull request for a draft", "outcome": "pass", "revision": "dcdcf9fb8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_published_worktree|qt_local_draft_window.*|application_author_worktree_public_path)$'", "detail": "All pass. The application course prints ATTENDED_AUTHOR_WORKTREE_PROGRESS with :headline=Revising my pull request #418:handoff=Publish update…; the window test checks the draft pull request's worktree still reads Draft pull request #41 and The draft pull request is on GitHub."}}, {"criterion": "AC3: Home's In preparation rows wear the Local chip (the Draft chip's own painter) only for a draft with no pull request, and name a draft on GitHub Pull request #N", "outcome": "pass", "revision": "dcdcf9fb8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_published_worktree|application_local_draft_desktop_public_path|application_local_draft_author_desktop_public_path.*|qt_workbench_open_review_from_home_scale_100)$'", "detail": "All pass. qt_published_worktree's home-in-preparation case checks both rows' text, roles and tooltip and renders them (/Users/jaeger/bpr-2691-renders/home-in-preparation.png)."}}, {"criterion": "AC4: what the change touches still passes: Author, Discuss in every mode, the drawers' fit, the window at 100%, Address feedback, the host, the composition contract and the waits contract", "outcome": "pass", "revision": "dcdcf9fb8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|core_author_source|application_workbench_host|qt_published_worktree|qt_local_draft_window.*|qt_discuss_every_mode|qt_hide_drawers_every_mode|qt_drawer_surfaces_fit.*|qt_workbench_window_scale_100|qt_workbench_open_review_from_home_scale_100|application_author_worktree_public_path|application_address_feedback_public_path|application_local_draft_desktop_public_path|application_local_draft_author_desktop_public_path.*|application_review_round_trip_composition_contract|test_waits_contract)$'", "detail": "21 of 21 pass on the dev preset through the jobserver. The composition contract's app source pin is resealed with a [[BPR-2691]] note (main.cpp's course line only)."}}, {"criterion": "AC5: the format and documentation gates pass", "outcome": "pass", "revision": "dcdcf9fb8", "evidence": {"kind": "command", "command": "_coding-standard/scripts/format_check.py on the 15 touched C++ files; PYTHONPATH=<main checkout>/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Formatting check passed (clang-format 22.1.8). DOCUMENTATION_OK."}}, {"criterion": "AC6: the owner accepts the Workflow drawer's words and Home's row words", "outcome": "pending", "revision": "dcdcf9fb8", "evidence": {"kind": "observation", "detail": "Session 04046753d6cd4efb48f196e0c0768768, two Accept or Reject questions ready, not served. No verdict has been asked for or given."}}]
---

# BPR-2691: A published pull request is not called a draft in Workflow or Home

BPR-2684 left two wording leftovers. The owner asked for a card.

- For an open (non-draft) pull request with a local worktree, the Workflow drawer still reads "Draft pull request #418 … Ready" and a step says "The draft pull request is on GitHub". Say "Pull request" unless GitHub's draft flag is set.
- Home's "In preparation" rows still say "Local draft" for pull requests that are on GitHub. Only a true local draft says "Local", and in the chip style BPR-2684 introduced.

Core decides the words, using BPR-2684's `window_subject_of` and `decide_title_identity`.

## Root cause

The window decided a shown draft's author case with
`author_case_of({ .LocalDraft = true, .Linked = ... })`, whose `Draft`
defaults to true ("Create Draft PR makes a draft"). Every pull request's
worktree, open or not, was the draft pull request case, so the Workflow
drawer said "Draft pull request #418", its step "The draft pull request is
on GitHub", and the handoff was a disabled Ready for review. Home's rows
painted the fixed words "Local draft" for every draft In preparation lists.
That list leaves out associated drafts, but it includes a draft published
from here whose association was not recorded, which is on GitHub.

## What changed

`frontend-design:frontend-design` was loaded first.

- **Core** (`bpr/core/author_mode.hpp`). `draft_author_case(title_facts)`,
  from `decide_title_identity`: a local draft is the local draft case. A
  pull request's worktree is a draft pull request when the window read that
  pull request as an open draft or, unread, when its publication linked a
  draft. Otherwise it is the open pull request being revised.
  `decide_preparation_row(draft)`: Local in the chip, or "Pull request #N"
  ("…, on GitHub" for a screen reader and the tooltip).
- **Window.** `author_case()` takes the core's case, so the Workflow drawer
  reads "Revising my pull request #N", "The pull request is on GitHub" and
  offers Publish update…. `local_opening_modality` keeps the earlier rule,
  so a worktree still opens in Author; that is left to BPR-2689.
  `present_strip_draft` re-presents Author when GitHub's draft flag changes.
- **Home.** `local_draft_home_row::Shown` carries the core's row.
  `paint_draft_state_chip` is the chip's own painter, so the delegate draws
  the same Local pill. The reason column fits "Pull request #9999", so titles
  line up.
- **Docs.** RFC-BPR-0108 (BPR-2684's amendment gains the words rule, and X03
  changes) and `src/adapters/qt/AGENTS.md`.

## Verification

On `dcdcf9fb8` with the dev preset through the jobserver: the 21 tests of
AC4, and the format and documentation gates. Tests that pinned the old words
were updated: `qt_local_draft_window` (an associated, unread worktree is now
"Revising my pull request #41") and `application_local_draft_desktop_public_path`
(the row's accessible text ends "Local draft, not on GitHub").

## Left for the owner

A frozen tests-on build. The Fixture agent is the only agent, and no agent
starts. One Accept or Reject question each:

| Candidate | Asks | Opens |
|---|---|---|
| `workflow-1-not-a-draft` | Does the Workflow drawer stop calling your open pull request a draft? | `launch.py` |
| `home-2-local-chip` | Do In preparation rows say Local only for a real local draft? | `launch-source-behind.py`, then Close to Home |

- Attended session `04046753d6cd4efb48f196e0c0768768`, its own new session.
  State directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2691-published-words-v001`.
  Manifest built by `/Users/jaeger/bpr-2691-renders/build_manifest.py`.
  Checked, initialized, prepared, and both marked ready with the launchers'
  own `--check` as evidence. Not served. No verdict has been asked for or
  given.
- Frozen root `/Users/jaeger/bpr-2691-published-words-v001.itsnwr35`, made
  by `scripts/freeze_attended_build.py freeze --name
  bpr-2691-published-words-v001 --fixture conversations-v1
  --open-pull-request --argument=--attended-author-worktree
  --argument=--author-clone-folder --argument={build}/bpr-2691-look
  --argument=--author-worktree-open --generate "python3
  tests/fixtures/author-worktree/make_pull_request_clone.py --fixture
  conversations-v1 --root $PWD/build/app-release-tests/bpr-2691-look
  --worktree my-review" --ready ATTENDED_AUTHOR_WORKTREE_SET_UP --wait 300
  --also-author-source`. Remove it with `scripts/freeze_attended_build.py
  remove` once the look is taken.
- Frozen from dcdcf9fb8235 “BPR-2691 A published pull request is not called a draft in Workflow or Home” (2026-12-18T14:39:11-08:00), HEAD of worktree-agent-af7e5aee65838c787 at freeze.
- The build's local draft sample has no published draft, so the
  "Pull request #418" Home row is shown in the question's picture, rendered
  from the same code by `qt_published_worktree`.

## Merged with main

Main at `5df212702` (BPR-2680 and BPR-2689) was merged into the lane as
`955ad21ba`. Only the composition contract's app source pin conflicted. It
is resealed over BPR-2680 with both notes kept. BPR-2689's rule governs how
a pull request read from GitHub opens. This card's author case governs the
words and handoff on a shown draft, which still opens as before. On the
merged tree 20 of AC4's 21 tests pass, and so do the format and
documentation gates. `qt_local_draft_window_native_look` fails there and
passed on `dcdcf9fb8`: "cut control in publish-steps-refused:
tourBannerPreviewAgain "Check Again" paints 0,5 to 105,25 in QWidget, which
is 281 by 23". That is the tour banner's row, which BPR-2680 made a
`wrapping_row`. It shows in a local draft with no pull request, whose author
case this card does not change, and BPR-2680's evidence did not run this
test. It is left to whoever owns BPR-2680's banner.

## Owner verdict

Attended session `04046753d6cd4efb48f196e0c0768768` (state `~/.mask/attended-review/owner-review-20261218-bpr2691-published-words-v001`), handed back 2026-12-18. Both candidates accepted: `workflow-1-not-a-draft`, `home-2-local-chip`. Host stopped; frozen root removed.
