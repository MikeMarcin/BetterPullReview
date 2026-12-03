---
schema: "implement-rfc.card.v1"
id: "BPR-2451"
title: "Add tour stop and Use these lines from the code, with the tour in a tab"
status: "Done"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2446"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"5","covers":["AC08"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2451: Add tour stop and Use these lines from the code, with the tour in a tab

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 5; covers AC08.

## Scope

Question 6, answered B, with the owner's note "And option should only exist
for authors."

- Add tour stop (the code's context menu, the Pull Request menu, ⌥⇧T) adds
  the stop at the end of the tour, not accepted, brings the tour's tab in
  front in Author and opens the new stop's fields. The file's tab keeps its
  place.
- It exists only for the author.
- While a stop is being edited in the tab, the code's context menu offers
  "Use these lines for stop N", which sets that stop's lines from the
  selection; the stop's card says which lines it has.

## Acceptance

- **AC1:** composed test: Add tour stop from selected lines on an authored
  pull request ends in Author, the tour's tab in front, the new stop's
  title field holding the keyboard, the file's tab still in the strip.
- **AC2:** Qt test: Use these lines for stop N is in the context menu only
  while that stop is edited, and retargets it.
- **AC3:** neither is offered on a pull request the account did not open.

## Evidence

Landed 2026-12-01 on the implementing lane.

- Add tour stop (the code's menu, the Pull Request menu, Option-Shift-T)
  adds the stop at the end of the tour and brings the tour's tab in front
  at it, in Author, with its title field open (question 6: B). A local
  draft does the same.
- While a stop is being written in the tab, the code's menu offers **Use
  these lines for stop N**: the editor's own retarget, then the tab back in
  front at the stop.
- A stop's place in the tab opens its file as a tab of its own at the
  window's comparison; pressed while a refresh is still settling on a new
  head, it opens once the window has settled.
- **AC1:** `application_review_tour_composition_public_path` (the tab in
  front, Author, the new stop last and selected, its title field holding
  the keyboard, the file's tab still in the strip) passes.
- **AC2:** `qt_workbench_window_scale_*`
  (`test_tour_retarget_key_reaches_only_the_outline`: the item only while a
  stop is written, by its number; taken, one retarget and the tab in
  front) and `application_review_tour_publication_maintenance` (the code's
  menu retargets the stop being written, and the replacement publishes)
  pass.
- **AC3:** `qt_workbench_window_scale_*` (the code's menu on a pull request
  the account did not open) and
  `application_review_tour_others_draft_public_path` pass.
