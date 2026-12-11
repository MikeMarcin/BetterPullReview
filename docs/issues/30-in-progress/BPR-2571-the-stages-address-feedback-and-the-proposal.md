---
schema: "implement-rfc.card.v1"
id: "BPR-2571"
title: "The stages, Address feedback and the proposal"
status: "In Progress"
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

## Milestone checkpoint (2026-12-10): the operations inventory

Milestone `address-feedback`, run `babysit-pr-v1-r1`, segment
`address-feedback-s1`, mandate `2026-12-07-import-mandate`, bound at source
8bf8b2ca8 ([checkpoint](../../rfcs/plans/babysit-pr-v1/checkpoint-address-feedback-s1.json),
plan lookup pinned to `docs/rfcs/plans/babysit-pr-v1/milestone-plan.json`:
unpinned lookup fails on the drifted `agent-assistance-v1` view and on
four other plans with unknown fields).

What the workflow stands on, and its state:

| Operation | Card | State |
|---|---|---|
| Change runs (RFC-BPR-0115) | BPR-2068 | Done |
| Push (RFC-BPR-0114) | BPR-2066 | Built; parked only on its AC08 look |
| Feedback items (RFC-BPR-0122) | BPR-2106 | Done |
| Evaluate feedback (RFC-BPR-0123) | BPR-2108 | Unbuilt, unowned |
| Fix accepted items in one run | BPR-2109 | Unbuilt, unowned |
| Draft replies and the commit check | BPR-2110 | Unbuilt, unowned |
| Publish response (RFC-BPR-0124, as A8 amends it) | BPR-2112 | Unbuilt, unowned |
| Replies view (RFC-BPR-0145) | BPR-2573 | Done |

No worktree or session claims BPR-2107 to BPR-2114. Order: BPR-2108 (it
also unblocks BPR-2563), then BPR-2571; BPR-2109 and BPR-2110, then
BPR-2572; BPR-2112, then BPR-2574; the closeouts BPR-2107, BPR-2111,
BPR-2114 and BPR-2575 last. BPR-2113 is outside this milestone and still
needs the owner's Accept or Reject on P09 before it is readied. Four
unbuilt operations make this several rounds; reported to the coordinator
before claiming.
