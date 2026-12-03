---
schema: "implement-rfc.card.v1"
id: "BPR-2445"
title: "The tab model has a tour kind, and core decides who may write a tour and where an entry point leads"
status: "Done"
rfcs: ["RFC-BPR-0133"]
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"core","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"1, 4","covers":["AC01","AC05"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2445: The tab model has a tour kind, and core decides who may write a tour and where an entry point leads

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 1, 4; covers AC01, AC05.

## Scope

- `core::document_tab` gains a tour kind beside a file and a report, with
  `open_tour_tab_intent`: one tour tab per window's collection, opened after
  the active tab and made active, activated again when already open. It
  never loads, takes no comparison and is not persisted, as a report's tab.
- `core/tour_authoring.hpp`: whether tour writing is offered
  (`tour_writing_offered`, from `author_case_of`), where an entry point
  leads (`decide_tour_entry`: refused, or the tab in Author, at a stop, with
  its fields open), what the drawer's Tour tab holds
  (`decide_tour_drawer_content`: nothing, the invitation, the follower, the
  chats), which chats page (`decide_tour_chats_page`), the tour's chats in
  brief in the tour's order (`plan_tour_chats`), the Workflow row
  (`decide_tour_workflow_row`) and whether a draft is shown at all
  (`tour_draft_shown`, question 7).

## Acceptance

- **AC1:** core tests without `QApplication` hold each decision above,
  including the refusals for a non-author and the closed pull request.
- **AC2:** `core-only` builds and its tests pass; `architecture_boundaries`
  passes.

## Evidence

Landed 2026-12-01 on the implementing lane.

- `core::document_tab::Tour`, `document()` and `open_tour_tab_intent`
  (`src/core/include/bpr/core/document_tabs.hpp`): every rule a report's tab
  has (never loaded, no comparison, not persisted, a file reference opens the
  file's tab beside it) now holds for a document, the tour's tab included.
- `src/core/include/bpr/core/tour_authoring.hpp`: `tour_writing_offered`,
  `decide_tour_entry`, `tour_draft_shown`, `decide_tour_drawer_content`,
  `plan_tour_chats` with `tour_chat_key` and `tour_thread_of_key`,
  `decide_tour_chats_page`, `decide_tour_workflow_row`.
- `core::chat_excerpt` is the one line a list of chats says of a text, the
  report's chats' and the tour's.
- `core::decide_overview_tour`: a private draft on a pull request the viewer
  may not write a tour for is shown nowhere (question 7); a published one is
  followed.
- **AC1:** `core_tour_authoring`, `core_document_tabs` and
  `core_overview_tour` pass (dev preset, 3 of 3).
- **AC2:** `core-only` and `architecture_boundaries` are run once for the RFC
  at [[BPR-2452]], which records them.
