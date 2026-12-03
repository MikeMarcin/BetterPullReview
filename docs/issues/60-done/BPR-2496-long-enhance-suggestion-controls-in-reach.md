---
schema: "implement-rfc.card.v1"
id: "BPR-2496"
title: "A long Enhance suggestion pushes Use suggestion and Discard off the drawer, and the drawer cannot scroll to them"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-03: drafting a comment, Enhance's long suggestion pushed its controls off the bottom of the window and the drawer could not be scrolled to reach them","related_cards":["BPR-2051","BPR-2158","BPR-2273","BPR-1740"],"related_rfcs":[],"revision":"b219e0b55","id_reservation":"docs/issues/_reservations/BPR-2496--BPR-2496--bb95cbed732c.json","acceptance":["AC1","AC2","AC3","AC4"]}
acceptance: []
---

# BPR-2496: A long Enhance suggestion pushes its controls out of reach

## Observed

The owner, 2026-12-03: "while drafting a comment, clicking Enhance produces
a suggestion; when the suggestion is long, the suggestion's controls are
pushed off the bottom of the window, and the drawer cannot be scrolled to
reach them."

## Cause

Two faults together.

- **The suggestion had no height bound.** `enhance_suggestion`
  (`src/adapters/qt/src/enhance_control.cpp`) showed the suggested text in a
  word-wrapped `QLabel` laid straight into the panel. The comment field
  above it stops growing at about 60% of the drawer and scrolls
  ([[BPR-2273]]). The suggestion grew with every line, and Use suggestion and
  Discard sat under all of it.
- **The drawer held the composer at its top.** In
  `conversation_cards_view::place_cards`, the composer being written is
  placed at `max(its line, scroll + note_margin)` ([[BPR-2158]]: a composer
  whose line is above the drawer's top stays whole in view). The pin follows
  the drawer's own scroll, and while the code can scroll the wheel moves the
  code, not the drawer ([[BPR-1290]]). A composer taller than the drawer
  stayed with its head at the top, and nothing could bring its foot into
  view.

## Change

- `enhance_suggestion` puts the suggested text in a frameless scroller
  (`enhanceTextScroll`). It is as tall as the text at its width, up to
  `set_text_maximum` (at least three lines), and scrolls past that. The open
  card sets the maximum to half the field's share: about 30% of the drawer,
  following the drawer's height. Use suggestion and Discard sit right under
  it.
- A wheel over the text scrolls it first; at its end the drawer takes the
  wheel, as at the comment field (`open_thread_card::scroll_field`). A
  trackpad gesture follows the [[BPR-2279]] latch, as any nested scroller.
  In the text, Up, Down, Page Up and Page Down scroll it, and the drawer's
  thread arrows leave it alone (`is_reading`).
- `conversation_cards_view` keeps a `DraftReach`: how far a held composer
  taller than the drawer has moved up. While the composer is held under its
  line, a wheel down moves it up until its foot is at the drawer's foot,
  and then the code takes the wheel again with the foot still in view. A
  wheel up brings its head back before the code moves. Tab reaching a
  control below the drawer's foot uses the same path (`reveal_focus` →
  `move_notes` → `wheelEvent`). The reach resets when the composer hangs at
  its line again or another card opens.
- No new styling: the panel keeps its wash and accent edge, and the text
  keeps its accessible name ("Suggested text") and keyboard selection.
  frontend-design:frontend-design was loaded before the layout change.

## Acceptance

- AC1. A long suggestion stands no taller than its share of the drawer,
  scrolls inside it, and keeps Use suggestion and Discard right under it.
- AC2. In a small drawer, with the composer's line above the drawer's top,
  the wheel over the drawer brings Use suggestion and Discard into view, and
  back up brings the composer's head back before the code moves.
- AC3. Tab to Use suggestion brings it into view; Use writes the suggestion.
- AC4. `qt_enhance_control`, `qt_conversation_cards_view`, format and tidy
  on the changed files, and `python3 scripts/verify_documentation.py --root .`
  pass.

## Verification

macOS arm64, dev preset (Debug), offscreen. Implementation revision `b219e0b55`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `qt_enhance_control` > `test_a_long_suggestion_scrolls_inside_its_panel`: text no taller than its maximum (at least three lines), scroll range > 0, Use and Discard under it and in view; wheel and Page Down/Down move it; at its end the wheel is the drawer's; a short suggestion shows whole | pass |
| AC1, AC2, AC3 | `qt_conversation_cards_view` > `test_a_long_enhance_suggestion_keeps_its_controls_in_reach`: 340x380 drawer, 14-line draft, 40-sentence suggestion. Text 114 of 114 px; controls arrive below the composer's foot (negative control); the wheel brings them into view before the code has moved 1,000 px; they stay in view until the code takes the wheel again; back up restores the composer's head with the code unmoved; Tab to Use brings it into view; Use writes the suggestion | pass |
| Test catches the bug | Same test with `reach_into_draft` disabled: fails, controls only reached after the code moved 4,118 px (its end) | fail as expected |
| Neighbours | `qt_github_conversation_panel`, `qt_drawer_surfaces_fit_scale_100` | pass |
| Format and tidy | `_coding-standard/scripts/format.py` (clang-format 22.1.8) and `tidy.py` on the five changed units | pass |
| Not run | `qt_composed_github_scale_100`, `qt_composed_inline_drawer_scale_100`, `application_review_tour_composition_public_path`: the composition build hit "No space left on device" on the shared Mac | pending |
| Docs gate | `verify_documentation.py` on the lane's base fails on `NEXT_ID` BPR-2467 versus main's high water BPR-2496, before this change; run it on main after the merge | pending |

Offscreen renders: `--render-enhance-reach DIR` writes
`enhance-suggestion-arrived.png` and `enhance-suggestion-reached.png`.

## Owner step

An attended look is optional (see the report). In a narrow, short window,
draft a comment on a line, press Enhance with an agent, scroll the code so
the line goes above the drawer's top, and confirm Use suggestion and
Discard can be reached by scrolling the drawer and by Tab.
