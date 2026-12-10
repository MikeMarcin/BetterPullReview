---
id: "RFC-BPR-0144"
title: "A raise comes with its status and one button: the write itself, or the decision that is waiting"
status: "Proposed"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0007","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0069", "RFC-BPR-0115", "RFC-BPR-0122", "RFC-BPR-0138", "RFC-BPR-0139", "RFC-BPR-0141", "RFC-BPR-0145"]
---

# A raise comes with its status and one button: the write itself, or the decision that is waiting

## Problem and grounded current behavior

The owner, asked whether babysitting should ever fix, push or reply by
itself ([note 5](assets/babysit-pr-v1/SOURCE_NOTES.md)):

> for the first version it should never do it by itself, but it should come
> with obvious notifcations that you need to take action and simple easy
> (ideally one-button) ways to address the issue. It should not be asking me
> for every little quibble I want only one significant decision to make for
> most common issues. What I'm trying to replace is the attended manual loop
> where I would go to an agent in my terminal, ask it what the status of the
> PR is and ask it to address any issues.

That loop is two sentences to an agent. The route planned inside
BetterPullReview is a press at every step, each step its own adopted rule:

- **Evaluate feedback**, then accept each proposal: "Nothing is accepted
  automatically"
  ([RFC-BPR-0123](RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md)).
- **Fix accepted items**, then Keep or Revert file by file; a fix run makes
  "no commit, push or branch
  change"
  ([RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)).
- **Commit…**, on the author's press
  ([RFC-BPR-0114](RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md)).
- **Draft replies**, then **Publish response…**, whose preview is pressed and
  which "makes no commit"
  ([RFC-BPR-0124](RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md)).

Each rule is right for someone working through a review by hand. Together
they are nine presses for the commonest case, most of them quibbles. And as
this pack first stood, a raise said what was wrong and left the rest to
those presses.

This pack's first answer made the whole response one press of a babysitting
button. The owner corrected it twice ([notes 6 and 7](assets/babysit-pr-v1/SOURCE_NOTES.md)): "I
think maybe only one press was taken too literal", and "this address
feedback workflow is something that belong as a first class feature and
probably not shoehorned in". So the response is
[its own RFC](RFC-BPR-0145-addressing-feedback-is-three-decisions.md),
three decisions long, and works without babysitting. This RFC is what
babysitting adds: the status, the one button, and being told when a
decision is waiting.

## Proposed behavior and boundaries

### Status: the first sentence of the loop

A babysat pull request has a **status**, opened from its mark on Home, from
a raise's notification and from the Pull Request menu. It is what the
terminal agent would have answered:

- **Where it stands:** its move, its checks, who has reviewed and who is
  awaited, how the branch stands to its base, and where its response
  stands: a proposal ready, changes and replies ready to publish, or
  published and waiting on someone. From observed facts.
- **What is wrong**, when it is raised, with what the agent found: the
  prepared answers, condensed, each shown as the agent's claim and opening
  in full.
- **What the button will do**, in a line.
- **One primary button.**

**Check now** reads the pull request at once. The status is assembled by
the core from facts and prepared answers; no further agent run writes it.

### One button per raise

| Raise | What the status says | The button |
|---|---|---|
| Failing: a required check did not finish, or the agent says flaky or unrelated | Which check, and the verdict | **Rerun** |
| Failing: the agent says this change caused it, or there is no answer | The check and the diagnosis | **Fix the failure** |
| Returned | The proposal in a line per disposition, and how many questions need my answer | **Address feedback** |
| A proposal or a result is waiting for me | What is ready: "3 files changed, 7 replies drafted" | **Address feedback**, opening on it |
| Blocked: behind a base that must be merged in | What merging it in will cost: checks run again; an approval dismissed, where the repository does that | **Merge the base in** |
| Blocked: conflict | The files that conflict | **Open the conflict**: the local draft, at RFC-BPR-0115's Merge target in |
| Still waiting | Who, and for how long | **Ask again**: re-request their review |
| Ready | Approvers and checks | **Open on GitHub**; merging stays outside BetterPullReview |
| Not watched | Why | **Check now** |

Rerun, Merge the base in and Ask again are each one write to GitHub, sent
once under the ordinary one-shot grant of a press, on a fresh read, with
the rules [the acts RFC](RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md)
gives the two acts. A press has no daily limit, and Merge the base in when
pressed does not refuse over a dismissed approval: the status says it will
happen, and the press is my answer.

