---
schema: "implement-rfc.card.v1"
id: "BPR-2571"
title: "The stages, Address feedback and the proposal"
status: "Backlog"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2570", "BPR-2106", "BPR-2108"]
metadata: {"criteria":["AC01","AC02","AC03","AC10","AC13"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0023-the-stages-address-feedback-and-the-proposal.md"}
---

# The stages, Address feedback and the proposal

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC01`, `AC02`, `AC03`, `AC10`, `AC13`.

Core's decision of the stage from what exists (an evaluation, changes not pushed, draft replies not sent), and of whether an evaluation is current for an item. Address feedback opening at that stage; starting Evaluate feedback when none is current and an agent is set up, drawn as an agent control; Without an agent. The proposal shown whole, with a place to answer each item that needs my answer. Iterate… on the proposal as a further read-only turn, with what changed since marked and hand-set dispositions kept. The failed-check item with its two dispositions, and Fix the failure. Builds on feedback items (BPR-2106) and evaluation (BPR-2108) as amendment A8 changes them; stays in Backlog until they exist. Establish, do not assume: whether an evaluation can take a further turn, or Iterate… must brief a fresh run with the last proposal and my words. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the stage and for currency, replayed with no clock or Qt. Host tests with the fixture agent for a start from the press, Without an agent, a prepared evaluation and two rounds of Iterate…, asserting reviewers' text and my earlier rounds are carried as marked quoted data. Qt tests through the composed window.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
