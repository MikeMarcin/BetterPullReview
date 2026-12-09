---
schema: "implement-rfc.card.v1"
id: "BPR-2556"
title: "Merge the base in when it is the last thing in the way"
status: "Done"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2555"]
metadata: {"criteria":["AC05","AC06","AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0006-merge-the-base-in-when-it-is-the-last-thing-in-the-way.md"}
acceptance: [{"criterion":"AC05","outcome":"pass","revision":"5fcd2e2ff","evidence":{"kind":"command","detail":"`core_babysitting_acts`: Merge the base in only when every condition holds on the read just before, one missing at a time (conflict, pending or failed required check, no approval, draft, approvals dismissed or the rule unreadable, unpushed local commits) sends nothing and raises or notes the reason; `application_babysitting_host` `test_a_declined_act_raises_why` (unpushed local commits); `github_babysat_read` `test_dismissal_as_the_account_reads_it` (rulesets, a classic rule read by an administrator, unreadable for others, none)."}},{"criterion":"AC06","outcome":"pass","revision":"937cf6de7","evidence":{"kind":"command","detail":"`github_mutation_contract`: the merge is `PUT update-branch` with only `expected_head_sha`, a 422 \"expected head sha\" reads as the branch moved (measured on BPR-Test #203, 2026-12-08); `core_babysitting_acts` head moved before the send; no rebase or force request exists on the path."}},{"criterion":"AC07","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts` and `application_babysitting_host` `test_merges_are_limited_per_base_head_and_per_day`: a second base head merges once more, the same never twice, six in 24 hours and the seventh raises Blocked."}}]
---

# Merge the base in when it is the last thing in the way

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC05`, `AC06`, `AC07`.

Core's decision that merging the base in is due, with every listed condition and the limits of once per base head and 6 in 24 hours; the update-branch mutation as a merge naming the expected head; the read of whether the repository dismisses approvals on push, treated as dismissing when unreadable; the check against an associated local draft's unpushed commits; the log entry naming the merge commit. The owner settled that this asks by default and may be made automatic where being behind is the only thing in the way (D05); the pressed form is the status RFC's.

## Intended verification

Core tests with one condition missing at a time. Contract fixtures for the request, a moved head and a refusal. Host tests for the two limits with a manual clock.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
