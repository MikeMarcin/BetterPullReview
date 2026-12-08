---
schema: "implement-rfc.card.v1"
id: "BPR-2211"
title: "The report file tab stays light in Dark mode"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac"]
metadata: {"origin":"RFC-BPR-0120 verification, 2026-11-16 (docs/verification/RFC-BPR-0120.md, Observed, not judged)","related_cards":["BPR-2083","BPR-2189"],"reservation":"docs/issues/_reservations/BPR-2210--BPR-2212--280bc3e89003.json"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"ctest --preset dev -R '^qt_document_tab_face(_cocoa)?$': both Passed. Tabs renderer.cpp, Check report and frame.cpp, report in front and a file in front: in Dark the face is dark and the words light, the report tab's face and words match the file tab in the same position, and its glyph is tinted to the words' ink. equal_tab_bar now paints from the strip's palette (Window ground, Base front face, PlaceholderText behind) instead of the native tab style, which kept a light face under the Dark profile."}},{"criterion":"AC02","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"The same test switches Light->Dark and Dark->Light with the report tab open and checks the drawn colours after each switch (repaint_glyphs updates the bar)."}},{"criterion":"AC03","outcome":"pass","revision":"32a69289d","evidence":{"kind":"command","detail":"tests/adapters_qt/document_tab_face_tests.cpp grabs the strip and reads the drawn face and word colours in both modes, under the offscreen look and natively under the macOS style; qt_document_tab_glyph and qt_button_faces(_cocoa) still pass."}}]
---

# BPR-2211: The report file tab stays light in Dark mode

In the main-window renders for [[BPR-2189]], the tab a report opens in (the existing report viewer's file tab) kept a light face while the rest of the window was Dark.

Where it lives: the tab and its page-glyph icon are built in `src/adapters/qt/src/document_tab_strip.cpp` (`report_glyph`, and the `tab.Report` branch that calls `Bar->addTab`); the page it shows is `src/adapters/qt/src/agent_report_view.cpp` and `report_page.cpp`. Find whether the light face comes from the tab bar's native style, a fixed tab colour, or the glyph being painted from a stale palette. This predates RFC-BPR-0120.

## Acceptance

- AC01: In Dark, a report's tab face, text and glyph use the Dark palette and match the file tabs beside it.
- AC02: Switching Light and Dark while a report tab is open repaints it.
- AC03: A render check reads the tab's drawn colours in both modes.
