---
schema: "implement-rfc.card.v1"
id: "BPR-2597"
title: "Discuss and the tour's tab rewrap at every text zoom, like a report"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09","reservation":"docs/issues/_reservations/BPR-2597--BPR-2597--c4b9614e3a4a.json","related_cards":["BPR-2589","BPR-2444"]}
acceptance: [{"criterion":"Discuss's card column and the tour's tab keep their reading width in interface pixels at every zoom and rewrap inside it, as BPR-2589 does for reports","outcome":"pass","revision":"ba90205b1","evidence":{"kind":"command","detail":"qt_thread_moves_scale_100/125/200 (test_discuss_and_tour_rewrap_at_text_zoom, 3000 and 900 px windows: more lines at 150%, fewer at 67%, column unchanged, no line past it, no sideways range, Actual Size as before) pass; reverting the Discuss fix fails it (column 1650 at 150%, 4 lines as at 100%), reverting the tour fix fails it (column 1290 not 860). test_zoom_keys_follow_the_keyboard_to_the_text, application_composed_drawer_fit_scale_100/200 and verify_test_waits pass; touched files formatted with clang-format 22."}}]
---

# BPR-2597: Discuss and the tour's tab rewrap at every text zoom, like a report

[[BPR-2589]] stopped the report column growing with the text zoom. Discuss's
card column and the tour's tab still grow. The owner accepted making them match.

## Resolution

Discuss's card column is the Discuss reading width and the tour's tab its 860
pixel document width, in interface pixels at every text zoom; zoomed type
wraps again inside them (commit `ba90205b1`).
`docs/ux/appearance-and-accessibility.md` now says no reading width grows with
the zoom.

The tour's tab fits its margins on a resize or a font change, not when a
vertical scroll bar comes or goes, so its column can stand up to a scroll bar
wider than 860 until the next fit. This predates the card and is unchanged.
