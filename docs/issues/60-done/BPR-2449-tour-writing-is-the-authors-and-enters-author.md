---
schema: "implement-rfc.card.v1"
id: "BPR-2449"
title: "Tour writing is the author's and enters Author: the menu, the context menu, Overview's Open tour and the Workflow row"
status: "Done"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2445", "BPR-2448"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"4","covers":["AC01","AC05"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2449: Tour writing is the author's and enters Author: the menu, the context menu, Overview's Open tour and the Workflow row

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 4; covers AC01, AC05.

## Scope

- Prepare review tour and Add tour stop exist in the Pull Request menu, and
  Add tour stop in the code's context menu, only for the author
  (`core::tour_writing_offered`); for anyone else they are absent, not
  greyed.
- Every entry point brings the tour's tab in front and puts the window in
  Author (`core::decide_tour_entry`); nothing else changes mode.
- Author's Workflow checklist gains the Review tour row under Prepare: "Not
  started", "Draft, 2 stops, 1 to accept" or "Published", with Prepare or
  Open tour.
- Overview's Tour tab: Continue in Review becomes Open tour and enters
  Author; Start tour is unchanged.

## Acceptance

- **AC1:** Qt and composed tests on an authored pull request: each entry
  point ends in Author with one "Tour of #N" tab in front.
- **AC2:** on a pull request the account did not open: no menu, context
  menu, drawer or Overview offers Prepare review tour, Add tour stop, Draft
  Tour, a tour chat or Publish…; a published tour can still be followed.

## Evidence

Landed 2026-12-01 on the implementing lane, as one change with
[[BPR-2446]] (see its evidence for how the slices were verified together).

- `workbench_window::open_tour_tab(entry point)` asks
  `core::decide_tour_entry`: for the author each entry point (Prepare
  review tour, the Workflow checklist's Review tour row, Overview's Prepare
  review tour and Open tour, the follower's Edit tour, Add tour stop) opens
  the one tour's tab and enters Author; for anyone else it does nothing.
- Prepare review tour and Add tour stop are not in the Pull Request menu or
  the code's menu for a pull request the account did not open; Overview's
  Tour tab and the drawer's show nothing to write with.
- The Workflow checklist has a Review tour row under Prepare ("Not
  started", "Draft, N stops, M to accept", "Published") with Prepare or
  Open tour (`core::decide_tour_workflow_row`, `with_tour_row`).
- **AC1:** `qt_workbench_window_scale_*`, `qt_drawer_parts_scale_*` and
  `core_tour_authoring` pass; composed,
  `application_review_tour_composition_public_path` (Prepare review tour,
  Open tour from Overview, Edit tour, Add tour stop), the publication
  courses, `application_tour_chat_queue_*` and
  `application_local_draft_tour_desktop_public_path` run as the author and
  pass.
- **AC2:** `application_review_tour_others_draft_public_path` (no menu,
  code menu, drawer, Overview or entry point offers tour writing on a pull
  request the account did not open) passes; a published tour is still
  followed (`core_overview_tour`, the reader's Start tour in
  `application_review_tour_cold_import_public_path`).
