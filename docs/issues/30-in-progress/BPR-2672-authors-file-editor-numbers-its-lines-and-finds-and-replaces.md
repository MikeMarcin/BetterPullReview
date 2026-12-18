---
schema: "implement-rfc.card.v1"
id: "BPR-2672"
title: "Author's file editor has no line numbers and no find or find and replace"
status: "In Progress"
rfcs: ["RFC-BPR-0113"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2672--BPR-2672--00e8a84d4242.json","found_by":"owner, 2026-12-18: \"In Author mode, edit file on disk doesn't have line numbers. Doesn't have find and replace or just find in file.\"","related_cards":["BPR-2063","BPR-2643","BPR-1422"],"frontend_design":"frontend-design:frontend-design was loaded before the gutter, the Find bar's replace row and its chevron were designed"}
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
- AC8. On a frozen build serving a local draft with a file in the Edit view,
  the owner accepts the gutter, Find, and Find and Replace (one question
  each).
