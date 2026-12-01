---
schema: "implement-rfc.card.v1"
id: "BPR-2450"
title: "A private tour draft on a pull request the account did not open"
status: "Done"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2449"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"4","covers":["AC05","AC07"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2450: A private tour draft on a pull request the account did not open

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 4; covers AC05, AC07.

## Scope

Question 7, answered A: kept on disk, shown nowhere.

- A private draft the account wrote on a pull request it did not open is not
  presented: the drawer, Overview and the tab show nothing of it
  (`core::tour_draft_shown`). The store is not written; nothing is deleted.
- A tour imported to follow (read-only, bound to a published tour) is not
  such a draft and is followed as before.
- The same draft shows again unchanged when the account is the author (the
  pull request reopened by its author's account): its record was not
  touched.

## Acceptance

- **AC1:** core test of `tour_draft_shown`; host or composed test that a
  non-author's stored draft stays byte-identical in the store after the
  window opens and closes on it, and that no surface shows its stops.

## Evidence

Landed 2026-12-01 on the implementing lane.

- `core::decide_overview_tour` and `core::tour_draft_shown`: a private
  draft on a pull request the viewer may not write a tour for is shown
  nowhere; a tour imported to follow, or bound to a published tour, is
  followed.
- The host writes nothing to such a draft: `observe_tour_head` asks
  `tour_draft_shown` before it notes the head the draft stands at.
- **AC1:** `core_tour_authoring` and `core_overview_tour` pass. Composed,
  `application_review_tour_others_draft_public_path`
  (`test_review_tour_composition_public_path --others-draft`) writes a
  draft as the author, opens the same profile on the pull request as
  someone else's (no label, drawer tab, Overview tab, strip tab or entry
  point shows the draft or offers to write one, and the draft the host
  holds equals the one written, at its saved revision), then opens it as
  the author's again and finds the draft equal to the one written, revision
  included. The store's file is not compared byte for byte: SQLite may
  rewrite a file it only read. The record, with its revision, is what is
  held equal.
