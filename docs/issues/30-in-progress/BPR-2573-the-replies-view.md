---
schema: "implement-rfc.card.v1"
id: "BPR-2573"
title: "The replies view"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2570"]
metadata: {"criteria":["AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0025-the-replies-view.md"}
---

# The replies view

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC07`.

The view the owner chose in the design round: every unsent draft reply of the pull request, whoever drafted it, each with who raised it, the comment answered, its code and its disposition, editable in place, with discard and hold back, read in one pass without opening a conversation. A presentation of the existing draft roster; it adds no second store of drafts. Held back is kept with the draft. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for what the view lists and its order from a roster with replies of every disposition. Qt tests through the composed window for editing in place, discard, hold back and keyboard traversal, on a pull request I authored and on one I review.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
