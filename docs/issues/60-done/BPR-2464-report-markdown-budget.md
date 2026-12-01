---
schema: "implement-rfc.card.v1"
id: "BPR-2464"
title: "A review report renders formatted instead of falling back to source on the formatting-work limit"
status: "Done"
rfcs: []
depends_on: ["BPR-0916", "BPR-1562"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","defect":true,"revision":"ed8eadb0d","reservation":"docs/issues/_reservations/BPR-2464--BPR-2464--cd240963b27e.json","origin":"owner, 2026-12-01, photo of a Review report tab: \"doesn't look particularly large or complicated but draws without formatting\"","related_rfcs":["RFC-BPR-0036"],"related_cards":["BPR-0916","BPR-1562","BPR-1795"],"acceptance":["AC1","AC2","AC3","AC4"]}
acceptance: []
---

# BPR-2464: A review report renders formatted instead of falling back to source on the formatting-work limit

## The owner's words

2026-12-01, a photo of a Review report tab (an agent review, answered in
3:44): "Rendered preview exceeds the nesting or formatting-work limit. The
complete source is available." over the raw Markdown: the verdict line, a
paragraph, `## Worth a look`, a `### suggestion:` finding and a link whose
text is a code span naming a path and line range. "doesn't look particularly
large or complicated but draws without formatting".

## What was there

RFC-BPR-0036's pre-parse budgets (`rendering_limit` in
`src/adapters/qt/src/markdown_body_view.cpp`) counted every byte of the body as
Markdown syntax, fenced code included, and kept one open-bracket count for the
whole body. Two ordinary things in a review report each refused it:

1. Code indentation counted as nesting. A fenced C++ line indented four tabs
   (16 columns) with an aligned continuation reaches past the 64-column
   "leading whitespace/quote prefix" budget. One finding with such a code
   block refused the whole report. A fenced line is literal to the parser; its
   indentation is text, not container nesting.
2. Unpaired `[` added up across the report. Prose such as "the half-open range
   [1200, 1204)" leaves one `[` open; the count never restarted, so the 17th
   finding holding one refused the report. A bracket can pair only within its
   paragraph.

Brackets, formatting characters and `||` pipes inside fenced code were also
counted toward the formatting and table budgets.

## What changed

- The budgets moved into the core: `core::markdown_render_refusal_of` and
  `core::markdown_render_budget` (`bpr/core/markdown_code.hpp`). They walk the
  body with the existing bounded fence scan (`scan_markdown_fenced_code`,
  now a shared private line walk, unchanged in its results). A fenced block's
  content counts only its container prefix toward the prefix and quote
  budgets, and none of its characters toward the bracket, formatting or table
  budgets. Its lines still count toward the line budgets. The open-bracket
  count restarts at a blank line and at a fence.
- The budget numbers are unchanged; the defence is unchanged for everything
  the parser interprets: 17 open brackets in one paragraph, 65 columns of
  prose indentation, 9 quote levels, 33 pipes in a row and 8,193 formatting
  characters outside code are still refused. A line the fence's container
  does not hold (an unindented line after an item's fence, a line without the
  quote's marker) ends the fence and is counted in full; indented code is
  counted in full.
- The Qt reader maps the core's refusal to the same four messages.
- `docs/architecture/native-markdown.md` says what the budgets count.

## Acceptance

- AC1: A synthetic agent review report of the owner's shape (verdict,
  headings, findings each with a code-span link to a path:line range, deeply
  indented C++ with aligned continuation lines, a list, a half-open range in
  prose, a suggestion block) renders at 1, 4, 20 (~27 KB) and 45 findings;
  the old rules refused it at one finding. `core_markdown_code`.
- AC2: Pathological input is still refused: deep brackets in one paragraph and
  across its lines, deep prose indentation, deep quotes, a wide table row, a
  long formatting run, the byte and line bounds, a fence's lines toward the
  line bound, and fences whose container ended. `core_markdown_code`.
- AC3: The reader renders the report formatted (verdict bold, headings, code
  and links in the document; no refusal; source hidden), and the existing
  pathological bodies still keep their source. `qt_markdown_body_*`.
- AC4: The Review report tab shows the report as its page, not its source.
  `qt_agent_report_view`.

## Not done

- No partial render: a body over a budget still shows its full source with
  the reason, as RFC-BPR-0036 specifies. A prefix render would need its own
  contract for the cut (inside a fence, a table, a list).
- A tabbed fenced block inside a list item still keeps the source through the
  separate tab-restoration check ([[BPR-1795]]); the owner's report may also
  meet it if its code sat in a list item.
