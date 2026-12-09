---
schema: "implement-rfc.card.v1"
id: "BPR-2599"
title: "Wide font: Home row chip, submission editor rows and drawer parts keep their words"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2599--BPR-2600--b61d28453be9.json","origin":"BPR-2546..2549 implementer report, 2026-12-09"}
acceptance: [{"criterion":"qt_home_list_scale_*, qt_review_submission_editor_scale_*, qt_drawer_parts_scale_* and qt_drawer_surfaces_fit_scale_* pass with BPR_TEST_FONT_STRETCH=125 and without it","outcome":"pending","revision":"3a01fc72f","evidence":{"kind":"observation","detail":"Not started."}}]
---

# BPR-2599: Wide font: Home row chip, submission editor rows and drawer parts

Still failing with the font stretched after BPR-2546..2549: the Home row's chip
at 360 px; a selected submission-editor row draws no words before its chevron;
the drawer's 375 px tab row, 260 px drag limit and restored rail width; the
Agent tab pans sideways at 280 px; the Repositories drawer heading clips at the
1105 px review-bar floor.
