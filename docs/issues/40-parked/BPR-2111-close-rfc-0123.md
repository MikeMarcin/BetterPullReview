---
schema: "implement-rfc.card.v1"
id: "BPR-2111"
title: "Verify and close RFC-BPR-0123"
status: "Parked"
rfcs: ["RFC-BPR-0123"]
depends_on: ["BPR-2108", "BPR-2109", "BPR-2110"]
closeout_for: ["RFC-BPR-0123"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0007-close-agent-feedback-work.md","draft_title":"Close the agent's feedback work"}
parked_on: "human-review"
---

# BPR-2111: Verify and close RFC-BPR-0123

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0123](../../rfcs/RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for evaluation, the batch fix and reply drafting.

## Intended verification

Judge every criterion on the composed application with an installed agent as well as the fixture agent.

## Closeout checklist

RFC base: `91cce126bf211865298f58c79ba86e09bc2b077a`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Evaluate feedback is a read-only run over the open or selected items, and each item then shows the agent's proposed disposition, reason and, for Fix, plan, marked as the agent's; no disposition changes until the author accepts or chooses one; an item with no returned verdict shows as not evaluated. | The evaluation desktop course uses an associated Git worktree. Proposals stay separate from the author’s decisions. See [[BPR-2108]]. | Pass (fixture) | `e4a1a15a8` |
| **AC02:** In every brief of the three operations the reviewers' text is carried as marked quoted data, and a conversation containing an instruction to the agent changes neither what is run nor what is granted. | The evaluation, fix and reply courses quote reviewer instructions as data. They leave the operation and grant unchanged. | Pass (fixture) | `e4a1a15a8`, `70644ee26`, `f2ce697af` |
| **AC03:** Fix accepted items is one change run under the Edits this worktree grant over the items whose disposition is Fix; it makes no commit; and its changes are kept or reverted per file as RFC-BPR-0115 defines. | Implement started one worktree run over the three selected items. The head did not move. Revert removed the newly created file. See [[BPR-2109]]. | Pass (fixture) | `70644ee26` |
| **AC04:** The run's changes show the items the agent attributes each file to, as a claim, and mark a changed file attributed to none; each item shows changed, or could not with the reason. | Core attribution and the desktop course distinguish observed files from the agent’s claims and retain an explanation for an item it could not fix. | Pass (fixture) | `70644ee26` |
| **AC05:** Draft replies writes one draft reply per item with a disposition and no reply, none for Needs your answer, as editable drafts on their conversations, and a review summary's reply as a pull request comment draft; nothing is posted. | The survival and result courses verify unsent editable replies on the conversations and a review reply in the composer. Drafts survive restart. See [[BPR-2110]]. | Pass (fixture) | `f2ce697af` |
| **AC06:** A draft reply naming a commit that is not on the draft's branch is refused at publication with the commit named, and one naming a commit that is on it is not. | The core accepts a commit on the branch. The publication check refuses an unknown or unrelated commit and names it. | Pass (fixture) | `f2ce697af` |
| **AC07:** Evaluation and reply drafting each have their own built-in prompt; an edit to one reaches that operation's next brief and no other prompt. | The launch, migration and Settings checks separate the evaluation and reply prompts and deliver the edit only to the intended operation. | Pass (fixture) | `e4a1a15a8`, `f2ce697af` |
| **AC08:** None of the three operations starts without a press, resolves a conversation, posts to GitHub or marks an item Done. | The desktop courses require a press. Implement can chain drafts after the fix. No operation submitted a reply, resolved a thread or marked it Done. | Pass (fixture) | `e4a1a15a8`, `70644ee26`, `f2ce697af` |
| **AC09:** On a frozen build with a fixture agent, the owner accepts the evaluated items, the batch fix's changes with their attribution, and the drafted replies. | The owner accepted the evaluation, attribution and reply surfaces in session 92dd4a6f11ae6a648440fb4f7d2d7d7e. See [[BPR-2110]]. | Owner accepted | `2832b15ac` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Judges RFC-BPR-0123 as amended; its criteria are unchanged. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Verification on 2026-12-13

The evaluation, fix, reply survival and result courses passed again on macOS. The installed-agent sample still needs a disposable worktree. RFC-BPR-0123 also depends on RFC-BPR-0115, whose history review is open.

The installed-agent exercise can spend provider usage. The guide uses
a separate live profile at `06ef6b826` and disposable test data. Its
launcher passed the self-test and offscreen startup check. No installed
agent was asked. The guide is active as `3a2fd1a6-47fb-4ec7-ac06-ce8224b35a03`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/installed/state`. Enter no credentials in the guide.
