---
schema: "implement-rfc.card.v1"
id: "BPR-2212"
title: "The main-window render shows fragments at the Tour drawer's right edge"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac"]
metadata: {"origin":"RFC-BPR-0120 verification, 2026-11-16 (docs/verification/RFC-BPR-0120.md, Observed, not judged)","related_cards":["BPR-2083","BPR-2189"],"reservation":"docs/issues/_reservations/BPR-2210--BPR-2212--280bc3e89003.json"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"2e78b3f89","evidence":{"kind":"command","detail":"Not reproduced: obsolete. The Tour became a tab with its chats in the drawer at bacb26c35, and the code the card names (tour_chat_drawer_minimum_width / tour_chat_drawer_maximum_width) no longer exists. Re-rendered natively in Dark at 2x: composed_drawer_fit_public_path under QT_QPA_PLATFORM=cocoa BPR_NATIVE_LOOK=1 BPR_NATIVE_LOOK_SCHEME=dark (67 states, renders such as drawer-dark-200-tour-follower-narrowest-window-280-window.png): the Tour drawer's right edge is clean, with no fragments outside it."}},{"criterion":"AC02","outcome":"pass","revision":"2e78b3f89","evidence":{"kind":"command","detail":"The composed drawer fit course checks every drawer state at widths 280-420 and the narrowest window for children cut by or drawn outside the drawer; no state reports a drawer wider than its space or a fragment at its edge."}},{"criterion":"AC03","outcome":"pass","revision":"2e78b3f89","evidence":{"kind":"command","detail":"ctest --preset dev -R '^application_composed_drawer_fit_scale': application_composed_drawer_fit_scale_100 and _200 Passed (the gated offscreen rows, tour stop, follower, chats and invitation states included)."}}]
---

# BPR-2212: The main-window render shows fragments at the Tour drawer's right edge

The offscreen main-window render with the Tour drawer open shows fragments at the drawer's right edge. A possible cause is the drawer being wider than the space the window gives it. Pre-existing; not caused by RFC-BPR-0120, and not yet reproduced or diagnosed.

Where it lives: drawer width, clamping and bounds in `src/adapters/qt/src/workbench_window_settings_and_layout.cpp` (the Tour chat width and `tour_chat_drawer_minimum_width` / `tour_chat_drawer_maximum_width`, around lines 729-948) and `src/adapters/qt/src/drawer_parts.cpp` (the Tour drawer glyph and panel parts).

## Acceptance

- AC01: A render at the sizes used for the RFC-BPR-0120 look is reproduced and the fragments are named (clipped child, overlap with the centre, or a stale paint).
- AC02: The drawer's width never exceeds the space left for it, and no fragment draws outside it.
- AC03: A test fixes the cause at the window sizes that showed it.

## Closed as obsolete, 2026-12-07

The surface the card describes was replaced at bacb26c35 (the Tour is a tab; its chats are in the drawer). Re-rendered natively and offscreen; no fragments at the drawer's right edge. The native run found one different fault, not this card's: at a 280-wide drawer under the macOS style, the tour stop chat suggestion's Accept, Edit and Discard faces are cut by their row (state `tour-stop-chat-suggestion`). The gated offscreen rows pass; that fault needs its own card.
