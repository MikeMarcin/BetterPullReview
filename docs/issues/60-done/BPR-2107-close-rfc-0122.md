---
schema: "implement-rfc.card.v1"
id: "BPR-2107"
title: "Verify and close RFC-BPR-0122"
status: "Done"
rfcs: ["RFC-BPR-0122"]
depends_on: ["BPR-2105", "BPR-2106", "BPR-2571"]
closeout_for: ["RFC-BPR-0122"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0003-close-address-feedback.md","draft_title":"Close Address feedback and the Feedback area"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"core_address_feedback, qt_workbench_window_scale_100, qt_home_list_scale_100 and the composed entry and evaluation courses. A Returned item and an authored header offer entry. A manual press starts nothing. A matching eligible first-stage press evaluates once."}},{"criterion":"AC02","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"application_address_feedback_public_path and application_feedback_evaluation_desktop_public_path. The author reopens the associated draft or chooses a verified worktree. Wrong repository and branch are refused. Host identity is preserved."}},{"criterion":"AC03","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"core_address_feedback, six worktree cases and live BPR-Test #224. Same and ahead open. Behind and diverged show recovery. The local state and remote-tracking refs are unchanged."}},{"criterion":"AC04","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"core_feedback_items and the composed evaluation course. The drawer separates actionable conversations, summaries, waiting and resolved threads and required failures on the current head. A check has no reply."}},{"criterion":"AC05","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"application_address_feedback_public_path and live BPR-Test #224. An unchanged range is placed. A changed range keeps the reviewer’s lines with no guessed candidate position."}},{"criterion":"AC06","outcome":"pass","revision":"60b05d26cc5f30cd7839f656efdb4bf9a2bbb794","evidence":{"kind":"command","detail":"Composed refresh, resolution and private disposition checks, including BPR-Test #224. New reply appears on a returning item. Resolving removes the conversation. Fix persists locally and the remote review is unchanged."}},{"criterion":"AC07","outcome":"pass","revision":"2117ee17a999","evidence":{"kind":"observation","detail":"Frozen feedback-item-cards, session 2d1c5af48444aeb7841f14035f14d7a3, decision 8cc3f1d5. The owner accepted the area on the authored fixture one commit ahead."}}]
---

# BPR-2107: Verify and close RFC-BPR-0122

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0122](../../rfcs/RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

Acceptance assessment for Address feedback and feedback items.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` reviewed by the test account.

## Verification

The [verification record](../../verification/RFC-BPR-0122.md) covers the
implementation, owner verdict, refresh and real two-account exercise.

## Closeout checklist

RFC base: `91cce126bf211865298f58c79ba86e09bc2b077a`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A Returned row and the header of an authored pull request with the same facts offer Address feedback, and a pull request the account did not author offers none. Pressing it opens the workflow of RFC-BPR-0145 at the stage the core decides; with no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent, or no agent set up, opens the items and starts nothing. | core_address_feedback, qt_workbench_window_scale_100, qt_home_list_scale_100 and the composed entry and evaluation courses | Pass. A Returned item and an authored header offer entry. A manual press starts nothing. A matching eligible first-stage press evaluates once. | `60b05d26cc5f` |
| **AC02:** With an associated local draft, Address feedback opens it on Feedback. With none, it creates one only when the chosen worktree resolves to the pull request's head repository and has its head branch checked out, and nothing in the worktree changes. | application_address_feedback_public_path and application_feedback_evaluation_desktop_public_path | Pass. The author reopens the associated draft or chooses a verified worktree. Wrong repository and branch are refused. Host identity is preserved. | `60b05d26cc5f` |
| **AC03:** A local head equal to or ahead of the pull request's head is accepted and labelled; a head behind or diverged is a recovery task naming both commits, and BPR moves no branch and fetches nothing. | core_address_feedback, six worktree cases and live BPR-Test #224 | Pass. Same and ahead open. Behind and diverged show recovery. The local state and remote-tracking refs are unchanged. | `60b05d26cc5f` |
| **AC04:** Feedback lists one item per unresolved conversation whose latest comment is not the author's, one per changes-requested or commenting review with summary text, and one per required check that failed on the head, with Fix and Not from this change and no reply; conversations awaiting the reviewer are listed apart; resolved ones are only counted. | core_feedback_items and the composed evaluation course | Pass. The drawer separates actionable conversations, summaries, waiting and resolved threads and required failures on the current head. A check has no reply. | `60b05d26cc5f` |
| **AC05:** An item is placed on candidate lines only when the line mapping carries its lines there unchanged; otherwise it says the lines changed and shows the reviewer's lines, and no place is guessed. | application_address_feedback_public_path and live BPR-Test #224 | Pass. An unchanged range is placed. A changed range keeps the reviewer’s lines with no guessed candidate position. | `60b05d26cc5f` |
| **AC06:** A new comment on a dealt-with item returns it to the list marked as having a new reply; a conversation resolved on GitHub leaves the list; and choosing a disposition writes nothing to GitHub. | Composed refresh, resolution and private disposition checks, including BPR-Test #224 | Pass. New reply appears on a returning item. Resolving removes the conversation. Fix persists locally and the remote review is unchanged. | `60b05d26cc5f` |
| **AC07:** On a frozen build serving an authored pull request with review conversations and a matching worktree, the owner accepts Address feedback and the Feedback area. | Frozen feedback-item-cards, session 2d1c5af48444aeb7841f14035f14d7a3, decision 8cc3f1d5 | Pass. The owner accepted the area on the authored fixture one commit ahead. | `2117ee17a999` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Judges RFC-BPR-0122 as amended; its checklist carries the amended AC01 and AC04. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).