### The response is handed to Address feedback

Address feedback and Fix the failure are the first decision of
[the workflow](RFC-BPR-0145-addressing-feedback-is-three-decisions.md),
and open it at its current stage. Babysitting adds three things to it and
takes no decision in it.

- **The proposal is usually there already**, because the evaluation was
  [prepared](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md).
  The press opens onto it.
- **I am told when a decision is waiting.** When a run of the workflow
  ends on a babysat pull request while I am not looking at it, that is a
  raise: "#128: 3 files changed and 7 replies drafted, ready for you to
  publish". It opens the stage that is waiting. This is how babysitting
  directs me to the replies.
- **The worktree is asked about early.** Turning Babysit on for a pull
  request with no associated local draft offers once to say where the
  branch is checked out
  ([RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md)).
  Without one, the buttons that need none still work.

Babysitting never presses Implement, Iterate or Push and post replies. A
published response makes the row Waiting as RFC-BPR-0124 defines, and that
is quiet.

### Obvious

- A raise's notification says what is wrong in the pull request's own
  words ("#128: alice requested changes; build-linux failed"), and
  activating it opens the status. No write is offered from the notification
  itself.
- The number of babysat pull requests raised and not yet looked at is shown
  on the application's icon and its menu bar or tray item until I look.
- A raised babysat row on Home shows its button on the row, always, not on
  hover.
- A raise is not repeated while its reason stands.

### Boundaries

- Nothing here happens without a press. The only writes babysitting makes
  by itself remain the two acts, where I turned them on.
- Every agent run but the prepared ones, every change to my files and
  everything an agent wrote that reaches GitHub is a decision of the
  workflow's, made by me on a page that shows it. The product contract's
  "Automatically publishing AI output" is untouched.
- No force push, rebase, merge of the pull request, approval or resolution.

The owner asked for the obvious notification, the simple button and few
decisions (D04), and for the response to be the workflow's three (D09 to
D11). Which button a raise gets and how babysitting tells me a decision is
waiting are proposals: P20, P23 and P28 in the
[decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Acceptance criteria

- **AC01:** A babysat pull request's status opens from its Home mark, a raise's notification and the Pull Request menu, and states where it stands including where its response stands, what is wrong with the agent's claims marked as such, what the button will do and exactly one primary button; Check now reads the pull request at once; and no agent run starts to produce the status.
- **AC02:** For each row of the button table, a fixture raise with those facts shows that button and no other as primary, decided by the core.
- **AC03:** Rerun, Merge the base in and Ask again each send one write under a one-shot grant on a fresh read and never twice after a lost answer; and a pressed Merge the base in whose status said an approval would be dismissed is sent.
- **AC04:** Address feedback and Fix the failure on a raise open the workflow at its current stage, onto a prepared evaluation where there is one, and Open the conflict opens the local draft at Merge target in; none of them writes to GitHub.
- **AC05:** A run of the workflow that ends on a babysat pull request while I am not looking at it raises once, says what is ready and opens that stage; one that ends while I am looking at it raises nothing.
- **AC06:** Babysitting starts no Implement, Iterate or publication, and a published response that makes the row Waiting raises nothing.
- **AC07:** Turning Babysit on for a pull request with no associated local draft offers the folder once, and without one Rerun, Merge the base in, Ask again and Check now still work.
- **AC08:** A raise's notification says what is wrong, opens the status and offers no write; the count of raised, unseen babysat pull requests shows on the application's icon and its menu bar or tray item and clears when I look; and a raised row shows its button without hover.
- **AC09:** On a frozen build with the fixture agent, the owner accepts the status, the button on a raised row, a raise that opens a proposal and a raise that opens changes and replies ready to publish.

## Proposed delivery

[Status and the one-write buttons](../issues/30-in-progress/BPR-2567-status-and-the-one-write-buttons.md),
[the hand-off to Address feedback](../issues/10-backlog/BPR-2568-a-raise-hands-the-response-to-address-feedback.md)
and [closeout](../issues/10-backlog/BPR-2569-close-rfc-0144.md) form the
last two babysitting [milestones](plans/babysit-pr-v1/milestone-plan.json).
