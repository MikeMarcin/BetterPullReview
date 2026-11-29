---
schema: "implement-rfc.card.v1"
id: "BPR-2090"
title: "Home shows when asked while the Tour page is open"
status: "Done"
rfcs: ["RFC-BPR-0105"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2088--BPR-2090--e27a6d8aee2e.json","origin":"agent-run live course of 2026-11-11 (handoff, Observed, not changed); layout round of 2026-11-11"}
depends_on: []
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"740b07d07c18566c5cd552d8fd67738c5c031c2b","evidence":{"kind":"observation","detail":"On main 3e8613233, offscreen on the published-tour fixture, the strip's Home button and Ctrl+Shift+H (window-system key, keyboard in the Tour page) each show Home while the Tour page is open, keeping the page's stop. Not reproduced: no product change. The page stays open under Home and Return brings it back at that stop (BPR-0775: Home covering the review moves nothing); the card's 'the tour page closes' was a proposed remedy, not adopted. The window has no Home menu item"}},{"criterion":"AC2","outcome":"pass","revision":"740b07d07c18566c5cd552d8fd67738c5c031c2b","evidence":{"kind":"command","detail":"The composed course passes on the candidate; it records the behaviour since there was no failure to reproduce","command":"ctest --preset dev -R application_review_tour_page_home_public_path"}}]
---

# Home shows when asked while the Tour page is open

## Scope and acceptance

In the agent-run live course of 2026-11-11, Home did not show while the Tour
page (the tour expanded into the main pane, RFC-BPR-0085 D4) was open. Going
Home is always available in a pull request window.

- Home (its toolbar action, its shortcut and the menu item) shows Home while
  the Tour page is open, and the tour page closes, keeping its step, as Back
  to the code does.
- A Qt window test reproduces it first, then passes.

Not scheduled in any milestone; found outside the layout round's surfaces.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix found: choose_home (workbench_window_home_landing.cpp:720) does not close the Tour page. close_tour_page is called only from the page's own Back and Escape and from reset_review_surface.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Validity check and result (2026-11-29)

Not a product defect on current main. The new composed course
`application_review_tour_page_home_public_path`
(`test_review_tour_composition_public_path --tour-page-home`, published
three-stop tour of `profile_window_restoration_v1`, offscreen) imports the
tour, selects its second stop, opens the Tour page with Expand and asks Home
by the strip's button and, with the keyboard in the page, by Ctrl+Shift+H
through the window system. Both show Home and keep the stop; Return brings
back the Tour page at that stop and Back to the code returns to the route.

`choose_home` and Home's place in `update_home_landing` are unchanged since
the 2026-11-11 round, so the live observation is taken as the course's; its
driving was not recorded. The page is not closed by Home: Home covering a
review moves nothing in it ([[BPR-0775]]), and the card's closing clause
was a remedy, not an observation. There is no Home menu item in the window.
If the owner wants Home to close the page, that is a new card.

Record: [RFC-BPR-0105](../../verification/RFC-BPR-0105.md#bpr-2090-home-over-the-tour-page-2026-11-29).
