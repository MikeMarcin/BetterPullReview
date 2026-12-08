---
schema: "implement-rfc.card.v1"
id: "BPR-2576"
title: "One page: Discuss with List and Cards layouts"
status: "In Progress"
rfcs: ["RFC-BPR-0146"]
depends_on: []
metadata: {"criteria":["AC01","AC03","AC04","AC05","AC10","AC12","AC13","AC14"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0001"}
---

# One page: Discuss with List and Cards layouts

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC01`, `AC03`, `AC04`, `AC05`, `AC10`, `AC12`, `AC13`, `AC14`.

Stage 1 of the RFC. The Threads modality is removed and Discuss gets two
layouts, **List** (today's Threads rows) and **Cards** (today's Discuss), with
one shared selection. Each layout still shows the bar it has today; the
merged bar is [[BPR-2577]].

- The strip reads Overview ⌘1, Review ⌘2, Discuss ⌘3 and Author ⌘4 where
  offered; ⌘5 is unbound. ⌘3 while Discuss shows switches layout and is
  remembered per profile ([[BPR-1844]]'s rules); a fresh or carried-over
  profile starts in Cards.
- ⌘J opens List with the search focused from anywhere, and ⌘J again or Esc
  on an empty search returns to the modality and layout it came from without
  changing the remembered layout. ⌥⌘3 opens Discuss on the thread in the
  remembered layout. ⌥⌘4 and every Show in Threads item are removed.
- Entries land as the RFC's Keys and entries table says: Discuss's in Cards,
  Threads' (the draft roster's rows, Show All/Draft/Local of mine) in List.
- In List a thread opens under its row by its arrow, Space or Shift+Return,
  one at a time, with Reply and Resolve; Return opens it in Review (a comment
  not on a file opens under its row). The row's Discuss pill and Open in
  Discuss are removed. The row acted on does not move (AC12), with the
  ratcheting space above the first row.
- Core: `workbench_modality` and `author_mode` lose `threads`;
  `workbench_thread_destination` loses `threads` and a route to Discuss
  carries the layout. A stored or restored Threads modality opens Discuss in
  List.

Load `frontend-design:frontend-design` before the Qt work and say so in the
report. The stage ends in the owner's look (AC10, Stage 1).

## Intended verification

Core tests for the modality set, the layout memory and carry-over, the
route to Discuss with a layout, and the scroll-anchor arithmetic of AC12.
Qt tests through the composed window: the strip and View menu, ⌘3, ⌘J and
Esc, ⌥⌘3, the shortcut table bound once, switching layout keeping the
selection and focus, a thread opened under its row with Reply and Resolve,
and AC12's four placements by pointer and by Space. A frozen tests-on build
on a fixture with threads, bot threads, drafts and comments not on a file
for the owner's look.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No
implementation revision or passing result has been assigned. Follow the
[plan](../../rfcs/plans/discuss-absorbs-threads-v1/MILESTONES.md).
