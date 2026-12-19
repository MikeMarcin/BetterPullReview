---
schema: "implement-rfc.card.v1"
id: "BPR-2697"
title: "The Feedback Implement course and its answered look fail on Windows: the answer box is never scrolled to"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["windows"]
metadata: {"kind":"defect","found_by":"BPR-2695 Owed: Windows station, Release at 67881ddf0, direct runs","related_cards":["BPR-2695","BPR-2683","BPR-2688"],"related_rfcs":["RFC-BPR-0136"]}
acceptance: [{"criterion":"AC1: the cause is named from a measurement on Windows","outcome":"pass","revision":"cd6ee6208","evidence":{"kind":"command","detail":"Windows station, Release at origin/main 93bab3111 plus diagnostic prints, Interactive Limited session 1, QT_QPA_PLATFORM=offscreen as the rows configure it. Course and answered look both: thread:T3 box at 511 (height 22) in a 558-pixel viewport, bar 0 of 945 before and after ensureWidgetVisible(box, 0, 80), after setFocus and after settle; window 860, dpr 1, font Sans Serif 9 pt; text typed and focus correct. ensureWidgetVisible returns without scrolling when the widget is already in view."}},{"criterion":"AC2: application_feedback_implement_desktop_public_path and application_feedback_implement_look_answered pass on Windows Release and Debug, repeatedly","outcome":"pass","revision":"cd6ee6208","evidence":{"kind":"command","detail":"Same station and session, tree 679669f5e (cd6ee6208's tree, tested as WIP 344e8301f). ctest -C Release and -C Debug -R the four Implement rows, three runs each: 24 of 24 passed. Release course 13.86/14.03/14.44 s, answered 6.38/6.41/4.51 s; Debug course 59.38/58.58/60.60 s, answered 22.12/22.11/22.54 s. answer and undecided passed in every run."}},{"criterion":"AC3: the four Implement rows still pass on macOS","outcome":"pass","revision":"cd6ee6208","evidence":{"kind":"command","detail":"macOS dev preset, tree 679669f5e: ctest -R the four Implement rows, three runs, 12 of 12 passed. coding-format-check passed (clang-format 22.1.8)."}}]
---

# BPR-2697: the Implement course's answer box is never scrolled to on Windows

## What is wrong

[[BPR-2695]] measured `application_feedback_implement_desktop_public_path`
and `application_feedback_implement_look_answered` failing natively on
Windows with `FAILED: the answer is typed in a box the page was scrolled to:
thread:T3`. Both pass on macOS.

## Cause

The course, not the product. Before typing each answer the course called
`QScrollArea::ensureWidgetVisible(box, 0, 80)` and then required the page to
be scrolled, so that its later check, that Return leaves the page where it
was, could tell a kept place from a jump to the top. `ensureWidgetVisible`
returns without scrolling when the widget is already in view; its margin
applies only when it has to scroll.

The rows run offscreen. On Windows the offscreen default font is Sans Serif
9 pt, so the cards are shorter than on macOS. The `thread:T3` box stood at
511 to 533 in a 558-pixel viewport on the unscrolled page, already in view,
and the bar stayed at 0 of 945. On macOS the box is below the fold and the
call scrolls. The text and the keyboard were right on both.

## Fix

`tests/end_to_end/feedback_implement_desktop_public_path.cpp` scrolls through
`scroll_to`: `ensureWidgetVisible` as before, and a box that is in view on the
unscrolled page goes up to the margin below the top. The macOS course scrolls
exactly as before. The `answer` look uses it too: it passes now, but a taller
`BPR_FEEDBACK_LOOK_HEIGHT` window would show its box unscrolled.

## Evidence

See the acceptance entries. The network isolation pins from [[BPR-2695]] are
unchanged: they record the contained refusal, which does not depend on this.
