---
schema: "implement-rfc.card.v1"
id: "BPR-2449"
title: "Tour writing is the author's and enters Author: the menu, the context menu, Overview's Open tour and the Workflow row"
status: "Backlog"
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
