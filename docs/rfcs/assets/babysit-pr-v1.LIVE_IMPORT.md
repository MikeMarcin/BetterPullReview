# Babysit a pull request v1: live import

Imported 2026-12-07 at the owner's request, relayed by the coordinator:
"Import the pack at .../babysit-pr-v1/IMPLEMENTATION_PROMPT.md. RFC-DRAFT-0005
is imported as Deferred. RFC-DRAFT-0008 amends RFC-BPR-0122 to 0124
(AMENDMENTS.md A8): confirm P21, P22 and P24 to P27 with the owner and
publish that amendment before claiming BPR-2106 to BPR-2114 or any
address-feedback card. Put P19 to the owner before DRAFT-0013. Start with
watch-and-raise or address-feedback." RFC_BASE_SHA:
`1469e64e152b56018158513599ce24921b7406b2` (`main` at import). Imported on
lane `claude/rfc-implementation-amendments-d304ae` and fast-forwarded to
`main`. The original pack bytes are kept under
[babysit-pr-v1](babysit-pr-v1/README.md) with their provisional IDs; they
were untracked in the main checkout and are committed here unchanged.

## Mapping

| Draft | Live |
|---|---|
| RFC-DRAFT-0001 | [RFC-BPR-0138](../RFC-BPR-0138-babysit-a-pull-request-from-home.md) |
| RFC-DRAFT-0002 | [RFC-BPR-0139](../RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md) |
| RFC-DRAFT-0003 | [RFC-BPR-0140](../RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md) |
| RFC-DRAFT-0004 | [RFC-BPR-0141](../RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md) |
| RFC-DRAFT-0005 | [RFC-BPR-0142](../RFC-BPR-0142-each-kind-of-preparation-runs-on-the-agent-model-and-effort-i-chose.md) (Deferred, no cards, in no milestone) |
| RFC-DRAFT-0006 | [RFC-BPR-0143](../RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md) |
| RFC-DRAFT-0007 | [RFC-BPR-0144](../RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md) |
| RFC-DRAFT-0008 | [RFC-BPR-0145](../RFC-BPR-0145-addressing-feedback-is-three-decisions.md) |
| DRAFT-0001 | [BPR-2551](../../issues/30-in-progress/BPR-2551-babysitting-state-and-the-quiet-or-raise-decision.md) |
| DRAFT-0002 | [BPR-2552](../../issues/10-backlog/BPR-2552-the-babysat-read-its-cadence-and-raises.md) |
| DRAFT-0003 | [BPR-2553](../../issues/10-backlog/BPR-2553-home-starts-shows-and-stops-babysitting.md) |
| DRAFT-0004 | [BPR-2554](../../issues/10-backlog/BPR-2554-close-rfc-0138.md) (closeout) |
| DRAFT-0005 | [BPR-2555](../../issues/10-backlog/BPR-2555-the-babysitting-grant-and-one-rerun-of-a-check.md) |
| DRAFT-0006 | [BPR-2556](../../issues/10-backlog/BPR-2556-merge-the-base-in-when-it-is-the-last-thing-in-the-way.md) |
| DRAFT-0007 | [BPR-2557](../../issues/10-backlog/BPR-2557-close-rfc-0139.md) (closeout) |
| DRAFT-0008 | [BPR-2558](../../issues/10-backlog/BPR-2558-uninteresting-updates-classification-and-receipt-origin.md) |
| DRAFT-0009 | [BPR-2559](../../issues/10-backlog/BPR-2559-automatic-seen-on-home-and-in-the-review.md) |
| DRAFT-0010 | [BPR-2560](../../issues/10-backlog/BPR-2560-close-rfc-0140.md) (closeout) |
| DRAFT-0011 | [BPR-2561](../../issues/10-backlog/BPR-2561-preparation-runs-consent-budget-and-admission.md) |
| DRAFT-0012 | [BPR-2562](../../issues/10-backlog/BPR-2562-prepared-answers-for-a-pull-request-i-reviewed.md) |
| DRAFT-0013 | [BPR-2563](../../issues/10-backlog/BPR-2563-prepared-answers-for-a-pull-request-of-mine.md) |
| DRAFT-0014 | [BPR-2564](../../issues/10-backlog/BPR-2564-close-rfc-0141.md) (closeout) |
| DRAFT-0017 | [BPR-2565](../../issues/10-backlog/BPR-2565-check-tools-and-the-check-question-that-uses-them.md) |
| DRAFT-0018 | [BPR-2566](../../issues/10-backlog/BPR-2566-close-rfc-0143.md) (closeout) |
| DRAFT-0019 | [BPR-2567](../../issues/10-backlog/BPR-2567-status-and-the-one-write-buttons.md) |
| DRAFT-0020 | [BPR-2568](../../issues/10-backlog/BPR-2568-a-raise-hands-the-response-to-address-feedback.md) |
| DRAFT-0021 | [BPR-2569](../../issues/10-backlog/BPR-2569-close-rfc-0144.md) (closeout) |
| DRAFT-0022 | [BPR-2570](../../issues/10-backlog/BPR-2570-design-round-for-the-workflow-and-the-replies-view.md) |
| DRAFT-0023 | [BPR-2571](../../issues/10-backlog/BPR-2571-the-stages-address-feedback-and-the-proposal.md) |
| DRAFT-0024 | [BPR-2572](../../issues/10-backlog/BPR-2572-implement-the-result-and-iterating-again.md) |
| DRAFT-0025 | [BPR-2573](../../issues/10-backlog/BPR-2573-the-replies-view.md) |
| DRAFT-0026 | [BPR-2574](../../issues/10-backlog/BPR-2574-push-and-post-replies.md) |
| DRAFT-0027 | [BPR-2575](../../issues/10-backlog/BPR-2575-close-rfc-0145.md) (closeout) |

