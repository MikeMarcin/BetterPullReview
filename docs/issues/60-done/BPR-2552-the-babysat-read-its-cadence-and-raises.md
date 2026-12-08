---
schema: "implement-rfc.card.v1"
id: "BPR-2552"
title: "The babysat read, its cadence and raises"
status: "Done"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551"]
metadata: {"criteria":["AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0002-the-babysat-read-its-cadence-and-raises.md"}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"6c19bf56c","evidence":{"kind":"command","detail":"ctest --preset dev -R application_babysitting_public_path (babysitting-public-path:pass): through the composed application the first read raises nothing, a failed required check posts exactly one notification titled 'Babysat pull requests: octo-org/review-repository #17' with body 'Failing: build-linux' (no title or comment text), a third cycle with the failure standing posts nothing more, and the tray's messageClicked opens #17 in the window. application_babysitting_host test_a_raise_is_told_once_with_metadata_and_opens_its_pull_request and core_babysitting test_six_comments_in_one_read_raise_once / test_round_raises_once cover once per reason and six comments raising once. The run was on the tree committed as 6c19bf56c before clang-format 22 and a field move in the fixture options; compile-equivalent."}},{"criterion":"AC05","outcome":"pass","revision":"6c19bf56c","evidence":{"kind":"command","detail":"application_babysitting_host test_babysit_sends_nothing_and_the_cycle_reads_all_at_once (one batched request per account per cycle, several pull requests), test_rate_floor_and_pause_stop_every_read (under 500 remaining nothing is sent until X-RateLimit-Reset, rate_floor_until() reports it; Pause stops every read); github_babysat_read test_request (one GraphQL query, an alias per pull request across repositories) and test_extended_answer (rate headers read). The composed course sees 1, 2 and 3 requests over three cycles and the timer at 60 s after Babysit and 300 s with nothing running. The row's wording of the rate floor is the Home row's, carried by BPR-2553."}},{"criterion":"AC06","outcome":"pass","revision":"d1572d611","evidence":{"kind":"command","detail":"application_babysitting_host test_catch_up_after_the_application_was_not_running: a store loaded from before a gap, a failed check and a review found by the first read raise once each and the log gains 'Not watched for …'; core_babysitting asserts the unwatched entry."}},{"criterion":"AC07","outcome":"pass","revision":"afa0dda91","evidence":{"kind":"command","detail":"application_babysitting_host test_merge_ends_once_and_the_log_is_kept (a merge ends babysitting, posts 'Merged; babysitting ended' once, the log stays) and test_lost_access_and_a_failed_read; core_babysitting merged/closed rows and prune_babysitting at 14 days; sqlite_babysitting_store round-trips state, memory, logs and ended pull requests in babysitting.sqlite3."}}]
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
