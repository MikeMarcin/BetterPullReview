---
schema: "implement-rfc.card.v1"
id: "BPR-2675"
title: "Author's Edit view loses syntax colours on lines that are edited"
status: "In Progress"
rfcs: ["RFC-BPR-0113"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2675--BPR-2675--3c48e22a9202.json","found_by":"owner, 2026-12-18, accepting BPR-2672's edit-replace look: \"Yes however any change to the file seems to break syntax highlighting for changed lines.\"","related_cards":["BPR-2672","BPR-2063","BPR-1156"]}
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
