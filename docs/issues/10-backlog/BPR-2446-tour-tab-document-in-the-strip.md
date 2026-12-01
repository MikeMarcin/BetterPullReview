---
schema: "implement-rfc.card.v1"
id: "BPR-2446"
title: "The tour's tab: \"Tour of #N\" in the strip, its document drawn from the editor's parts, both drawers kept; Expand opens it and the tour page is removed"
status: "Backlog"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2445"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"1","covers":["AC01","AC02","AC06"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2446: The tour's tab: "Tour of #N" in the strip, its document drawn from the editor's parts, both drawers kept; Expand opens it and the tour page is removed

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 1; covers AC01, AC02, AC06.

## Scope

- The strip draws the tour's tab: "Tour of #N" (or "Tour of this draft")
  with the drawer's route glyph, one per window, closable.
- With the tour's tab in front the one `review_tour_editor` stands where
  the comparison stands, as the document: title, one line of state, the
  head card (Draft Tour, the chat toggle, the focus chip, Reset tour, the
  publication state and Publish…), the stops on the amber line, each a card
  with its title, place, explanation, its own lines and its row, and Add
  stop. Publish… opens what GitHub will show in the document.
- The review bar's file controls stay in place and off, as beside a report.
  Both drawers stay.
- Removed: the tour page in the centre stack, Back to the code and its Esc,
  `open_tour_page`, `close_tour_page`, `tour_page_open`, the editor's page
  layout.

## Acceptance

- **AC1:** Qt tests: the strip's tab, its title for a numbered pull request
  and a local draft, one tab on a second open, the document's parts, a
  stop's lines from the snippet host, both drawers shown.
- **AC2:** no `workbenchTourPage`, Back to the code or Expand remains in the
  sources or the window.
