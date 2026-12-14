---
schema: "implement-rfc.card.v1"
id: "BPR-2599"
title: "Wide font: Home row chip, submission editor rows and drawer parts keep their words"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2599--BPR-2600--b61d28453be9.json","origin":"BPR-2546..2549 implementer report, 2026-12-09"}
acceptance: [{"criterion": "qt_home_list_scale_*, qt_review_submission_editor_scale_*, qt_drawer_parts_scale_* and qt_drawer_surfaces_fit_scale_* pass with BPR_TEST_FONT_STRETCH=125 and without it", "outcome": "pass", "revision": "124e39558", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10, on 124e39558 with the BPR-2599 floor change (owner's choice A): ctest --preset dev -R '^(qt_home_list_scale_|qt_review_submission_editor_scale_|qt_drawer_parts_scale_|qt_drawer_surfaces_fit_scale_)' -j 4: 12/12 pass unstretched and 12/12 pass with BPR_TEST_FONT_STRETCH=125. The review drawer's 280 floor and the tour editor's 280 minimum grow with the window's font (font_widened_width); at the platform font both stay 280. Also passing: qt_workbench_window_scale_{100,125,200} and their _wide rows, qt_composed_inline_drawer_scale_*, qt_thread_moves_scale_*, qt_drawer_tabs_scale_*, qt_chat_expansion_scale_*, qt_agent_turn_fix, qt_workbench_tour_way_out, qt_tour_side_chat_width_scale_*, architecture_boundaries, command_correctness_registry_contract, test_waits_contract; the full ^qt_ set (318 rows) passed but for six rows whose larger-font or text-zoom checks were then fixed and rerun above."}}]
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

## Owner's choice, 2026-12-10: A, the floor grows with the font

Attended session `2d1c5af48444aeb7841f14035f14d7a3`: the review drawer's
minimum width grows with the font, as the Status drawer's already does.

- `font_widened_width` (`bpr/qt/workbench_drawer.hpp`) widens a width
  budgeted to the platform's font by as much as the window's font sets a
  sample line wider than `QFontDatabase::systemFont(GeneralFont)`; it never
  narrows. At the platform font it is the width itself, so nothing changes
  there. A pane's text zoom is not counted: it rewraps reading text and
  moves no floor (`qt_thread_moves_scale_*` caught the tour's column moving
  when it was).
- `workbench_drawer_panel`'s expanded floor (the conversations drawer's 280)
  is that width, up to the drawer's maximum, and is set again on a font
  change.
- `review_tour_editor::minimumSizeHint` (280, budgeted to the drawer) grows
  the same way, so the tour's tab in the centre keeps Conversation, View
  source and Copy source whole in the 1105 px narrowest window.
- `qt_drawer_surfaces_fit_scale_*` expect a drawer asked for 280, 300 or 340
  to be at its floor when the floor is wider, and that the floor grows with
  the larger-font pass. `qt_workbench_window_scale_*_wide` publish 300 or
  375 or the floor, whichever is wider, and widen two 1280 px windows with
  the font as the other checks already did (`tests/workbench_case_inventory.json`
  resealed); `qt_composed_inline_drawer_scale_*`'s larger-text pass expects
  the floor.
