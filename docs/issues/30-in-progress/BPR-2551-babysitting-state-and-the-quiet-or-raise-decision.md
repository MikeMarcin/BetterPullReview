---
schema: "implement-rfc.card.v1"
id: "BPR-2551"
title: "Babysitting state and the quiet-or-raise decision"
status: "In Progress"
rfcs: ["RFC-BPR-0138"]
depends_on: []
metadata: {"criteria":["AC02","AC03"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0001-babysitting-state-and-the-quiet-or-raise-decision.md"}
---

# Babysitting state and the quiet-or-raise decision

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC02`, `AC03`.

Core only. The babysat state and its limit of 8, what is remembered per babysat pull request, and the pure decision that turns remembered facts, an observation and the host's time into quiet notes, raises and an end, row by row of the RFC's table; rounds; the withdrawal of a raise; and the better facts a babysat row's next move is decided from. The persisted shape of the state, the memory and the activity log is defined here and stored by the next card.

## Intended verification

Core tests, one per row of the decision table and one per precedence between rows, replayed with no clock, request or Qt; the same observations twice give the same decisions. A babysat and a not-babysat pull request with the same failed optional check differ only as AC03 states.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
