---
schema: "implement-rfc.card.v1"
id: "BPR-2210"
title: "A local check report card's Passed and Failed words are not drawn in their outcome colours on native macOS"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac"]
metadata: {"origin":"RFC-BPR-0120 verification, 2026-11-16 (docs/verification/RFC-BPR-0120.md, Observed, not judged)","related_cards":["BPR-2083","BPR-2189"],"reservation":"docs/issues/_reservations/BPR-2210--BPR-2212--280bc3e89003.json"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"ctest --preset dev -R '^qt_local_check_outcome_colour(_cocoa)?$': both Passed. The cocoa row runs the macOS style natively (BPR_NATIVE_LOOK=1, light and dark system appearance) and checks Passed, Failed and Stopped in Light->Dark and Dark->Light: each word's drawn pixels sit within 24 of its outcome colour and more than 40 from the text colour. Before the fix the same probe read Passed light at 62.5 from the outcome colour and 0 from the text colour. The word is now painted by outcome_word::paintEvent from local_check_card::outcome_colour over the parent's palette, so no style palette replaces it."}},{"criterion":"AC02","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"tests/adapters_qt/local_check_outcome_colour_tests.cpp renders each card with QWidget::grab and reads the word's pixels, not the label palette; renders go to BPR_LOCAL_CHECK_RENDER_DIR. Composed: local_draft_check_desktop_public_path natively in Dark exits 0 (local-draft-check-desktop-public-path:pass)."}},{"criterion":"AC03","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"The offscreen row qt_local_check_outcome_colour (Fusion, Light and Dark profiles) passes the same pixel check; the word keeps its font, wrap and object name localCheckOutcome."}}]
---

# BPR-2210: A local check report card's Passed and Failed words are not drawn in their outcome colours on native macOS

[[BPR-2189]]'s verification renders showed the outcome word on a local draft check report card ("Passed", "Failed") in the ordinary text colour.

Where it lives: `src/adapters/qt/src/local_check_card.cpp`. `local_check_card::outcome_colour` picks a light or dark green or red and `QPalette::WindowText` of the outcome label is set to it (around lines 61-176). On native macOS the style draws a `QLabel` from its own palette and overrides the label palette, so the colour does not show. The same code is expected to work under Fusion.

## Acceptance

- AC01: On native macOS, in Light and Dark, each outcome word is drawn in its outcome colour, or the card carries the outcome some other way that survives the native style (for example a stylesheet colour or a custom paint).
- AC02: A render check reads back the drawn colour of the word, not the label palette.
- AC03: Other platforms are unchanged.
