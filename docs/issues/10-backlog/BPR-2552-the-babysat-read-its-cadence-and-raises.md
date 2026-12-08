---
schema: "implement-rfc.card.v1"
id: "BPR-2552"
title: "The babysat read, its cadence and raises"
status: "Backlog"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551"]
metadata: {"criteria":["AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0002-the-babysat-read-its-cadence-and-raises.md"}
---

# The babysat read, its cadence and raises

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC04`, `AC05`, `AC06`, `AC07`.

Application host, GitHub and SQLite adapters. The batched babysat read with its added check facts and the base branch's check conclusions; the 60 and 300 second cycles; the rate floor of 500 read from the response header; backoff, cancellation and stale-session refusal as queue refresh has them; catch-up after the application was not running; the end on merge, close or lost access; persistence of state, memory and log; Pause babysitting; and the Babysat pull requests notification category with once-per-reason delivery. Establish, do not assume: which fields say a check is required for a pull request on GitHub.com and on GitHub Enterprise Server, and the cheapest bounded read of the base head's check conclusions.

## Intended verification

Host tests with a manual scheduler and recorded provider answers: request counts per cycle, the rate floor, backoff, catch-up and the end. Contract fixtures for the added fields, including their absence. A composed notification course asserting metadata-only content and the pull request it opens. Any live read only against `MikeMarcin/BPR-Test`, checking `X-RateLimit-Remaining` before and during.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
