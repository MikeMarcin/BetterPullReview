---
schema: "implement-rfc.card.v1"
id: "BPR-2114"
title: "Verify and close RFC-BPR-0124"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: ["BPR-2112", "BPR-2113", "BPR-2574"]
closeout_for: ["RFC-BPR-0124"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0010-close-publish-response.md","draft_title":"Close Publish response"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The result preview covers message and file edits, push and posts. A changed plan requires another press. See [[BPR-2112]]. The desktop preview fixes the files, commit message, push, replies, resolutions and requests. A changed plan needs another press."}},{"criterion":"AC02","revision":"6adcb33fea9677e4fc008c87ccfbb3cc2c234c41","outcome":"pass","evidence":{"kind":"command","detail":"The Release run on BPR-Test #256 observed the new hosted head before posting. The refusal path stopped at push. See [[BPR-2112]], [[BPR-2574]]. The live run on BPR-Test #256 observed one new commit followed by two replies, no resolutions and a review request only to MikeMarcinTest. The response contract and the live course on BPR-Test #221 confirm the hosted head before replies. The refused push sent no replies."}},{"criterion":"AC03","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The Git course kept unrelated staged work intact, ran hooks and refused a failed commit. The independent read on #256 found one new commit with the expected files. See [[BPR-2112]]. The author Git contract commits only the included paths, preserving unrelated staged changes. Refused commits stop publication."}},{"criterion":"AC04","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"Failed and lost replies stop the journal. Observation precedes a retry and the next send skips confirmed replies. Reopening interrupted work retained both reply IDs. See [[BPR-2112]]. The response and two-window courses cover a failed reply, readback after a lost answer and a retry that cannot duplicate a write."}},{"criterion":"AC05","revision":"6adcb33fea9677e4fc008c87ccfbb3cc2c234c41","outcome":"pass","evidence":{"kind":"command","detail":"Only MikeMarcinTest was asked again on #256. Both conversations stayed open. The selection and hold cases also checked that agent work cannot opt in. See [[BPR-2112]], [[BPR-2574]]. The live run on BPR-Test #256 observed one new commit followed by two replies, no resolutions and a review request only to MikeMarcinTest. The desktop course verifies the requested reviewer, skipped draft and ticked resolutions. Readback reports octo-reviewer."}},{"criterion":"AC06","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"Publishing marks the answered item Done. A later comment reopens it. See [[BPR-2112]]. The posted items leave Feedback and the held reply remains available. A new reviewer comment reopens the item."}},{"criterion":"AC07","outcome":"pass","revision":"ba013ab7cd281a14967b1e07f0170750855b9ee3","evidence":{"kind":"command","detail":"Home shows Waiting with the names when all requesters have been asked again and no item needs the author. The negative cases stay Returned. See [[BPR-2113]]. Eight checks passed including core_home_next_move, github_paged_read, application_home_next_move_public_path and both Waiting public paths. Home names the reviewers, requires a strictly later individual request for each and gives an outstanding thread precedence. Owner adopted P09 in decision f5924261-0fb3-4a99-a647-c8189bf6a178."}},{"criterion":"AC08","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The other window completed its own review while the response ran. The plan distinguishes skipped steps from failures. See [[BPR-2112]]. The two-window course submits an unrelated review while publication is running. The desktop course preserves the completed steps under the next plan."}},{"criterion":"AC09","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"observation","detail":"The owner accepted the result preview, the completed response and the push refusal on frozen builds. See [[BPR-2112]]. The owner accepted the plan, successful publication and refused push on the three recorded frozen candidates. All fingerprints and revisions matched."}}]
---

# BPR-2114: Verify and close RFC-BPR-0124

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0124](../../rfcs/RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for publishing a response and for Home afterwards.

## Intended verification

Judge every criterion on the composed application, including the live course's result as GitHub's own web interface shows it.

## Closeout checklist

RFC base: `91cce126bf211865298f58c79ba86e09bc2b077a`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** The result page of RFC-BPR-0145 is the preview: it shows the exact commit with its editable message and files, the commits to push, each reply as it will be posted, the ticked resolutions and review requests; Push and post replies is the one press, and a change to any of them after the press needs a new press. | The result preview covers message and file edits, push and posts. A changed plan requires another press. See [[BPR-2112]]. | Pass | `0d4b65854` |
| **AC02:** With unpushed commits the push runs first and the replies are posted only after the hosted head is observed equal to the local head; a failed or refused push posts no reply. | The Release run on BPR-Test #256 observed the new hosted head before posting. The refusal path stopped at push. See [[BPR-2112]], [[BPR-2574]]. | Pass | `0d4b65854`, `6adcb33fe` |
| **AC03:** The press makes one commit through the author's own Git, with their identity, signing and hooks, of exactly the files the workflow's runs changed and the author did not revert, with the message shown on the page; other changes in the worktree are left and named as not included; a refused commit or hook posts nothing. | The Git course kept unrelated staged work intact, ran hooks and refused a failed commit. The independent read on #256 found one new commit with the expected files. See [[BPR-2112]]. | Pass | `0d4b65854` |
| **AC04:** A reply that fails leaves earlier replies posted and later ones unsent; resuming sends only the remainder; and after a lost answer nothing is sent again before GitHub is read, so no reply is posted twice. | Failed and lost replies stop the journal. Observation precedes a retry and the next send skips confirmed replies. Reopening interrupted work retained both reply IDs. See [[BPR-2112]]. | Pass | `0d4b65854` |
| **AC05:** No conversation is resolved unless the author ticked it; Re-request review is ticked by default for each reviewer whose review requested changes and review is requested only when ticked; no agent run changes either; and a held-back draft reply is not posted. | Only MikeMarcinTest was asked again on #256. Both conversations stayed open. The selection and hold cases also checked that agent work cannot opt in. See [[BPR-2112]], [[BPR-2574]]. | Pass | `0d4b65854`, `6adcb33fe` |
| **AC06:** An item whose reply was posted is Done and returns only when the reviewer comments again. | Publishing marks the answered item Done. A later comment reopens it. See [[BPR-2112]]. | Pass | `0d4b65854` |
| **AC07:** A changes-requested pull request whose requesting reviewers have all been asked again since their reviews, with no conversation awaiting the author, reads Waiting on Home with a sentence naming who was asked; with one of those conditions missing it still reads Returned. | Home shows Waiting with the names when all requesters have been asked again and no item needs the author. The negative cases stay Returned. See [[BPR-2113]]. | Pass | `ba013ab7c` |
| **AC08:** A review submission for another pull request completes while a response is being published, and each step shows as waiting, running, done, failed or not run. | The other window completed its own review while the response ran. The plan distinguishes skipped steps from failures. See [[BPR-2112]]. | Pass | `0d4b65854` |
| **AC09:** On a frozen build, the owner accepts the result page as the preview, a completed response and a failed push. | The owner accepted the result preview, the completed response and the push refusal on frozen builds. See [[BPR-2112]]. | Owner accepted | `0d4b65854` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Judges RFC-BPR-0124 as amended; its checklist carries the amended AC01, AC03, AC05 and AC09. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Direct closeout on 2026-12-13

I checked the composed workflow and the GitHub result again after
`6adcb33fe`. In the first runs a change of head could orphan an
approved thread reply. A background refresh could then interrupt the
second post. The host now preserves the thread and revision across
the approved push and lets publication finish its own observation
before refreshing. The restart test checks for a stopped journal
with both reply identities intact.

On [BPR-Test #256](https://github.com/MikeMarcin/BPR-Test/pull/256)
the tests-off Release application used the opt-in live driver and
the fixture agent. GitHub's page showed the reply citing `68d9190`
and the request to MikeMarcinTest. The independent read confirmed
the parent `47d96cb`, the changed files, one author reply on each
original comment, two open conversations and one requested reviewer.
The driver closed the pull request and removed its branch.
The earlier incomplete attempts supply no passing evidence.

The 15 focused tests cover the response, its stored state, the
composed desktop and adjacent workflows. The Home cases and adopted
Waiting wording are recorded on [[BPR-2113]]. The frozen decisions
and negative publication cases are recorded on [[BPR-2112]].
