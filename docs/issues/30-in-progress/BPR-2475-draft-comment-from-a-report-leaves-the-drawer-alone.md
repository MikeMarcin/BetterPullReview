---
schema: "implement-rfc.card.v1"
id: "BPR-2475"
title: "Draft comment from a report leaves the drawer beside it as it was"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2475--BPR-2475--0b018bd1e697.json","origin":"owner, 2026-12-02: \"When we're in a review report and I click draft comment, it seems to do something with the drawer like it's scrolling a conversation or something. Except that conversation has nothing to do with the comment I just drafted and so is very distracting.\"","related_rfcs":["RFC-BPR-0128"],"related":["BPR-2258","BPR-2375","BPR-2434","BPR-2458"]}
---

# BPR-2475: Draft comment from a report leaves the drawer beside it as it was

## The owner's words

"There's some weird behavior I can't quite put my finger on. When we're in a
review report and I click draft comment, it seems to do something with the
drawer like it's scrolling a conversation or something. Except that
conversation has nothing to do with the comment I just drafted and so is very
distracting."

## Intended behaviour

Draft comment on a report's finding makes the draft behind the report
([[BPR-2258]]); beside a report the drawer holds the report's chats, never a
file's comments ([[BPR-2434]], [[BPR-2458]],
`docs/ux/ai-experience.md`). So nothing beside the report moves, opens or
scrolls while the draft is made or after: the drawer stays as the reader left
it. Go to draft is what shows the draft.

## Acceptance

- AC1. With a report in front, Draft comment on a finding changes nothing
  outside the report at any moment while the draft is made and after: the
  drawer's tab, its page and every scrolled area keep where they were.
- AC2. The draft is still made at the finding's lines, the finding reads
  Drafted, and Go to draft shows it open in Comments.
- AC3. A composed course fails on the old behaviour and passes on the fix.
- AC4. Format and tidy on the changed units; the documentation gate.
