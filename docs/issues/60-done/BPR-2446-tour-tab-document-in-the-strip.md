---
schema: "implement-rfc.card.v1"
id: "BPR-2446"
title: "The tour's tab: \"Tour of #N\" in the strip, its document drawn from the editor's parts, both drawers kept; Expand opens it and the tour page is removed"
status: "Done"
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

## Evidence

Landed 2026-12-01 on the implementing lane, with [[BPR-2447]] to
[[BPR-2451]]: the tab, its chats, the follower and the author's entry
points were built as one change to the one tour editor and are verified
together, not as separately landed slices.

- `qt::review_tour_editor` has two faces (`tour_editor_mode::document`,
  `::route`); the window moves the one editor between the tab's page
  (`workbenchTourDocument`, in the document column beside the comparison
  and the report) and the drawer. `document_tab_strip` draws a tour's tab
  with the route glyph and Close Tour alone in its menu.
- The document: a centred column (860 at most) of the head card (title,
  state, Draft Tour's row, the agent's bar) and one card per stop; a stop at
  rest shows its title, its place as a link, its explanation, its own lines
  as a code box from the stop's permalink through the existing snippet
  host, and what it needs with Accept. Publish… opens the publication
  section at the foot of the same column.
- Removed: the tour page, Expand, Back to the code, `open_review_tour`,
  `open_tour_page`, `close_tour_page`, `tour_page_open`.
- **AC1:** `qt_workbench_window_scale_100/125/200` (the tab, its title, one
  tab on a second open, Review kept with the tab), `qt_document_tabs_scale_*`,
  `qt_review_tour_stop_view`, `qt_tour_stop_acceptance_card`,
  `qt_tour_stop_card_cleanup`, `qt_review_tour_publication_working` and
  `qt_drawer_surfaces_fit_scale_100/125/200` (the tab at the window's
  narrowest and a wide width, both drawers shown) pass in the lane's final
  run; `application_composed_drawer_fit_scale_100` reaches `tour-tab-empty`
  to `tour-tab-narrowest-window` with every stop's explanation and own
  lines shown. The composed window's title reads "Tour of #N"; a local
  draft's reads "Tour of this draft".
- **AC2:** no `workbenchTourPage`, `workbenchTourPageBack` or
  `workbenchExpandTourTool` is in `src/`; the Qt and composed courses refuse
  each in the window.
