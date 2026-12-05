---
schema: "implement-rfc.card.v1"
id: "BPR-2506"
title: "Author's Tour tab with no tour shows its invitation whole: a drawer tab's wrapped sentence is as tall as its words at every width and scale"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2506--BPR-2506--24a189a2b4a0.json","kind":"defect","found_by":"owner, 2026-12-04: photo of Author's Tour tab with no tour (macOS dark, high DPI). The invitation's first line was cut in half under the tab bar and its last line showed only its top half: three lines in two lines' height, with room to spare below Prepare review tour.","look":"waived by the owner for small fixes","related_cards":["BPR-2448","BPR-1595"],"related_rfcs":["RFC-BPR-0133","RFC-BPR-0085"],"acceptance":["AC1","AC2","AC3","AC4"]}
acceptance: []
---

# BPR-2506: A drawer tab's wrapped sentence is as tall as its words

## Why

The owner's photo, Author mode, Tour tab, no tour yet: "A tour walks
reviewers through this pull request, stop by stop. Nothing in it is published
until you publish it." was clipped. Its label had about two lines' height for
three lines of words. QLabel centres its words vertically in a box that is
too short, so the first line was cut under the tab bar and the last line lost
its lower half.

## Cause

`QLabel::setWordWrap(true)` turns on the label's height for width by setting
that flag in its size policy. The invitation
(`workbench_window_central_surface.cpp`, [[BPR-2448]]) then set
`setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred)`. That builds a
new policy without the flag, so the label no longer had a height for width.
Its layout gave it the height of its size hint, which is measured at a width
Qt picks rather than the drawer's. The label only gets the flag back when it
relays out its text (a new text, a font change, new margins), and nothing
does that for the invitation. In the owner's native font that was two lines
for three.

The same order (word wrap, then a fresh `Ignored` policy) had the same
effect in the Compose review sheet's `wholeReviewPurpose` and
`wholeReviewRevealHint`.

On the macOS style alone, the Workflow tab's "What is sent" form
(`local_draft_publication_area.cpp`) had the same symptom for a different
reason. A `QFormLayout` there defaults to `FieldsStayAtSizeHint`, so each
wrapped value (From, Into, Version, Title, Kept here) got a height for the
wrong width: one line for two or three. Fusion and offscreen use
`AllNonFixedFieldsGrow`, which is why the registered course never saw it.

The Agent tab's empty state does not share either cause. Its sentence
(`workbenchNotesPurpose`) is hidden, and the Agent tab's labels keep their
height for width.

## Change

- The invitation's label keeps its height for width: an `Ignored`/`Preferred`
  policy with `setHeightForWidth(true)`, and top alignment, so a box taller
  than the words keeps them under the tab bar. Its layout keeps the
  12/14/12/12 margins.
- `review_submission_editor.cpp`: `wrapped_line_policy()` gives
  `wholeReviewPurpose` and `wholeReviewRevealHint` the same policy.
- `local_draft_publication_area.cpp`: the "What is sent" form is
  `AllNonFixedFieldsGrow` on every style.

## Acceptance

- **AC1:** `qt_drawer_surfaces_fit_scale_100/125/200`'s `clipped` check
  refuses a visible, word-wrapped text label with no maximum height that is
  shorter than `heightForWidth(width())`, or whose height does not follow its
  width. `test_the_checks_catch_clipping` holds a negative control for it
  (two lines' height for four lines of words) and a whole control. The check
  runs on every drawer surface that course visits.
- **AC2:** `test_the_author_opening_sentences_are_whole`: Author mode, a pull
  request with no tour, in every theme, at drawer widths of 280 (the
  narrowest), 340 and 760. On the Tour tab the invitation is shown, follows
  its width, is at least as tall as its words, starts below the tab bar and
  ends above Prepare review tour. On the Workflow, Tour and Agent tabs, every
  visible wrapped sentence passes the same height and tab-bar checks, and
  each tab shows at least one. Each tab is also whole and never pans
  sideways.
- **AC3:** Before the change, the course failed on the invitation at every
  width and theme ("its height does not follow its width") and on
  `wholeReviewPurpose` and `wholeReviewRevealHint`. After it, the course
  passes at 100%, 125% and 200%.
- **AC4:** Under the native look (`QT_QPA_PLATFORM=cocoa BPR_NATIVE_LOOK=1
  BPR_NATIVE_LOOK_SCHEME=dark`), the same course has no wrapped label shorter
  than its words. Before the form change it refused the Workflow tab's "What
  is sent" values. The render `author-tour-invitation-dark-280` shows the
  three lines whole under the tabs. One failure under the native look
  predates this card and is outside it: the local draft's
  `localDraftWorkflowPublisherExternal` radio button is 196 pixels wide and
  needs 198 at 280.
