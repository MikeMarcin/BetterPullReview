---
schema: "implement-rfc.card.v1"
id: "BPR-2574"
title: "Push and post replies"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2572", "BPR-2573", "BPR-2066", "BPR-2112"]
metadata: {"criteria":["AC08","AC09","AC11","AC12","AC16"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0026-push-and-post-replies.md"}
---

# Push and post replies

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC08`, `AC09`, `AC11`, `AC12`, `AC16`.

The result page as the exact plan, and the one press that carries it out: the commit of exactly the files the workflow's runs changed and I did not revert, through the author's own Git with the editable drafted message; the push without force; the observation of the hosted head; each reply not held back, with the commit named on replies to fixed items; ticked resolutions; Re-request review, ticked by default for reviewers who requested changes. A change after the press needs a new press. Failure, resumption and never sending twice as RFC-BPR-0124 defines. The no-agent path through the same press. Builds on Push (BPR-2066) and Publish response (BPR-2112) as amendment A8 changes it. Establish, do not assume: how the files the runs changed are told from my other uncommitted changes when the commit is made. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests with a fixture GitHub and a fixture repository for the order, a refused hook, a refused push, a failed reply and resumption, a moved head, a held-back reply, and other uncommitted changes left untouched. A composed course that counts the presses from Home to a published response. The owner's look (AC16) is an attended review on a frozen tests-on build serving a changes-requested pull request with a matching worktree; it runs the fixture agent.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
