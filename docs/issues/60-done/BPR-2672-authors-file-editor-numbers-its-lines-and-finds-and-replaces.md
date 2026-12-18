---
schema: "implement-rfc.card.v1"
id: "BPR-2672"
title: "Author's file editor has no line numbers and no find or find and replace"
status: "Done"
rfcs: ["RFC-BPR-0113"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2672--BPR-2672--00e8a84d4242.json","found_by":"owner, 2026-12-18: \"In Author mode, edit file on disk doesn't have line numbers. Doesn't have find and replace or just find in file.\"","related_cards":["BPR-2063","BPR-2643","BPR-1422"],"frontend_design":"frontend-design:frontend-design was loaded before the gutter, the Find bar's replace row and its chevron were designed"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_edit_find_scale_(100|125|200)$'", "detail": "All three pass (the_gutter_numbers_every_line, the_gutter_follows_the_theme). Through the window that composes the Edit view: suggestionEditorLineNumbers stands immediately left of the text and is as tall as it; its width is the code font's widest digit times the digits of the last line's number plus 12; it is on code_gutter_background with numbers in code_line_number_text, light and dark; each of the first twelve rows has its number inside its own row, right-aligned at the panes' padding, level with its text, with as many digits as its number; scrolled, the first row is numbered with two digits; the comparison's added line has its bar in the lane and an unchanged line none; a hundred lines widen it to three digits and the text begins where it ends; a tenth line typed widens it and undo narrows it; nothing is numbered below the last line."}}, {"criterion": "AC2", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_edit_find_scale_(100|125|200)$'", "detail": "All three pass (find_counts_marks_and_steps). The Find key, delivered as the platform delivers it with the keyboard in the editor, opens the file's bar and not the pane's, with the keyboard in the query and nothing typed into the file; the bar floats at the text's top right corner; count reads 1 of 61 with every match marked and each visible one washed and ringed; the Next and Previous keys, the menu items, Return and Shift+Return step; Previous from the first wraps to the last and Next back, and the bar says wrapped; the match in front is in view and clear of the bar; Match Case leaves 59 and Whole Word 6; a query with no match says No results; a match typed into the file is counted and undone is gone; Escape from the query and from the text closes it, takes every mark off and leaves the keyboard in the file on the match; the Next key with the bar closed goes on with the query kept; a selected word seeds the query."}}, {"criterion": "AC3", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_edit_find_scale_(100|125|200)|core_suggestion_text_editing)$'", "detail": "All pass (replace_goes_through_the_editors_undo; replaces_ranges_in_one_step). The chevron and the Find and Replace key (Ctrl+Alt+F on macOS, which is Option-Command-F; Ctrl+H elsewhere) show the replacement under the query with Replace and Replace All in their own words; Tab goes from the query to the replacement and types no tab into the file; Replace changes only the match in front and the next comes in front; Return in the replacement does the same; each Replace is one undo step and two undos restore the file byte for byte with nothing else on the stack; Replace All changes all 52 and the bar reads Replaced 52 matches; the Undo key in the file takes them all back in one step and Redo replaces again; an empty replacement deletes each match."}}, {"criterion": "AC4", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_edit_find_scale_(100|125|200)|qt_workbench_window_scale_100|qt_keyboard_shortcuts_scale_(100|125|200)|application_profile_empty_desktop_native_menu_bar)$'", "detail": "All pass. the_find_key_goes_to_the_page_in_front: with two panes picked the Edit view's Find closes with its view, Find and Replace is disabled with a tooltip naming the Edit view, and neither key reaches the file's Find; the same in Review; back in the Edit view both are enabled and Find opens again; with the keyboard elsewhere in the window the key still finds in the file. the_bar_fits_a_narrow_editor: every control inside the bar and drawn whole at 1280, 1000 and the window's least width. The catalogue's check (qt_workbench_window) finds sourceReplaceAction and desktopSourceReplaceAction bound to the catalogue's key."}}, {"criterion": "AC5", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_text_find|core_suggestion_text_editing|core_discuss_layout)$' && ctest --preset core-only -R '^(core_text_find|core_suggestion_text_editing|core_discuss_layout)$'", "detail": "All pass in both presets. core_text_find: matches whatever their case, Match Case, Whole Word, an empty and an over-long query, the first match from a byte and its wrap, steps from the match in front and from a caret put elsewhere with both wraps, the replace plans, the words, and a replace as one undo step. core_suggestion_text_editing (replaces_ranges_in_one_step): several ranges, the caret before, inside and after a range, undo and redo as one step, a line break taking the line's ending, an empty replacement, ranges out of order, overlapping, past the end and splitting a CRLF refused, the size bound, and fixed text refused. core_discuss_layout (test_find_key): the editor owns Find after the report and before the pane."}}, {"criterion": "AC6", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_source_find|application_source_find_scale_1_25|application_source_find_scale_2_0|application_source_pr_find|application_feedback_evaluation_desktop_public_path|application_discuss_one_page_public_path_scale_100|application_local_draft_author_desktop_public_path|qt_drawer_surfaces_fit_scale_100|qt_source_find_event_turns|qt_source_search_panel_scale_(1|2)|qt_suggestion_editor_(1_0|2_0)|qt_local_draft_window|application_review_round_trip_composition_contract|test_waits_contract|test_network_isolation_manifest)$'", "detail": "All pass at adf713dd3, the product commit (500862685 changes the new course alone). The pane's Find, the report's, Discuss's, the author desktop course and the suggestion editor's own are as they were; a first run failed application_source_find because the replace chevron was a hidden control of every bar, and the chevron is now made only for a bar that replaces. The composition contract passes with the app source pin resealed for the tests-on look argument. The architecture gate reports 0 violations, run with the pinned cpp-architecture-rules engine as the main checkout deploys it (this worktree has no MASK deployment, so ctest's architecture_boundaries cannot start here). coding-format-check passes with clang-format 22.1.8 and clang-tidy passes on the changed translation units."}}, {"criterion": "AC7", "outcome": "pass", "revision": "500862685", "evidence": {"kind": "command", "command": "PYTHONPATH=/Users/jaeger/Documents/GitHub/BetterPullReview/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Prints DOCUMENTATION_OK. RFC-BPR-0113 has the owner amendment of 2026-12-18 and its verification record the built behaviour; the workbench specification's key table has Find in the Edit view, its Next and Previous, Find and Replace and the bar's keys; the product contract and the Qt adapter's guide say what is built."}}]
---

