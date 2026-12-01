---
schema: "implement-rfc.card.v1"
id: "BPR-2459"
title: "Zoom In, Zoom Out and Actual Size scale the author's tour document in its tab"
status: "Done"
rfcs: []
depends_on: ["BPR-2444", "BPR-2446", "BPR-2452"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"1c990a8b0","reservation":"docs/issues/_reservations/BPR-2457--BPR-2459--73d29cd3c179.json","origin":"owner, attended review 2026-12-01, rejecting text zoom: \"No author tour document isn't affected\"","related_rfcs":["RFC-BPR-0133"],"related_cards":["BPR-2444","BPR-2446","BPR-2447","BPR-2452"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
acceptance: []
---

# BPR-2459: Zoom In, Zoom Out and Actual Size scale the author's tour document in its tab

## The owner's words

Attended review, 2026-12-01, rejecting [[BPR-2444]]'s text zoom: "No author
tour document isn't affected".

## What was there

[[BPR-2444]] made the chats, the comment cards and a report's page reading
surfaces and listed "the tour's route and stop editor" among what keeps the
interface's size. RFC-BPR-0133 then moved the author's tour into a main-pane
tab ("Tour of #N"), a document as a report is, and recorded "Text zoom scales
the tour's chats (the drawer's) and not the tab's own document". With the tab
in front, ⌘= stepped Diff zoom and nothing in the tab moved; with the
keyboard in the tab, the same.

## Change

- Qt `text_zoom`: `end_text_zoom_root` ends a part's being a reading surface
  (its fonts return to the interface's size and a zoom no longer reaches it);
  `make_text_zoom_root` may make it one again and then takes the window's
  zoom at once, with one follower.
- `review_tour_editor::set_mode`: the document (the tour's tab) is a reading
  surface; the route (the drawer's follower) is the drawer's chrome and is
  not. The document's column widens with the zoom, as a report's does;
  explanations, proposed parts and a stop's lines take the code font through
  the zoom from Code size, as in comments and reports.
- `workbench_window`: the tour's tab is text for the zoom commands, from the
  keyboard (`zoom_place_of`) and as the page in front (`zoom_target`); the
  text pill shows over the tab, and the commands' tooltips say they scale
  "the tour and conversations" while the tab is what they scale
  (`text_zoom_scales_the_tour`).
- The stop's number ring and the words beside it grow with the text
  (`ring_size_of`, `text_left_of`; the cards' margins follow each zoom).
- `keep_native_buttons_at_interface_size`: in the tour's tab a native push
  button (Publish…, Apply all, Add to tour, Cancel, Accept, Add stop) keeps
  the interface's size and the platform's bezel. Zoomed, macOS drew it as a
  square bezel standing cut against its card's edge. A `quiet_push_button`
  (Draft Tour) paints its own face and zooms with the text. A part kept at
  the interface's size while a zoom is under way is no longer rescaled.
- Docs: `docs/ux/appearance-and-accessibility.md` "Text zoom",
  `src/adapters/qt/AGENTS.md`.

## Acceptance

- AC1. With the keyboard in the tour's tab, ⌘=, ⌘− and ⌘0 step Text zoom and
  leave the comparison's code at its size; with the tab in front and the
  keyboard nowhere, the same.
- AC2. The tab's title, state, stops and their number rings, explanations,
  the stop's fields and the agent's proposed parts follow every step;
  Actual Size returns them. Native push buttons keep the interface's size
  and look at every zoom; the commands' tooltips name the tour.
- AC3. The drawer's route (the follower) keeps the interface's size at any
  text zoom, and the editor returns to it when the tab closes.
- AC4. The tour's tab fits at 200% in the composed course, with nothing left
  at the interface's size inside it.
- AC5. The format check passes on the changed C++ files and clang-tidy
  reports nothing on a changed line.

## Verification

macOS arm64, dev preset (Debug), Fixture agent only.

| Criterion | Check | Result |
|---|---|---|
| Reproduced | Main's source: `zoom_target` counted only a report or Discuss as a text page and the tour editor was no reading surface, so ⌘= in or before the tour's tab stepped Diff zoom and nothing in the tab moved | as the owner saw |
| AC1 | `qt_workbench_window_scale_100` > `test_zoom_keys_follow_the_keyboard_to_the_text`: the keyboard in the tab's route: text, the tooltip's text words, ⌘= steps Text zoom and not Diff zoom; the tab in front with the keyboard nowhere: text; the comparison's code font unchanged | pass |
| AC2 | Same case: at 200% the tab's title and a stop's explanation are at twice their size and the text pill shows over the tab; `qt_text_zoom` > `test_the_tour_tab_reads_at_the_zoom` (title and head card at 200% and 150%) | pass |
| AC3 | `qt_text_zoom` > `test_a_part_stops_and_starts_being_a_surface` (`end_text_zoom_root`: back to the interface's size, inherits again, no zoom or show reaches it; made a surface again: the zoom in effect, one follower) and `test_the_tour_tab_reads_at_the_zoom` (route: no surface, interface size); the window case: closing the tab returns the route to the interface's size | pass |
| AC4 | `application_composed_drawer_fit_scale_100`, `_scale_200`, `_cocoa`: new states `tour-tab-proposal-text-200` (tab in front, keyboard nowhere, the title checked at twice its size), `tour-tab-text-200` (keyboard in the route) and `tour-tab-stop-editing-text-200` (Cancel and Accept checked to hold their words), each judged as a page (no sideways range, nothing cut, nothing left under 70% of the zoomed size) | pass |
| AC4 | Found in the Cocoa render before the fix: Cancel under a written stop cut to "Cance" at 200% (its width was set once, at the interface's size); now taken again after each font change (`even_stop_foot`) | fixed |
| AC2 | Coordinator's review of the first 200% renders: stop-number circles kept their size under a larger digit; "Add to tour" took macOS's square bezel and stood cut against its card's edge; the tooltips still said "conversations and reports". `qt_text_zoom` (every native push button in the tab, and one made after the zoom, at the interface's size), `qt_workbench_window_scale_100` (keyboard in the tab: "Show the tour and conversations larger: 110%."; tab in front at 200%: "The tour and conversations are as large as they go: 200%."), and the composed course (the open stop's ring 48 px at 200%) | fixed |
| AC5 | `_coding-standard/scripts/format.py` (clang-format 22) on every changed C++ file; `_coding-standard/scripts/tidy.py` on `text_zoom.cpp`, `review_tour_editor.cpp`, `workbench_window_home_landing.cpp`, `text_zoom_tests.cpp`, `workbench_window_tests.cpp`, `composed_drawer_fit_public_path.cpp` | pass (one pre-existing naming warning on an unchanged line of `workbench_window_tests.cpp`, 10986) |

Renders (Cocoa, `BPR_NATIVE_LOOK=1`, light, the display's 200%): the three
new states, in the coordinator's scratch `tour-zoom-renders/` folder.

## Limits

- Native push buttons in the tour's tab do not grow with the text (their
  words are the interface's size at 200%).
- The run transcript of the tour's agent opens in its own window and keeps
  the interface's size.
- The documentation gate was not run in this worktree (its board model lives in the main checkout).
- RFC-BPR-0133's amendment on Text zoom is corrected to say the tab's
  document scales.
