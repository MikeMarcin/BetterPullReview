---
schema: "implement-rfc.card.v1"
id: "BPR-2453"
title: "Verify and close RFC-BPR-0133"
status: "In Progress"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2445", "BPR-2446", "BPR-2447", "BPR-2448", "BPR-2449", "BPR-2450", "BPR-2451", "BPR-2452"]
closeout_for: ["RFC-BPR-0133"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"6","covers":["AC10"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2453: Verify and close RFC-BPR-0133

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 6; covers AC10.

RFC base: `bca674ef5b362ec5e0f5494fcac0e55564ea1e2b`.

Reservation: `docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json`.

## Scope

- The amendments recorded on RFC-BPR-0039, 0085, 0100, 0106, 0112, 0128 and
  0130 and on [[BPR-1781]].
- One frozen build (`scripts/freeze_attended_build.py freeze`, fixture
  agent only) on a fixture that holds an authored pull request with a tour,
  for the owner's look (AC10): the tab, the chats beside it and the
  follower.
- The documentation gate and the per-criterion ledger.

## Acceptance

- **AC1:** every criterion AC01 to AC09 evidenced in the checklist below.
- **AC2 (AC10):** the owner accepts the tab, the chats beside it and the
  follower on the frozen build. Human verdict; pending until recorded.

## Closeout checklist

| Criterion | Status and evidence |
|---|---|
| **AC01:** On an authored pull request, each entry point of the table puts the window in Author with one "Tour of #N" tab in front, both drawers shown, and a second use brings the same tab in front. | Evidenced. `core_document_tabs` (one tour tab, a second open brings it in front), `core_tour_authoring` (each entry point opens the tab and enters Author), `qt_workbench_window_scale_100/125/200` and, composed, `application_review_tour_composition_public_path` (Prepare review tour, Overview's Open tour, Edit tour, Add tour stop) and `application_composed_drawer_fit_scale_100` (both drawers beside the tab). [[BPR-2445]], [[BPR-2446]], [[BPR-2449]]. |
| **AC02:** In the tab, every stop shows its title, place, explanation and its own lines; Draft Tour, a proposal's parts, a stop's edit, Accept, Reset tour and Publish… each do what they do today, observed on the fixture agent. | Evidenced on the Fixture agent. `application_composed_drawer_fit_scale_100` reaches `tour-tab-empty`, `-drafting`, `-proposal`, `-proposal-editing`, `-reset-asked`, `-reset-done`, `-proposal-one-added`, `tour-tab` (every stop with its title, place, explanation and own lines), `-stop-editing`, `-stop-remove-asked` and the revision states; the publication courses (`application_review_tour_publication_*`) publish from the tab's publication section. [[BPR-2446]]. |
| **AC03:** A part's chat toggle opens that part's chat in the drawer's Tour tab with the drawer's width unchanged; closed, the chat is a row of the list that opens it again with its turns; an answer not seen is marked new. | Evidenced. `qt_tour_chat_in_tab` (the chat in the drawer's Tour tab, the drawer's width unchanged, the row that opens it again with its turns, the unread mark) and the composed course's `tour-stop-chat-*`, `tour-chats-list` and `tour-whole-chat-*` states at 280, 300, 340 and 420. [[BPR-2447]]. |
| **AC04:** Beside a file's tab the drawer's Tour tab shows the tour to follow with none of the writer's controls, arriving at a stop shows its code, and Edit tour (the author only) opens the tab at that stop. | Evidenced. `qt_review_tour_stop_view`, `qt_tour_stop_card_cleanup` and the composed course's `tour-follower` and `tour-follower-next-stop` (none of the writer's controls, arriving shows the stop's code, Edit tour opens the tab at that stop in Author). [[BPR-2448]]. |
| **AC05:** On a pull request the account did not open, no menu, context menu, drawer or Overview offers Prepare review tour, Add tour stop, Draft Tour, a tour chat or Publish…, and a published tour can still be followed. | Evidenced. `core_tour_authoring`, `core_overview_tour`, `qt_workbench_window_scale_*` (the menus) and `application_review_tour_others_draft_public_path` (no menu, code menu, drawer, Overview or entry point offers tour writing; a private draft is shown nowhere and not written to). A published tour is still followed: `core_overview_tour` and the reader's Start tour in `application_review_tour_cold_import_public_path`. [[BPR-2449]], [[BPR-2450]]. |
| **AC06:** No Expand, tour page, Back to the code or chat column remains, and no gesture changes the drawer's width. | Evidenced, with one thing for the owner to see. No `workbenchTourPage`, `workbenchTourPageBack`, `workbenchExpandTourTool` or `workbenchTourChatSplit` is in `src/`, and the Qt and composed courses refuse each in the window; opening or closing a chat changes no width (`qt_tour_chat_in_tab`). The one gesture that widens the drawer is Expand on a chat with an agent ([[BPR-2455]], merged from main while this was built), which Restore puts back exactly; the RFC's As built section records it. [[BPR-2446]], [[BPR-2447]]. |
| **AC07:** A draft and its chats saved before this change open in the tab and the drawer with their stops, acceptance, proposals and turns as they were. | Evidenced by this build writing and reopening, not by a store an earlier build wrote. No store, schema or tour model code changed (`git diff` against main touches nothing under `src/adapters/sqlite` or the tour host). A draft reopens equal to the one saved (`application_review_tour_composition_public_path`, `application_review_tour_others_draft_public_path`), a tour's chats reopen with their turns and native sessions (`application_native_agent_sessions`: `tour-native`, `tour-native-reopen`; `application_tour_chat_queue_*`). [[BPR-2450]], [[BPR-2452]]. |
| **AC08:** Add tour stop from selected lines brings the tour's tab in front, in Author, with the new stop's fields open (question 6: B), and is offered to the author only; Use these lines for a stop being edited sets that stop's lines from the code's selection. | Evidenced. `application_review_tour_composition_public_path` (Add tour stop: the tab in front, Author, the new stop last, its title field holding the keyboard, the file's tab still in the strip), `qt_workbench_window_scale_*` (Use these lines for stop N only while that stop is written; neither offered to a non-author) and `application_review_tour_publication_maintenance` (the code's menu retargets the stop being written). [[BPR-2451]]. |
| **AC09:** Every state of the tab, the follower and the chats' pages fits: the composed courses and the fit sweeps hold them at the drawer's widths and the window's narrowest, in the application's own window. | Evidenced. `application_composed_drawer_fit_scale_100`, `_200` and `_cocoa` with the tab's, the chats' and the follower's states reached and no fault; `qt_drawer_surfaces_fit_scale_100/125/200`. [[BPR-2452]]. |
| **AC10:** The owner accepts the tab, the chats beside it and the follower on a frozen build whose fixture holds an authored pull request with a tour. | Pending: the owner's look. Frozen with `scripts/freeze_attended_build.py freeze --name rfc-bpr-0133-tour-tab-v001 --fixture conventional-comments-v1 --open-file src/engine/renderer.cpp --argument=--attended-tour-look --ready ATTENDED_TOUR_SHOWN` (the Fixture agent only): exit 0; `CHECK_OK (first head): ATTENDED_TOUR_SHOWN`; `CHECK_OK fixture agent`, no real agent program started. Session line: Frozen from add46ee5ed57 “Write a tour in its own tab, with its chats and the follower in the drawer (RFC-BPR-0133)” (2026-12-01T04:01:18-08:00), HEAD of worktree-agent-ab543ff319fa094f4 at freeze. Root `/Users/jaeger/BPR-attended/rfc-bpr-0133-tour-tab-v001.gkzvpl6y`, executable sha256 `30b94c4f8ca9ebb8621ffa3f042aac030231f648fc626a2c11ab878e047ebd14`. The build opens the fixture's authored pull request, writes a three-stop private tour through the window's own gestures and leaves the tour's tab in front. No attended session was opened for it. |
