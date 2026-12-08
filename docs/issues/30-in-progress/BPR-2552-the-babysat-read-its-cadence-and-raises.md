---
schema: "implement-rfc.card.v1"
id: "BPR-2552"
title: "The babysat read, its cadence and raises"
status: "In Progress"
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

## Established before claim (2026-12-07)

- **Which fields say a check is required.** GitHub.com's GraphQL schema
  accepts `isRequired(pullRequestNumber: N)` on both `CheckRun` and
  `StatusContext` inside the head's `statusCheckRollup.contexts`, so the
  babysat read can carry the requirement in the same batched alias as
  Home's fragment, with no branch-rule read. Checked with one
  `gh api graphql` query against `MikeMarcin/BPR-Test` (rate limit 4999
  after it); BPR-Test has no checks, so the values themselves are still to
  be seen in a contract fixture. GitHub Enterprise Server may refuse the
  field: then the requirement is unknown and every check counts as
  required (RFC-BPR-0138), never guessed from branch rules.
- **The cheapest bounded read of the base head's checks.** The same alias
  can ask `baseRef{target{... on Commit{oid statusCheckRollup{contexts(first:50){...}}}}}`;
  the query validated on GitHub.com in the same request. Same-named checks
  are matched by `CheckRun.name` or `StatusContext.context`.
- **The core is built.** [[BPR-2551]] defines `babysat_read`,
  `babysat_observation`, `decide_babysat`, `apply_babysat_observation`,
  `babysat_cycle_seconds`, `babysat_reads_allowed` and the persisted
  shapes (`babysitting_state`) this card's host, GitHub and SQLite work
  fill and store (`src/core/include/bpr/core/babysitting.hpp`).
