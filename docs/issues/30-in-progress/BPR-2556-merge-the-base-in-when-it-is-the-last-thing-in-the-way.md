---
schema: "implement-rfc.card.v1"
id: "BPR-2556"
title: "Merge the base in when it is the last thing in the way"
status: "In Progress"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2555"]
metadata: {"criteria":["AC05","AC06","AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0006-merge-the-base-in-when-it-is-the-last-thing-in-the-way.md"}
---

# Merge the base in when it is the last thing in the way

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC05`, `AC06`, `AC07`.

Core's decision that merging the base in is due, with every listed condition and the limits of once per base head and 6 in 24 hours; the update-branch mutation as a merge naming the expected head; the read of whether the repository dismisses approvals on push, treated as dismissing when unreadable; the check against an associated local draft's unpushed commits; the log entry naming the merge commit. The owner settled that this asks by default and may be made automatic where being behind is the only thing in the way (D05); the pressed form is the status RFC's.

## Intended verification

Core tests with one condition missing at a time. Contract fixtures for the request, a moved head and a refusal. Host tests for the two limits with a manual clock.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