# BPR-2672: Author's file editor numbers its lines and finds and replaces

## What is wrong

The owner, 2026-12-18:

> In Author mode, edit file on disk doesn't have line numbers. Doesn't have
> find and replace or just find in file.

Author's Edit view (RFC-BPR-0113) shows the worktree's file in the code
editor (`suggestion_editor`). The editor could carry a gutter, and the diff's
head pane gave it one, but the Edit view never did: it had no line numbers,
and the comparison's marks the Edit view computed for it (added, changed,
removed, dashed until saved) had no gutter to be painted in. Command-F was
the source pane's Find, which the Edit view covers, so it did nothing a
person could see; nothing replaced.

## Change

- **Line numbers.** The Edit view's editor has a gutter that numbers every
  line, measured and drawn as a review pane's is: the theme's code font,
  the widest digit times the digits of the last line's number plus the
  panes' padding, right-aligned, on `code_gutter_background` in
  `code_line_number_text`. It widens when the file gains a digit, by a
  presentation or by typing, and follows the text's scroll. The comparison's
  marks keep their lane at its trailing edge, and are now painted.
  `suggestion_editor::set_line_numbers` owns this; the diff's head pane keeps
  its own gutter.
- **Find in the file.** The pane's Find bar is reused (`source_find_bar`, as
  [[BPR-2643]] reused it for the report): the same floating panel at the
  text's top right corner, the same count ("3 of 12"), Match Case and Whole
  Word, Previous, Next and Close, Return and Shift+Return, Escape. Every
  match is marked in the text with the pane's wash and ring
  (`find_match_background`, `find_current_match_background`,
  `core::find_match_ring`), the one in front is selected and scrolled into
  view clear of the bar, and stepping wraps and says so. A selection within
  one line seeds the query; the query is kept while the window lives. The
  marks follow an edit made with Find open. `editor_find` (Qt) presents;
  `core::find_in_text`, `first_match_from` and `step_text_find` decide,
  over the core's existing literal matcher. No regular expressions: a
  replacement has no pattern language here.
