---
schema: "implement-rfc.card.v1"
id: "BPR-2458"
title: "The right drawer's tabs follow the document tab in front: the mode's own beside a file, the report's chats alone beside a report, Tour alone beside the tour's tab"
status: "Done"
rfcs: []
depends_on: ["BPR-2434", "BPR-2443", "BPR-2445", "BPR-2446", "BPR-2447", "BPR-2448", "BPR-2455"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"71c494891","reservation":"docs/issues/_reservations/BPR-2457--BPR-2459--73d29cd3c179.json","origin":"owner, 2026-12-01, attended review 42a5915968b032e1ca9099e6d224c144: \"I think the drawer's tabs need to get swapped out depending on which document tab is active.\"; \"the right drawer tabs should be context sensitive to the document tab open, meaning there should be only tour when the tour document is active.\"; \"Can't tell I'm the author in this fixture.\"","related_rfcs":["RFC-BPR-0133","RFC-BPR-0128","RFC-BPR-0130"],"related":["BPR-2434","BPR-2443","BPR-2447","BPR-2448","BPR-2453","BPR-2455","BPR-2459"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6","AC7","AC8"],"owner_step":"two frozen looks are built and not yet asked: the drawer's tabs for each document tab, and the follower on a pull request the viewer did not open"}
acceptance: []
---

# BPR-2458: The right drawer's tabs follow the document tab in front

## The owner's words

Attended review `42a5915968b032e1ca9099e6d224c144`, 2026-12-01:

- Of the report's side chats in the drawer ([[BPR-2443]]'s look, rejected): "I
  think the drawer's tabs need to get swapped out depending on which document
  tab is active."
- Of the tour's chats in the drawer (accepted, with a note): "the right drawer
  tabs should be context sensitive to the document tab open, meaning there
  should be only tour when the tour document is active."
- Of the tour follower (rejected): "Can't tell I'm the author in this
  fixture." The follower is to be judged on a pull request the viewer did not
  open, which carries a tour its author published.

## What was there

- The right drawer had one row of tabs per mode (Review: Comments, Tour,
  Agent; Author: Workflow, Tour, Agent) whatever document tab was in front.
- Beside a report the Comments tab held the report's chats under the name
  Comments, with Tour and Agent beside it ([[BPR-2443]]). In Author a report
  in front had no chats in the drawer at all: Ask follow-up opened a column
  beside the report.
- Beside the tour's tab the Tour tab held the tour's chats, with Workflow (or
  Comments) and Agent beside it (RFC-BPR-0133).
- The frozen look for RFC-BPR-0133 served a pull request the viewer opened,
  so the follower always showed the author's Accept and Edit tour.

## Design

`frontend-design:frontend-design` was loaded first. The surface is the
application's own drawer header, so the design is one of restraint: no new
chrome, the existing tab row, and names that say what a tab holds.

- **The core decides the drawer's tabs** from the mode, the kind of document
  tab in front and what the Tour tab holds (`core::decide_drawer_tabs`,
  `bpr/core/drawer_tabs.hpp`):

  | In front, in Review or Author | Tabs |
  |---|---|
  | A file's tab, or none | The mode's own: Comments, Tour, Agent; in Author Workflow, Tour, Agent. Tour only while it holds something. |
  | A report's tab | **Chats**, alone: the report's chats ([[BPR-2443]]'s three pages). |
  | The tour's tab | **Tour**, alone: the tour's chats (RFC-BPR-0133's three pages). |

  Overview, Discuss and Threads show no document tab and keep their own.
- **One tab is still a tab.** A document's drawer keeps the tab row with its
  one tab, so the header does not move and the page under it does not jump
  as the document tab changes. Chats is named for what it holds; the file
  comments' tools and the count of new comments are not shown on it. In
  Author the document's one tab stands in the tray's row; Author's Workflow,
  Tour and Agent are the code's.
- **Each context comes back as it was left.** Every page is the widget it
  was, hidden while its context is away: the code's tab in front (Review's,
  and Author's own row), the report's chat or its list, the tour part whose
  chat was open (reopened when the tour's tab is back), a question or reply
  half typed, and each page's scroll. Nothing is closed or rebuilt by a swap.
- **The drawer's width never changes** with its tabs; Expand and Restore work
  in each context ([[BPR-2455]]).
- **A tab the document's drawer does not hold is the code's**
  (`core::route_drawer_tab`). Turned to on its own account (by its place in
  the row, a window back from Overview on its Agent tab) it is remembered and
  shows when a file's tab is in front; the document stays. A person's
  gesture for it (Open Agent and its key, Ask Agent, the Agent command, a
  failed request's notice, following a tour) brings the nearest file's tab in
  front (`core::file_tab_to_return_to`: the one before the document in the
  strip, else the one after), with that tab beside it. With no file's tab the
  status line says the tab is beside the code.
- **Following a tour is beside the code**: a stop's place pressed in the
  tour's tab, Start tour and Open in tour show the file with the drawer on
  Tour, whatever tab the code's context was on.
- **In Author a report in front has its chats in the drawer**, as in Review:
  the drawer's context is the one rule for what the Comments page holds
  (`core::decide_comments_drawer_content(drawer_context)`, which replaces the
  Review-only rule of [[BPR-2434]]).

## Change

- Core: `bpr/core/drawer_tabs.hpp`, `src/drawer_tabs.cpp` (new):
  `drawer_context`, `drawer_document`, `drawer_tab`, `decide_drawer_context`,
  `decide_drawer_tabs`, `drawer_tab_in_front`, `route_drawer_tab`,
  `file_tab_to_return_to`, `decide_comments_drawer_content(drawer_context)`.
  The `(workbench_modality, bool)` overload in `workbench_interaction` is
  removed with its test, which moved.
- Qt: `workbench_window_drawer_tabs.cpp` (new): `apply_drawer_tabs`,
  `tray_tab_changed` (the tray's one change handler; the Author mirror's and
  the local draft's connections are folded into it), `present_tray_tab`,
  `request_drawer_tab` (public), `turn_drawer_to`, `remember_code_drawer_tab`,
  `leave_document_for_code`. `show_agent`, `show_tour_drawer_tab`, the Agent
  command and the return from Overview ask through `request_drawer_tab`;
  `apply_tour_drawer_content`, `apply_report_surface`,
  `apply_comments_drawer_content` and `apply_author_surface` apply the tabs;
  `fit_tray_tabs` names the first tab Chats beside a report;
  `apply_tour_surface` remembers and reopens the tour chat that was open;
  `follow_tour` makes Tour the code's tab; `show_author_tab` leaves the page
  alone beside a document. `TourContent` starts on the follower, the state
  the tab is built in.
- App (tests-on only): `--attended-drawer-context-look` (after the tour look,
  the Fixture agent's review and its report in front) and
  `--attended-tour-follower-look` on `returning-review-v1`, whose responses
  then carry a tour the pull request's author published
  (`github_public_path_fixture_options::AuthorsPublishedTour`,
  `overlay_authors_tour`, written by the publisher's own codec).
- Tests: `core_drawer_tabs` (new), `qt_drawer_tabs_scale_100/200` (new),
  `qt_chat_expansion_scale_*` (the column beside the code stands beside a
  file; the report's drawer has no other tab), the composed course (the
  report's and the tour's one tab; three new states `context-file-agent`,
  `context-report-chats`, `context-tour-chat`).
- Docs: `docs/ux/workbench-specification.md` ("The drawer's tabs follow the
  document tab in front", the composed course's states), RFC-BPR-0133 (owner
  amendment, 2026-12-01), `src/adapters/qt/AGENTS.md`.

## Acceptance

- AC1. The core decides the drawer's context and tabs: a file's tab has the
  mode's own, a report's tab Chats alone, the tour's tab Tour alone, in
  Review and Author; Overview, Discuss and Threads keep theirs.
- AC2. The window swaps the tabs when the document tab in front changes, in
  the tray's row, and never changes the drawer's width.
- AC3. Each context comes back as it was left: the tab in front, the chat
  open, words half typed and the page's scroll. No chat or draft is lost.
- AC4. A tab the document's drawer does not hold never shows beside the
  document; turned to on its own account it is remembered for the code; a
  gesture for it brings a file's tab in front.
- AC5. Expand and Restore work in each context ([[BPR-2455]]); RFC-BPR-0133
  AC06 holds.
- AC6. The composed course switches between a file's tab, the report's and
  the tour's and judges the drawer in each, at 100%, 200% and under Cocoa.
- AC7. Format, tidy on the changed units, the architecture boundaries and the
  documentation gate.
- AC8. Two frozen builds, Fixture agent only: the drawer's tabs on a pull
  request with a report and a tour; the follower on a pull request the viewer
  did not open that carries a published tour. Owner's verdicts pending.

## Verification

macOS arm64, dev preset (Debug), Fixture agent only. Lane
`worktree-agent-a697593158ee1df46`: `4a7a82e32`, `c5d12067a`, merge
`887020ece` of main `9b6f9c3a5` ([[BPR-2457]], [[BPR-2459]]), `71c494891`.
Every row below ran on the merged tree at `71c494891`.
`ctest --test-dir build/dev -R '^<row>$'`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_drawer_tabs` (new): the context for every mode, document kind and tour content; each context's tabs, none twice; the tab in front; a tab asked for (turn and gesture) beside the code and beside each document; the file's tab a gesture returns to; the Comments drawer beside a report, in Author as in Review. Also in the `core-only` preset, with `core_tour_authoring` and `core_workbench_interaction` | pass |
| AC2, AC3, AC4 | `qt_drawer_tabs_scale_100`, `_200` (new; windows 1280 and 1680 wide): beside a file Review's three tabs; beside the report one tab, Chats, the report's chats its page and no Agent; a tab turned to by its place stays out and is remembered; Author with the report in front has Chats alone in the tray's row; the tour's tab has Tour alone, in Author, with the tour's chats; back at the report its chat is open with the words half typed; back at the tour's tab the whole tour's chat is open with its words; back at the file Author's own row is on the tab remembered and Review on the Agent tab with the question half typed; the drawer's width equal at every swap; Open Agent beside the report activates the file's tab. A reviewer: no Tour tab with no tour; a tour its author published gives the follower with no Edit tour and no Accept; Discuss keeps its comments whatever tab is active. Author comes back on Workflow, or on Agent, as it was left | pass |
| AC5 | `qt_chat_expansion_scale_100`, `_200` (changed: the item's column stands beside a file; in the report's drawer a tab of the code's turned to leaves the chat expanded and a file's tab restores it); the composed course's `report-chat-answered-expanded` and `tour-stop-chat-answered-expanded` in the one-tab drawers | pass |
| AC6 | `application_composed_drawer_fit_scale_100`, `_200`, `_cocoa`: the report opened from the Agent tab has Chats alone at the drawer's width; Ask follow-up opens the closed drawer on the report's chats; the file again is on the Agent tab; the tour's tab has Tour alone and Author's row is not shown; new states `context-file-agent`, `context-report-chats`, `context-tour-chat`, each at 280, 300, 340, 420 px and in the narrowest window: file, report, tour, report, file, tour in front in turn, each as it was left (the Agent thread at the scroll it was read at, three drafts half typed, the report's chat, the whole tour's chat), the width equal at every swap, and Open Agent beside the tour's tab bringing the renderer's tab in front. 0 faults | pass |
| Not broken | `qt_workbench_window_scale_100`, `qt_item_side_chat`, `qt_text_zoom`, `qt_side_chat_tab_and_send_scale_100`, `qt_drawer_surfaces_fit_scale_100`, `application_follow_up_public_path` and `application_report_draft_reveal_public_path` (both changed: beside the report the drawer is Chats, and the Agent tab is the code's tab), `application_review_tour_composition_public_path`, `_cold_import_`, `_link_`, `_others_draft_`, `_page_home_public_path`, `application_unattachable_comment_public_path`, `application_review_submission_composition_public_path`, `application_fixture_agent_every_ask` (the launcher's own check, which opens every report) | pass |
| AC7 | `_coding-standard/scripts/format_check.py` (clang-format 22.1.8) on the 22 changed C++ files; `_coding-standard/scripts/tidy.py` on `drawer_tabs.cpp`, `workbench_window_drawer_tabs.cpp`, `workbench_window_author_mode.cpp`, `workbench_window_central_surface.cpp`, `workbench_window_comments_and_threads.cpp`, `workbench_window_local_draft.cpp`, `workbench_window_replies_and_review_composition.cpp`, `github_public_path_fixture.cpp`, `main.cpp` and the six new or changed tests: no finding (one, a widening cast in the fixture, fixed); `architecture_boundaries`, `architecture_boundary_contract`: pass; `python3 scripts/verify_documentation.py --root .`: `DOCUMENTATION_OK` | pass |
| AC8 | `scripts/freeze_attended_build.py freeze --name bpr-2458-drawer-context-v001 --fixture conventional-comments-v1 --open-file src/engine/renderer.cpp --argument=--attended-drawer-context-look --ready ATTENDED_DRAWER_CONTEXT_SHOWN --wait 300`: exit 0; `CHECK_OK (first head): ATTENDED_DRAWER_CONTEXT_SHOWN:documents=3`; `CHECK_OK fixture agent`, no real agent program started. Session line: Frozen from 71c494891a94 “The right drawer's tabs follow the document tab in front (BPR-2458)” (2026-12-01T09:21:24-08:00), HEAD of worktree-agent-a697593158ee1df46 at freeze. Root `/Users/jaeger/bpr-2458-drawer-context-v001.zn8h7sny`, launched with `python3 /Users/jaeger/bpr-2458-drawer-context-v001.zn8h7sny/launch.py`; executable sha256 `496f332c5895069db8961caca8e38b985abe4e9dff9917f21064425689df4268`. The build opens the fixture's authored pull request #21, writes a three-stop private tour, has the Fixture agent review the pull request and leaves the window in Review with three document tabs (renderer.cpp, Tour of #21, Review of #21), the report in front and Chats alone beside it | built, verdict pending |
| AC8 | `scripts/freeze_attended_build.py freeze --name bpr-2458-tour-follower-v001 --fixture returning-review-v1 --open-file src/engine/renderer.cpp --argument=--attended-tour-follower-look --ready ATTENDED_TOUR_FOLLOWER_SHOWN --wait 180`: exit 0; `CHECK_OK (first head): ATTENDED_TOUR_FOLLOWER_SHOWN:stops=3:read-only=1:edit-tour=0`; `CHECK_OK fixture agent`, no real agent program started. Session line: Frozen from 71c494891a94 “The right drawer's tabs follow the document tab in front (BPR-2458)” (2026-12-01T09:21:24-08:00), HEAD of worktree-agent-a697593158ee1df46 at freeze. Root `/Users/jaeger/bpr-2458-tour-follower-v001.36_nijv8`, launched with `python3 /Users/jaeger/bpr-2458-tour-follower-v001.36_nijv8/launch.py`; executable sha256 `6959fe003512fd149215878a5fc0ce634ed5aeadda093e808a78a3f2397a46ad`. The viewer is `jiayin`, the pull request's author `fixture-author`: no Author mode is offered, and the drawer's Tour tab follows the author's published three-stop tour, at its first stop beside renderer.cpp line 6, with Previous and the next stop and no Edit tour or Accept | built, verdict pending |

Renders, native look (Cocoa, kept off screen, light, the display's 200%), the
composed course's own, under
`/private/tmp/claude-501/-Users-jaeger-Documents-GitHub-BetterPullReview/78f52950-62e8-4272-b0ec-08fec46ca508/scratchpad/bpr2458-renders/cocoa-macos/`:
`drawer-light-200-context-file-agent-*`, `-context-report-chats-*`,
`-context-tour-chat-*` (each drawer width, and `-window` for the whole
window), `-report-chats-empty-280*`, `-tour-chats-empty-280*`,
`-tour-follower-280*`.

## Limits

- **The Agent tab is not beside a report or the tour's tab.** A report is
  opened from the Agent tab, and its tab then has the report's chats alone;
  the Agent tab is one press away (the file's tab, or Open Agent). This is
  the owner's rule taken at its word for the report ("the drawer should just
  contain the side chat sessions", "tabs need to get swapped out"); whether
  Agent should stay beside a report is the look's to say.
- **Chats** is the name chosen for the report's one tab. The owner named
  only the tour's ("only tour").
- A gesture for a code tab with no file's tab in the strip only says so in
  the status line.
- In a window too narrow for every drawer at its width, the tour's document
  (wider at its narrowest than the code) squeezes the drawers beside it, as
  before this card (RFC-BPR-0133); the tab swap itself changes no width.
- The follower look's published tour is served by the fixture's responses
  (`overlay_authors_tour`, on the committed `returning-review-v1` contract),
  not by a contract directory of its own: a contract that carries comment
  addresses needs a new field shape in
  `tests/scripts/github_contract_fixture_security_tests.py`, which this card
  did not change.
- The left drawer is on Search when the drawer-context look opens (the tour
  look passes through Author). Whether main does the same was not checked.
- `tests/workbench_case_inventory.json` and the production manifest pin were
  not resealed for the new tests and source files (the coordinator's).
- `qt_drawer_surfaces_fit_scale_125/200` and the Windows and Linux builds
  were not run.

## Owner judgement

Two looks are frozen and not yet asked; each is one Accept or Reject:

1. The drawer's tabs for each document tab (file, report, tour).
2. The follower on a pull request the viewer did not open.
