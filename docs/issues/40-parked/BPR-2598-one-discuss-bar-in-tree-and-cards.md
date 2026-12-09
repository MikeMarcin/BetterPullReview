---
schema: "implement-rfc.card.v1"
id: "BPR-2598"
title: "One bar in Overview and Author"
status: "Backlog"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576"]
metadata: {"criteria":["AC19","AC10"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2598--BPR-2598--625eed5b162b.json"}
---

# One bar in Overview and Author

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md),
owner amendment of 2026-12-09 ("One bar"), criterion `AC19`.

The owner, handing back the tree look on 2026-12-09: "the top bar on each
mode needs to be further unified, I think it should be mostly the same maybe
even entirely the same."

[[BPR-2576]] makes the bar under the title row the same in Review and
Discuss: the same row, the same left and right ends, and the mode's own
controls in the one mode slot, with no second band in Discuss. This card
does the same for the other two modes:

- **Overview.** Decide what its mode slot holds. Today it shows Review's
  Changes and Seen, Read and Accept, which act on a file Overview does not
  show. Proposed: the slot holds Overview's own quick controls (the counts'
  chips) or stands empty, and Changes and the progress track hide.
- **Author.** Author already hides the reviewer's controls. Decide what its
  slot holds (the local draft's file and change positions, its Edit view),
  so the row keeps the one layout.
- A parity test over all four modes: the same row, the same left group
  (Updates, Comparing, Ask), File N of M in the same place, the view control
  and Comment… at the right end, and no second band.

Load `frontend-design:frontend-design` first. The card ends in an owner look
on a frozen tests-on build, one Accept or Reject question.

## Intended verification

A Qt test through the composed window that walks the four modes and compares
the bar's row, its left group, its File slot and its right end, and refuses
a second band; renders of each mode for the look.
