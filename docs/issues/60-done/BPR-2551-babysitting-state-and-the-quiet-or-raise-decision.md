---
schema: "implement-rfc.card.v1"
id: "BPR-2551"
title: "Babysitting state and the quiet-or-raise decision"
status: "Done"
rfcs: ["RFC-BPR-0138"]
depends_on: []
metadata: {"criteria":["AC02","AC03"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0001-babysitting-state-and-the-quiet-or-raise-decision.md"}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"1e023b49c","evidence":{"kind":"command","detail":"ctest --preset core-only -R core_babysitting: babysitting-tests:pass. One test per row of RFC-BPR-0138's table (checks running/passing, optional failure, failure also on base and last in the way, required failure and did-not-finish, recovered check withdrawing the raise, new head, conflicts, behind/must merge base, rounds and six comments raising once, approvals/own/bot comments, Ready and auto-merge, Still waiting once per wait, merge/close/lost access, Not watched after 30 minutes) plus precedence and catch-up, all through decide_babysat with no clock, request or Qt; test_deterministic_replay replays the same observations twice and compares equal steps. Full core-only suite 422/430 with the 8 others pre-existing or environmental (5 needed the cpp-architecture-rules skill link and pass with it; contained_temporary_usage, msvc_secure_crt and qualification_case_inventory fail on files this card does not touch)."}},{"criterion":"AC03","outcome":"pass","revision":"1e023b49c","evidence":{"kind":"command","detail":"core_babysitting test_better_facts_for_the_next_move: with FailedChecks {lint (not required), e2e (required, also failing on the base)} and merge state unstable, next_move_for reads Failing for a pull request that is not babysat and Waiting (unchanged by them) for the babysat row's babysat_waiting_facts; with requirements unknown both failures stay. test_optional_failure_is_quiet and test_failure_also_on_base_is_quiet_unless_last_in_way show neither raises; test_requirements_unknown_count_as_required shows an unknown requirement raises."}}]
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
