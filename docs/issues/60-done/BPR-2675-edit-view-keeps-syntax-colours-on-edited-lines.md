---
schema: "implement-rfc.card.v1"
id: "BPR-2675"
title: "Author's Edit view loses syntax colours on lines that are edited"
status: "Done"
rfcs: ["RFC-BPR-0113"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2675--BPR-2675--3c48e22a9202.json","found_by":"owner, 2026-12-18, accepting BPR-2672's edit-replace look: \"Yes however any change to the file seems to break syntax highlighting for changed lines.\"","related_cards":["BPR-2672","BPR-2063","BPR-1156"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "f68160054", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_edit_find_scale_(100|125|200)$'", "detail": "All three pass (edited_lines_keep_their_colours). Through the window that composes the Edit view, with a stand-in classifier answering through adopt_local_syntax: line 6 is coloured as read and its keyword painted; 'unsigned ' typed key by key before 'int' (N included) leaves int a keyword at its new place and 0 a number, before any answer; line 2, not edited, keeps its own; the edited row has pixels in the keyword colour."}}, {"criterion": "AC2", "outcome": "pass", "revision": "f68160054", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_edit_find_scale_(100|125|200)$'", "detail": "Once typing pauses the window's syntax dispatch receives the file's path and the edited text, fewer times than keys typed; two edits applied without the event loop between them are asked about once; an answer for the text as read changes nothing; the answer for the text shown colours 'unsigned' as well; undo to the classified text gives its colours, and undo to the text as read gives int and 0 their colours again."}}, {"criterion": "AC3", "outcome": "pass", "revision": "f68160054", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_edit_find_scale_(100|125|200)$'", "detail": "Replace of counter by tally on line 6 with Find open keeps int and the moved 0 coloured at once and after its answer, with 51 find marks standing; Replace All keeps line 7's number coloured, moved, before and after its answer; the gutter still has the comparison's added bar on line 2 and the unsaved dashed mark on line 6, and the edited row is painted in the keyword colour."}}, {"criterion": "AC4", "outcome": "pass", "revision": "f68160054", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_suggestion_editor_(1_0|2_0)|qt_local_draft_window|qt_keyboard_shortcuts_scale_(100|125|200)|qt_workbench_window_scale_100|qt_source_find_event_turns|application_local_draft_author_desktop_public_path|application_local_draft_desktop_public_path|application_suggest_change_public_path|application_suggest_change_fixture_public_path|core_suggestion_text_editing|core_suggest_change|application_review_round_trip_composition_contract|test_network_isolation_manifest)$' && PYTHONPATH=/Users/jaeger/Documents/GitHub/BetterPullReview/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "All pass. qt_suggestion_editor asserted the old behaviour ('a changed line drops colours that no longer describe it') and now asserts the colours are carried; it passes at 1.0 and 2.0. The architecture and core gates report 0 violations, run with the main checkout's pinned cpp-architecture-rules engine copied in for the run and removed (this worktree has no MASK deployment). coding-format-check passes with clang-format 22.1.8; clang-tidy passes on the four changed translation units and both test files. src/app is unchanged, so no composition reseal. The documentation gate prints DOCUMENTATION_OK."}}]
---

# BPR-2675: Author's Edit view keeps syntax colours on edited lines

## What is wrong

The owner, 2026-12-18, accepting [[BPR-2672]]'s replace look:

> Yes however any change to the file seems to break syntax highlighting for
> changed lines.

In Author's Edit view (RFC-BPR-0113), a line typed in or changed by Replace
lost its syntax colours and stayed plain.

## Cause

Not the find marks or the comparison's marks: both are painted beside the
glyphs (a wash and a ring, a bar in the gutter) and never touch their
colours. The colours themselves were never asked for again.

- `local_draft_parts::adopt_edit_syntax` adopted a classification only when
  nothing was unsaved and it described the text read from disk
  (`if (!aSpans || EditDirty || edit_document() != aDocument) return;`).
- The window asked for a classification only when a projection changed the
  text read (`workbench_window::present_local_changes`,
  `document != previousEdit`), never for the text as edited.
- `suggestion_editor::syntax_of` colours a line only while it equals a
  classified line, so an edited line was plain, by design "until the next
  classification arrives", and for the Edit view none arrived until a save
  and the projection after it.

## Change

- **Carry.** `suggestion_editor` keeps the colours shown, one entry per
  line, and moves them across each edit (`carry_syntax`): the lines the edit
  left alone keep theirs, and each changed line keeps the colours of what
  stands before the change and, moved by the change's length, after it; text
  typed inside one token (or at the end of one that ends the line) takes
  that token's colour. A line undone to text the classification describes
  takes its colours exactly. Every editor gains this, so Suggest change's
  boxes keep their colours too.
- **Ask again.** Once typing pauses (`local_draft_parts::edit_syntax_pause_ms`,
  120 ms, restarted by each edit), the Edit view asks for its text as edited
  through `set_edit_syntax_dispatch`, which the window wires to the same
  `LocalSyntaxDispatch` as the panes: the application host classifies it
  (`local_draft_desktop::want_syntax`, keyed by the text's blob, cached,
  one at a time). Qt runs no lexer.
- **Stale answers.** `adopt_edit_syntax` adopts an answer only for the text
  the editor holds at that moment: an answer for an earlier text, edited or
  read, is dropped, and the carried colours stand until the right one comes.

- **Typing N.** Found by the course: typing `n` in the Edit view ran the
  window's bare-letter **N** (a local comment on the selected lines) and
  left the letter out of the file. An editable `suggestion_editor` now takes
  a printable key without Ctrl or Command in `ShortcutOverride`, as Qt's own
  text boxes do; a read-only one leaves it to the window.

Not changed: the host, its queue and cache, the classifier, the find marks,
the comparison's marks, the save path.

## Acceptance

- AC1. In the Edit view, a line typed in keeps its colours at once, moved
  with its text, before any classification answers; a line not edited keeps
  its own; the edited line is painted in them. At 100, 125 and 200%.
- AC2. Once typing pauses, the window's syntax dispatch is asked for the
  file's path and its text as edited, once for edits made together; an
  answer for an earlier text changes nothing, and the answer for the text
  shown colours the edited line afresh. Undo restores the classified
  colours.
- AC3. Replace and Replace All, with Find's marks shown, leave the replaced
  lines coloured at once and after their answer; Find's marks stay; the
  comparison's added mark and the edited line's unsaved mark stay in the
  gutter.
- AC4. The suggestion editor's own course, the Edit view's earlier courses
  and the author desktop course pass; the documentation gate passes and
  RFC-BPR-0113, its verification record and the product contract say what is
  built.

## Done

Built at `f68160054`. The Suggest change course
(`tests/adapters_qt/suggestion_editor_tests.cpp`) asserted the defect as
designed and now asserts the carried colours. Not verified: Windows and
Linux, the whole suite, and an owner look at a frozen build; the Qt course
reads colours from the editor and from rendered pixels offscreen.

Follow-up: the Edit view course's wait for the typing pause slept
(`QThread::msleep`), which `test_waits_contract` refuses at a ratchet of 0.
It now waits on the dispatch's question through `bpr::tests::wait_for_state`;
the ratchet is unchanged.
