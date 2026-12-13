---
schema: "implement-rfc.card.v1"
id: "BPR-2107"
title: "Verify and close RFC-BPR-0122"
status: "In Progress"
rfcs: ["RFC-BPR-0122"]
depends_on: ["BPR-2105", "BPR-2106", "BPR-2571"]
closeout_for: ["RFC-BPR-0122"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0003-close-address-feedback.md","draft_title":"Close Address feedback and the Feedback area"}
---

# BPR-2107: Verify and close RFC-BPR-0122

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0122](../../rfcs/RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

Acceptance assessment for Address feedback and feedback items.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` reviewed by the test account.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `91cce126bf211865298f58c79ba86e09bc2b077a`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A Returned row and the header of an authored pull request with the same facts offer Address feedback, and a pull request the account did not author offers none. Pressing it opens the workflow of RFC-BPR-0145 at the stage the core decides; with no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent, or no agent set up, opens the items and starts nothing. | Pending | Pending | Not implemented |
| **AC02:** With an associated local draft, Address feedback opens it on Feedback. With none, it creates one only when the chosen worktree resolves to the pull request's head repository and has its head branch checked out, and nothing in the worktree changes. | Pending | Pending | Not implemented |
| **AC03:** A local head equal to or ahead of the pull request's head is accepted and labelled; a head behind or diverged is a recovery task naming both commits, and BPR moves no branch and fetches nothing. | Pending | Pending | Not implemented |
| **AC04:** Feedback lists one item per unresolved conversation whose latest comment is not the author's, one per changes-requested or commenting review with summary text, and one per required check that failed on the head, with Fix and Not from this change and no reply; conversations awaiting the reviewer are listed apart; resolved ones are only counted. | Pending | Pending | Not implemented |
| **AC05:** An item is placed on candidate lines only when the line mapping carries its lines there unchanged; otherwise it says the lines changed and shows the reviewer's lines, and no place is guessed. | Pending | Pending | Not implemented |
| **AC06:** A new comment on a dealt-with item returns it to the list marked as having a new reply; a conversation resolved on GitHub leaves the list; and choosing a disposition writes nothing to GitHub. | Pending | Pending | Not implemented |
| **AC07:** On a frozen build serving an authored pull request with review conversations and a matching worktree, the owner accepts Address feedback and the Feedback area. | Pending | Pending | Not implemented |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Judges RFC-BPR-0122 as amended; its checklist carries the amended AC01 and AC04. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).
