---
schema: "implement-rfc.card.v1"
id: "BPR-2570"
title: "Design round for the workflow and the replies view"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: []
metadata: {"criteria":["AC14"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0022-design-round-for-the-workflow-and-the-replies-view.md"}
---

# Design round for the workflow and the replies view

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC14`.

Design only; no product code. Rendered candidates, light and dark, for the stages of the Feedback area with their buttons, the proposal with its questions, the result page as the preview, and the replies view. At least two candidates for the replies view: a Draft replies filter in Discuss, which the owner suggested, and a sheet inside the Feedback area in the manner of the review report. Each is shown with twelve varied replies: fixed, answered, declined, long, one to a review summary, one held back, one edited by hand. The owner chooses; the choice and their words are recorded under `docs/design/`. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

An attended review in its own new session, one Accept or Reject question per surface and one choice between the named replies-view candidates. Candidates are offscreen renders or HTML frames with invented content; nothing runs an agent.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