The pack has no DRAFT-0015 or DRAFT-0016 (the deferred tiers RFC's cards
were withdrawn when the owner deferred it). The machine map is
[babysit-pr-v1.id-map.json](babysit-pr-v1.id-map.json) and
[the plan's source record](../plans/babysit-pr-v1/source.json). Card IDs were
allocated by `scripts/allocate_issue_id.py` in the main checkout (counter
BPR-2551 to BPR-2576), receipt
`docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json`, carried to
the lane and committed there at once (`31d2215c4`) so the reservation sat on
a branch before any card was written; `main` takes it by fast-forward. RFC
numbers have no counter: 0138 to 0145 were free on every local and remote
branch at import (highest seen RFC-BPR-0137).

Closeout cards take the board's required name and title; the draft title is
kept as `draft_title`, and each carries a pending checklist with every
canonical criterion. RFC acceptance sections are renamed "Acceptance
criteria" for the documentation gate; their text is unchanged. Links and IDs
in the live RFCs and cards are rewritten to live paths; the retained pack
keeps the draft ones.

## Owner answers

The coordinator put each proposal below to the owner in chat on 2026-12-07,
one Accept or Reject question per proposal, with the proposal's text as the
pack's [decision record](babysit-pr-v1/DECISIONS.md#decisions) words it. The
owner answered each one individually. These rows are now **Settled
(owner, 2026-12-07)**; the retained decision record is provenance and is not
edited.

| Proposal | Answer | Effect |
|---|---|---|
| P19: naming a tool is the owner's statement that it is safe with nobody present; one list serves the pressed and the prepared question | Accept | One Check tools list for pressed and prepared check questions; BPR-2563's use of check tools is no longer waiting on the owner. |
| P21: the Feedback area is a workflow of stages decided by the core; Implement is one press; every adopted control stays a tool | Accept | Amendment A8, published below. |
| P22: Address feedback starts the evaluation when none is current and an agent is set up, drawn as an agent control; Without an agent starts nothing | Accept | RFC-BPR-0122 AC01 amended. |
| P24: Iterate… takes one sentence, shows no dialog, is a further turn on the proposal or the result, and keeps hand edits | Accept | RFC-BPR-0123 amended; BPR-2108 must support a further turn. |
| P25: a replies view of every unsent draft reply, editable in place, with discard and hold back; place and layout chosen by the owner from rendered candidates | Accept | BPR-2570 (design round) and BPR-2573 stand as written. |
| P26: the result page is the preview; Push and post replies makes the commit; Re-request review ticked for reviewers who requested changes; a reply to a fixed item ends with the commit | Accept | RFC-BPR-0124 AC01, AC03, AC05 and AC09 amended. |
| P27: a failed required check is an item with Fix and Not from this change and no reply; alone it offers Fix the failure | Accept | RFC-BPR-0122 AC04 amended. |

Every other P-row (P01 to P18, P20, P23, P28) remains **Proposed**: the
author's choice, not confirmed by the owner. D01 to D11 are the owner's.
Q5 remains open and changes nothing unless answered yes. No review or grill
of the pack was performed before import.

## Amendment A8

Published at import, after the owner accepted P21, P22 and P24 to P27:

- [RFC-BPR-0122](../RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md),
  [RFC-BPR-0123](../RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md)
  and [RFC-BPR-0124](../RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md)
  each gain an "Owner amendment A8" section with the before-and-after rules
  and the earlier wording of every amended criterion (0122 AC01, AC04; 0124
  AC01, AC03, AC05, AC09; 0123's criteria are unchanged).
- The plan `address-review-feedback-v1` is amended explicitly: it changes
  exits, so it is a requirement change, not a compatible refinement. The
  record is in [its import record](address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07).
- BPR-2106 to BPR-2114 carry an "Amendment A8" note; the closeout checklists
  of BPR-2107 and BPR-2114 carry the amended criteria. BPR-2107 now also
  waits on BPR-2571 (the stages and Address feedback's agent start) and
  BPR-2114 on BPR-2574 (the result page and its press), since their amended
  criteria are built there.

### Folding decision: DRAFT-0023 to DRAFT-0026 stay cards of their own

DRAFT-0023 to DRAFT-0026 became BPR-2571 to BPR-2574 and were **not** folded
into the amended BPR-2106 to BPR-2114. Reasons:

1. They are acceptance units of RFC-BPR-0145, whose criteria (stages,
   Iterate…, the replies view, the publishing press, the press count) are
   not RFC-BPR-0122 to 0124's. Folding would make one card answer to two
   RFCs' closeouts.
2. They are built on top of those operations, not instead of them: the
   adopted cards build the operations (items, evaluation, fix run, reply
   drafts, ordered publication), and A8 keeps each of them as a tool. The
   cross-plan `depends_on` says so: BPR-2571 waits on BPR-2106 and BPR-2108,
   BPR-2572 on BPR-2068, BPR-2109 and BPR-2110, BPR-2574 on BPR-2066 and
   BPR-2112.
3. What A8 changes inside an operation (the failed-check item, a further
   turn of the evaluation, replies without a commit, the commit-making
   press) is recorded on the operation's own card, so nothing is built
   twice.
4. The `address-feedback` milestone keeps its authored grouping and exits
   unchanged, and the adopted plan keeps its own; no card moves between
   plans.

## Lanes and plan

All 25 cards are Backlog. The authored eight-milestone grouping is adopted
without scope or exit changes under
[plans/babysit-pr-v1](../plans/babysit-pr-v1/MILESTONES.md)
(`milestone_plan.py adopt --id-map`). RFC-BPR-0142 is in no milestone and has
no card. Cross-plan prerequisites added at import, from the cards' own text:
BPR-2563 waits on BPR-2080 and BPR-2108; BPR-2571 to BPR-2574 as above.
BPR-2565 is "built with or after BPR-2080" and keeps that as text, not a
dependency.

`watch-and-raise` is mandated next and needs no owner answer.

## Drift

The pack was grounded on `main` at
`9054d41629d9adf489dcc04a8e2904d8cebe9ce7` (and RFC-DRAFT-0008 with A8 at
`1469e64e152b56018158513599ce24921b7406b2`, the import base). Between them
`main` gained 52 commits. Of the files the pack cites, only Home's row
(`home_list`, `home_row_delegate`, BPR-2550: an Unpublished mark while a
local draft holds something unpublished), the conversation cards view and
the agent queue (BPR-2222's Results and Features) changed. None changes what
the pack's RFCs state about Home's batched read, its per-check fields, the
queue notifications, the ledger's receipt rule, the agent run policy or the
draft roster. BPR-2550's mark is a second row mark beside which the
babysitting mark's design round must sit.

## Exclusions

No credentials, logs, screenshots or build output were imported. The pack's
`milestone-plan.schema.json` and generated `MILESTONES.md` are kept as
provenance only. Adoption is not implementation acceptance.
