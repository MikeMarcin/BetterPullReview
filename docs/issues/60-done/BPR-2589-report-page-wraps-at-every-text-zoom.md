---
schema: "implement-rfc.card.v1"
id: "BPR-2589"
title: "A report's page wraps again at every text zoom"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2589--BPR-2589--dc43b65c2849.json","related_cards":["BPR-2444","BPR-2299"]}
acceptance: [{"criterion":"In a pane wider or narrower than the reading width, zoom rewraps the report in a column that keeps the reading width in interface pixels, with no line past the column, and Actual Size restores the wrapping","outcome":"pass","revision":"3b98f9060","evidence":{"kind":"command","detail":"qt_agent_report_view check_text_zoom_rewraps (1700 and 900 px panes; reverting the fix fails it), qt_text_zoom, report scale rows and application_composed_drawer_fit_scale_100/200 pass; format and tidy clean."}},{"criterion":"A report first shown at a stored zoom wraps as one zoomed to it live","outcome":"pass","revision":"3b98f9060","evidence":{"kind":"command","detail":"qt_agent_report_view check_text_zoom_rewraps (1700 and 900 px panes; reverting the fix fails it), qt_text_zoom, report scale rows and application_composed_drawer_fit_scale_100/200 pass; format and tidy clean."}}]
---

# BPR-2589: A report's page wraps again at every text zoom

## Origin

> Review report line wrapping seems broken for text zoom. Or rather it doesn't seem to adjust at all for it.

## Resolution

[[BPR-2444]] scaled the report column's maximum width with the zoom, so in a
pane wider than the reading width every line kept its words and the page only
grew. The column now stays at the reading width in interface pixels, and the
page rewraps inside it (commit `3b98f9060`). Discuss's column and the tour tab
still grow with the zoom.
