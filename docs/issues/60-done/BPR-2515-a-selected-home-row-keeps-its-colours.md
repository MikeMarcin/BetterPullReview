---
schema: "implement-rfc.card.v1"
id: "BPR-2515"
title: "A selected Home row keeps its colours"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","origin":"owner, 2026-12-05: \"On the home screen I dont like that we lose all color when we select a PR.\"","revision":"5042a524c","related":["BPR-0783","BPR-1365","BPR-1407","BPR-1718","BPR-1843"],"acceptance":["AC1","AC2","AC3","AC4"],"reservation":"docs/issues/_reservations/BPR-2515--BPR-2515--ac2a5bc7e7cc.json"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "5042a524c", "evidence": {"kind": "command", "detail": "qt_home_list_scale_100/125/200 > test_a_selected_row_keeps_its_colours: in Light, Dark, High Contrast Light and High Contrast Dark, with the row selected and its list holding the keyboard, the reason word's rect holds pixels of the Needs me colour and the facts rect holds the accepted green and the defect red; test_colour_is_only_the_reason_word_and_the_rail: selected, the reason word keeps its colour and nothing else takes colour."}}, {"criterion": "AC2", "outcome": "pass", "revision": "5042a524c", "evidence": {"kind": "command", "detail": "test_a_selected_row_keeps_its_colours: the ground at the row's left is home_selection_ground within 6, apart from Base, Text on it at 4.5:1 and the state colour at 3:1 in every theme; test_the_open_review_is_quiet_and_never_the_selection: the selected open review is that ground and it is not the AlternateBase tint; qt_composed_github_scale_100 and application_home_open_feedback_public_path (and _cli) sample the same ground in the composed window."}}, {"criterion": "AC3", "outcome": "pass", "revision": "5042a524c", "evidence": {"kind": "command", "detail": "test_a_selected_row_keeps_its_colours: with the keyboard, the row's top edge is home_focus_ring within 24 and that ring holds 3:1 on the selection; after clearFocus the row stays selected on the unfocused ground (distinct from the focused one), with no ring and the state colour kept."}}, {"criterion": "AC4", "outcome": "pass", "revision": "5042a524c", "evidence": {"kind": "command", "detail": "ctest qt_home_list_scale_100/125/200, qt_composed_github_scale_100, application_home_open_feedback_public_path, application_home_open_feedback_cli_public_path: 6 of 6 pass; coding-format-check passes (clang-format 22.1.8); _coding-standard/scripts/tidy.py --warnings-as-errors on the four changed units passes; verify_documentation.py reports only the placeholder card id and the base's NEXT_ID rewind, both outside this change."}}]
---

# BPR-2515: A selected Home row keeps its colours

The owner, 2026-12-05: "On the home screen I dont like that we lose all color
when we select a PR."

## Cause

`home_row_delegate::paint` (`src/adapters/qt/src/home_row_delegate.cpp`) let
the platform style draw a selected row's ground, which is the palette's solid
`Highlight`. Nothing in a state colour reads on that, so every ink in the row
switched to `HighlightedText`: the reason word's state colour, the size's
green and red ([[BPR-1407]]), the verdict chip's mark ([[BPR-1718]]), the
Draft and Reviewing outlines ([[BPR-1365]]), the account chip's outline and
login ([[BPR-0783]]), the opening line's failure ink and the quiet second
line. A selected row was one flat colour.

## Change

- The style still draws the row's ground, hover, selection and focus
  natively (`src/adapters/qt/AGENTS.md`: custom delegates keep native
  selection and focus painting). The delegate only hands it a different
  `Highlight` in the option's palette, so its selection is legible under
  the row's own inks.
- A selected row is the palette's `Highlight` over `Base`
  (`home_selection_ground`) at the greatest strength, from full down to 0.2
  in steps of 0.05, on which Text keeps 4.5:1 and the quiet ink and every
  Home state colour keep 3:1 (or what they have on Base, where that is
  less). The profiles' `Highlight` is the code selection colour, made to
  carry text, so it stays nearly whole: Light 0.65 (`#ACCCF0`), Dark 0.95,
  both high-contrast themes 1.0. A saturated system accent (macOS blue)
  becomes a wash near 0.4. Without the keyboard the row keeps 0.6 of that
  strength.
- The keyboard's row carries a 2 px ring inside the row, so the hairline
  stays its own. Its colour is `Highlight`, moved toward Text until it holds
  3:1 against the selection (`home_focus_ring`), so focus still shows where
  the selection colour is the ground itself (both high-contrast themes).
  The macOS style draws no focus rectangle on an item, and the selection is
  now a tint, so the ring is what marks the keyboard's row.
- Every ink is the one the row has at rest: the reason word's state colour,
  the size's green and red, the verdict's accepted or defect mark, neutral
  outlines and chips, the quiet second line. The open review's quiet tint
  ([[BPR-1365]]) is still replaced by the selection, which is not that tint.
- `home_chip_ink_for` keeps its selected branch for the profiles settings
  list, which still uses the style's solid selection.
- frontend-design:frontend-design was loaded before the visual choice.

## Acceptance

- AC1. A selected Home row keeps its reason word's state colour and its
  size's green and red, in Light, Dark and both high-contrast themes.
- AC2. The selected row's ground is the selection colour over Base,
  distinct from Base and from the open review's tint; text reads on it at
  4.5:1 and the state colour at 3:1 in every theme.
- AC3. The keyboard's row carries a ring of the selection colour that holds
  3:1 on the selection; without the keyboard the row stays selected on a
  fainter ground with no ring.
- AC4. The focused Qt courses, format and tidy, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Verification

macOS arm64, dev preset (Debug), offscreen. Implementation revision
`5042a524c`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `qt_home_list_scale_100/125/200` > `test_a_selected_row_keeps_its_colours`: reason word in the Needs me colour, size in green and red, on the selected row in all four themes | pass |
| AC1 | `test_colour_is_only_the_reason_word_and_the_rail` (grey palette): selected, the reason word keeps its colour; no stray colour | pass |
| AC2 | Selected ground equals `home_selection_ground`; Text 4.5:1 and state colour 3:1 on it; distinct from Base and from the open review's AlternateBase tint | pass |
| AC2 | `qt_composed_github_scale_100`, `application_home_open_feedback_public_path`, `application_home_open_feedback_cli_public_path`: the composed window's selected queue and Recently viewed rows are that ground | pass |
| AC3 | Ring at the row's top edge holds 3:1 on the selection; after the list loses the keyboard the row stays selected on the lighter ground with no ring | pass |
| AC4 | `coding-format-check`; `tidy.py --warnings-as-errors` on `home_row_delegate.cpp` and the three changed test units | pass |
| AC4 | `python3 scripts/verify_documentation.py --root .` | only this card's placeholder id and `NEXT_ID` "rewinds historical high water", which the base reports without this card |

Renders (offscreen, not checked in): `home-list-<scale>-selected-<theme>.png`
in the build's `tests/adapters_qt`. Resolved selection strength per theme:
Light 0.65 (`#ACCCF0`), Dark 0.95, both high-contrast themes 1.0.

## Owner step

None. The owner waived attended looks for this round (2026-12-05: "no need
for a freeze just land everything on main"); they judge it in their own build.
