---
schema: "implement-rfc.card.v1"
id: "BPR-2578"
title: "Every filter in both layouts"
status: "In Progress"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2577"]
metadata: {"criteria":["AC02","AC08","AC10"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0003"}
---

# Every filter in both layouts

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC02`, `AC08`, `AC10`.

Stage 3 of the RFC. Find, Label and Show act in Cards (a draft or local
comment is a one-line note in its file's place); Replies to you, Threads
you're in and File act in List. Both layouts list the same conversations
under any combination of filters, save the bot runs Cards folds. The stage
ends in the owner's look (AC10, Stage 3).

## Intended verification

Core tests that both layouts list the same conversations on
`conversations-v1` and `bot-threads-v1` for combinations of the bar's
filters. Qt tests through the composed window for each filter in each
layout. A frozen tests-on build for the owner's look.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No
implementation revision or passing result has been assigned. Follow the
[plan](../../rfcs/plans/discuss-absorbs-threads-v1/MILESTONES.md).
