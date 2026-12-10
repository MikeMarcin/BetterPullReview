---
schema: "implement-rfc.card.v1"
id: "BPR-2599"
title: "Wide font: Home row chip, submission editor rows and drawer parts keep their words"
status: "Parked"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
parked_on: "human-review"
metadata: {"reservation":"docs/issues/_reservations/BPR-2599--BPR-2600--b61d28453be9.json","origin":"BPR-2546..2549 implementer report, 2026-12-09"}
acceptance: [{"criterion":"qt_home_list_scale_*, qt_review_submission_editor_scale_*, qt_drawer_parts_scale_* and qt_drawer_surfaces_fit_scale_* pass with BPR_TEST_FONT_STRETCH=125 and without it","outcome":"pending","revision":"01fa7af60","evidence":{"kind":"command","detail":"macOS dev tree, 2026-12-09, ctest --preset dev -R '^(qt_home_list_scale_|qt_review_submission_editor_scale_|qt_drawer_parts_scale_|qt_drawer_surfaces_fit_scale_)': unstretched 12/12 pass; with BPR_TEST_FONT_STRETCH=125 the home list, submission editor and drawer parts rows 9/9 pass, and qt_drawer_surfaces_fit_scale_{100,125,200} fail with 164 clipped surface states each (the Agent tab no longer pans at 280; the rest are listed under Resolution). Pending the owner's decision on the review drawer's 280 px floor at a wide font."}}]
---

# BPR-2599: Wide font: Home row chip, submission editor rows and drawer parts

Still failing with the font stretched after BPR-2546..2549: the Home row's chip
at 360 px; a selected submission-editor row draws no words before its chevron;
the drawer's 375 px tab row, 260 px drag limit and restored rail width; the
Agent tab pans sideways at 280 px; the Repositories drawer heading clips at the
1105 px review-bar floor.

## Resolution so far (2026-12-09)

One product defect fixed: the Agent tab's pending list put "Waiting", its
count and Pause or Resume queue in one box row, 261 px at 125% stretch, so
the tab panned sideways in a 280 px drawer. The head is a
`detail::name_controls_row` with its controls whole and at the trailing edge
(`set_controls_trailing`, new): beside the title while both fit, under it at
the right otherwise. At the platform font every render is pixel-identical to
before.

Checks that assumed macOS text, changed in the test, not the product:

- Home, "the chip leaves the reason word and the facts their own place (360
  wide)": a chip with a line of its own runs under the figures' column
  between the size line and the history line, touching neither. The check
  held the union of the two lines; it now holds each.
- Submission editor, "a selected row draws no words before its chevron": a
  row's words are cut at the chevron however long they are, so a wide
  font's words reach the sampled strip. The check now counts only ink the
  selection adds where the unselected row draws nothing; at the platform
  font the strip is empty, so the check is what it was.
- Drawer parts: the header's 375 px now widens with the font
  (`tests::stretched_width`, in `tests/support/test_font_stretch.hpp`, the
  same ratio as BPR-2546's `font_width`). The Status fixture's one-line
  label could not wrap, and the drawer's floor rightly grows past 260 for
  content that cannot (`overview_status_drawer::floor_width`: "a larger
  system font never clips a control");
  the fixture's label now wraps, as Status's content does.

## Still failing: the review drawer at 280 px with a wide font

With the Agent tab fixed, the stretched `qt_drawer_surfaces_fit_scale_*`
rows reach their collected audit, which the first failure had hidden. At
280 px (300 and 340 for the pinned-revision card), every theme:

- The author's tabs (Workflow, Tour, Agent) need 297 px in a 280 px header.
- The tour stop's foot (Previous, Next, Accept) cuts Accept (70 of 83 px).
- The Agent tab's pinned-revision card cuts its choice ("Continue at
  9696969", 107 of 208 px at 280).
- The Agent tab's stopped card pans 58 px (the code block's Wrap and Copy,
  the answered time, "Include my own arguments").
- The Agent tab's answered turns pan 16 px (Show prompt, the report's
  verdict, tally and "Report, 4 sections"), 112 px at the larger font.
- The local draft's Workflow page pans 56 px (the headline aside, "Ask
  Writer agent…", Required, Open tour, the publisher choices).
- At the 1105 px narrowest window, the tour's tab cuts Conversation, View
  source and Copy source. This is the 1105 px failure the card's opening
  names; no Repositories heading check fails in these rows.

Each is a row budgeted to macOS text at the drawer's 280 px floor. Before
fixing them one by one, the owner chooses: does the review drawer's floor
grow with the font (as the Status drawer's already does, and as BPR-2549's
centre minimum does), or does every drawer surface wrap to fit 280 at any
font? The answer decides whether this is one floor change or seven layout
changes, each with its own look.