- **Find and replace.** A chevron at the bar's leading edge, or **View > Find
  > Find and Replace** (Option-Command-F on macOS, Ctrl+H elsewhere,
  `shortcut_command::find_replace`), adds a row under the query: the
  replacement, **Replace** and **Replace All**. Replace changes the match in
  front and brings the next in front; Return in the replacement does the
  same. Replace All changes every match and says how many ("Replaced 52
  matches"). Each is one new core edit, `core::replace_ranges`, applied by
  the editing model: one step of the editor's undo, with line breaks in the
  replacement taking the file's endings. `core::plan_replace` and
  `plan_replace_all` name the ranges. A file that cannot be edited is found
  in and not replaced in. Nothing is written: Save is still the Edit view's.
- **Whose key.** `core::decide_find_key` gains the editor as an owner (Home,
  Discuss, the report, the editor, the source pane, in that order). While
  Author's Edit view stands in the document column, View > Find, Next and
  Previous (Command-F, Command-G, Shift-Command-G; F3 and Shift+F3) are the
  file's, wherever in the window the keyboard is; over the comparison, a
  report or a tour, and in every other mode, they are what they were, and
  Find and Replace is disabled and says why. Leaving the Edit view closes
  its Find.

Not changed: the diff panes' Find, the report's Find, Discuss's and Home's;
the editor in a suggestion's box (no gutter numbers, no Find); the save path.

## Acceptance

- AC1. In Author's Edit view the editor has a line-number gutter immediately
  left of the text, as tall as the text, in the theme's code font and the
  review panes' gutter colours in light and dark themes; each row's number is
  right-aligned inside its own row and level with its text; the width is the
  panes' measure and follows the number of digits, by presentation, by typing
  and by undo; the comparison's marks are painted in its lane. At 100, 125 and
  200%.
- AC2. With the Edit view in front, the Find key opens the file's Find bar
  (not the pane's) with the keyboard in the query. A query is counted ("1 of
  61"), every match is marked, the one in front is selected and in view clear
  of the bar. The Next and Previous keys, the menu items, Return and
  Shift+Return step and wrap, and the bar says wrapped. Match Case and Whole
  Word narrow. A query that finds nothing says No results. An edit with Find
  open is found again. Escape closes it from the query and from the text,
  takes the marks off and leaves the keyboard in the file on the match. A
  selection seeds the query. At 100, 125 and 200%.
- AC3. The chevron and the Find and Replace key show the replacement, Replace
  and Replace All; Tab goes from the query to the replacement. Replace
  changes only the match in front and brings the next in front; Replace All
  changes every match and says how many; an empty replacement deletes. Each
  is one step of the editor's undo: one Undo (the key, in the file) restores
  the file byte for byte, and Redo replaces again. At 100, 125 and 200%.
- AC4. Over the comparison (two panes picked) and in Review the Find key is
  not the file's, Find and Replace is disabled and says it is the Edit
  view's, and leaving the Edit view closes its Find; back in the Edit view
  the key is the file's again with the query kept. The shortcut catalogue
  names Find and Replace's key and the window and the desktop menu bind it.
- AC5. The core decides: `find_in_text`, `first_match_from`,
  `step_text_find`, `plan_replace`, `plan_replace_all` and `replaced_words`;
  `replace_ranges` is one undo step, moves the caret, takes the line's
  ending, refuses ranges that are out of order, overlap, pass the end or
  split a CRLF, and refuses fixed text; `decide_find_key` gives the editor
  the key after the report and before the pane.
- AC6. The other owners of Find are as they were: the pane's Find, the
  report's, Discuss's and Home's courses pass, the suggestion editor's own
  course passes, and the architecture boundaries hold.
- AC7. The documentation gate passes; RFC-BPR-0113, the workbench
  specification's key table, the product contract and the Qt adapter's guide
  say what is built.

## Done

- Core: `text_find.hpp` (new: `find_in_text`, `first_match_from`,
  `step_text_find`, `plan_replace`, `plan_replace_all`, `replaced_words`),
  the edit `replace_ranges` in `suggestion_text_editing.hpp`, and the editor
  as an owner in `discuss_layout.hpp`'s `decide_find_key`. Tested by
  `core_text_find`, `core_suggestion_text_editing` and `core_discuss_layout`.
- Qt: `suggestion_editor` gains `set_line_numbers`, the find marks
  (`set_find_marks`, `set_find_colours`, `find_mark_boxes`) and
  `FindOutdated`; `source_find_bar` gains `set_replace_scope`, its replace
  row and `source_replace_gesture`; `editor_find` (new) is the Edit view's
  Find; `local_draft_parts` owns one for its editor; the window routes
  View > Find, Next, Previous and the new `sourceReplaceAction`
  (`shortcut_command::find_replace`) to it while `find_key_owner()` is the
  editor, and closes it with the view. The desktop menu bar mirrors the item.
- App (tests-on look only): `--attended-local-draft-edit PATH` opens PATH in
  the author look's Edit view and prints `ATTENDED_LOCAL_DRAFT_EDIT_SHOWN`.
  The composition contract's app source pin is resealed with that note; the
  other two digests are unchanged.
- Tests: `tests/adapters_qt/local_edit_find_tests.cpp` (new, at 100, 125 and
  200%), `tests/core/text_find_tests.cpp` (new),
  `tests/core/suggestion_text_editing_tests.cpp`,
  `tests/core/discuss_layout_tests.cpp`. The look's fixture is
  `tests/fixtures/local-draft/make_edit_find_look.sh`.
- Docs: RFC-BPR-0113 (the amendment) and its verification record, the
  product contract, the workbench specification's keys and
  `src/adapters/qt/AGENTS.md`.

Found on the way: the Edit view's comparison marks (added, changed, removed,
dashed until saved) were computed and never painted, because its editor had
no gutter widget. The line-number gutter paints them.

## Left for the owner

A look at Author's Edit view on a frozen tests-on build with the Fixture
agent: a generated local draft in Author with `src/endpoint.cpp` (123 lines)
open in the Edit view. One Accept or Reject question each:

| Candidate | Asks |
|---|---|
| `edit-line-numbers` | Are the Edit view's line numbers right? |
| `edit-find` | Is Find in the edited file right? |
| `edit-replace` | Is Find and Replace in the edited file right? |

- Attended session `53df6e8bf2145e781affb79aa054e973`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2672-edit-find-v001`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`.
- Lifecycle: checked, initialized, prepared and all three candidates marked
  ready on 2026-12-18 with the launcher's own `--check` as evidence. Not
  served, and no verdict has been asked for or given.
- Frozen root `/Users/jaeger/bpr-2672-edit-find-v001.rmaakt9e`, frozen from
  `adf713dd3e6f` by `scripts/freeze_attended_build.py freeze`; its launcher's
  `--check` reached `ATTENDED_LOCAL_DRAFT_EDIT_SHOWN` and started no real
  agent. Remove it with `scripts/freeze_attended_build.py remove` once the
  look is taken.

For that look:

- Find in the file is literal. Regular expressions are not offered there: a
  replacement has no pattern language, and a find that could match what its
  replace cannot describe would be two rules.
- Find and Replace is Option-Command-F on macOS and Ctrl+H on Windows and
  Linux.
- The bar floats over the text's top right corner, as the pane's Find does,
  so it covers the ends of the first lines; the match in front is scrolled
  clear of it where the text can be scrolled.
- At the window's least width (900) with both drawers open the Edit view's
  text is about 194 pixels wide and the bar keeps its least width of 246, six
  pixels more than the page: the same floor a narrow pane's Find has. Closing
  a drawer gives it room.
- Replace All replaces what Find found, which the matcher bounds at 10,000
  matches; the bar says when that limit was reached.

## Owner verdict

Attended session `53df6e8bf2145e781affb79aa054e973` (state `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2672-edit-find-v001`, handed back 2026-12-18): `edit-line-numbers`, `edit-find` and `edit-replace` accepted. Note on `edit-replace`: "Yes however any change to the file seems to break syntax highlighting for changed lines." That defect is filed as BPR-2675. Host stopped and frozen build removed.
