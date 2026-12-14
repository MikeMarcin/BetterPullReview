---
schema: "implement-rfc.card.v1"
id: "BPR-2114"
title: "Verify and close RFC-BPR-0124"
status: "In Progress"
rfcs: ["RFC-BPR-0124"]
depends_on: ["BPR-2112", "BPR-2113", "BPR-2574"]
closeout_for: ["RFC-BPR-0124"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0010-close-publish-response.md","draft_title":"Close Publish response"}
---

# BPR-2114: Verify and close RFC-BPR-0124

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0124](../../rfcs/RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for publishing a response and for Home afterwards.

## Intended verification

Judge every criterion on the composed application, including the live course's result as GitHub's own web interface shows it.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `91cce126bf211865298f58c79ba86e09bc2b077a`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** The result page of RFC-BPR-0145 is the preview: it shows the exact commit with its editable message and files, the commits to push, each reply as it will be posted, the ticked resolutions and review requests; Push and post replies is the one press, and a change to any of them after the press needs a new press. | Pending | Pending | Not implemented |
| **AC02:** With unpushed commits the push runs first and the replies are posted only after the hosted head is observed equal to the local head; a failed or refused push posts no reply. | Pending | Pending | Not implemented |
| **AC03:** The press makes one commit through the author's own Git, with their identity, signing and hooks, of exactly the files the workflow's runs changed and the author did not revert, with the message shown on the page; other changes in the worktree are left and named as not included; a refused commit or hook posts nothing. | Pending | Pending | Not implemented |
| **AC04:** A reply that fails leaves earlier replies posted and later ones unsent; resuming sends only the remainder; and after a lost answer nothing is sent again before GitHub is read, so no reply is posted twice. | Pending | Pending | Not implemented |
| **AC05:** No conversation is resolved unless the author ticked it; Re-request review is ticked by default for each reviewer whose review requested changes and review is requested only when ticked; no agent run changes either; and a held-back draft reply is not posted. | Pending | Pending | Not implemented |
| **AC06:** An item whose reply was posted is Done and returns only when the reviewer comments again. | Pending | Pending | Not implemented |
| **AC07:** A changes-requested pull request whose requesting reviewers have all been asked again since their reviews, with no conversation awaiting the author, reads Waiting on Home with a sentence naming who was asked; with one of those conditions missing it still reads Returned. | Pending | Pending | Not implemented |
| **AC08:** A review submission for another pull request completes while a response is being published, and each step shows as waiting, running, done, failed or not run. | Pending | Pending | Not implemented |
| **AC09:** On a frozen build, the owner accepts the result page as the preview, a completed response and a failed push. | Pending | Pending | Not implemented |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Judges RFC-BPR-0124 as amended; its checklist carries the amended AC01, AC03, AC05 and AC09. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).
