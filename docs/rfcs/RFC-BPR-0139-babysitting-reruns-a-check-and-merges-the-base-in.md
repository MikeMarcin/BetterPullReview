---
id: "RFC-BPR-0139"
title: "Babysitting reruns a check that did not finish, and merges the base in when that is all that is left"
status: "Proposed"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0002","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0068", "RFC-BPR-0069", "RFC-BPR-0138"]
---

# Babysitting reruns a check that did not finish, and merges the base in when that is all that is left

## Problem and grounded current behavior

The owner expects that "there's probably even some decisions we can safely
make non-agentically" ([note 1](assets/babysit-pr-v1/SOURCE_NOTES.md)). Two chores on a pull
request of one's own need no judgement and are done by hand today, in a
browser: pressing rerun on a check that timed out, and pressing Update
branch on an approved, green pull request that fell behind its base. The
reference does both, the second by rebasing ([note 2](assets/babysit-pr-v1/SOURCE_NOTES.md)).

BetterPullReview can do neither.

- The mutations the GitHub adapter has are listed in
  `review_mutation_operation`
  ([github_mutation_contract.hpp](../../src/adapters/github/src/github_mutation_contract.hpp)).
  Enabling and disabling auto-merge, marking ready and requesting reviewers
  are there. Rerunning a check and updating a branch from its base are not.
- [RFC-BPR-0068](RFC-BPR-0068-inspect-commit-checks.md) put
  "rerunning jobs" outside its pack. The product contract's non-goals
  include "merging, closing, or rebasing pull requests"
  ([product-contract.md](../architecture/product-contract.md#explicit-non-goals)).
- Every mutation is "an explicit gesture, written once through the
  application's review-mutation host under a one-shot user grant bound to
  the accepted pull request and the acting account"
  ([BPR-2329](../issues/60-done/BPR-2329-auto-merge-shown-and-controlled-on-the-overview.md)).
  An act taken while I am away has no gesture at the moment it happens.
- Home already knows the state that calls for the second chore:
  `queue_merge_state` has `behind`, and RFC-BPR-0098 words it "The base
  branch must be merged in first."

## Proposed behavior and boundaries

### An act, and the babysitting grant

An **act** is a write to GitHub that babysitting makes without a press at
the time. There are exactly two, both off until I turn them on for a
pull request in Babysitting options…: **Rerun checks** and **Merge the base
in**.

By default babysitting asks. With an act off, the raise it would have
prevented carries the same write as its one button
([the status RFC](RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md)).
The owner settled this for the base: "let's ask like Q1 said by default,
but yes we can have an option to allow it to auto merge base if branch
freshness is the only thing stopping the gated commit"
([note 5](assets/babysit-pr-v1/SOURCE_NOTES.md)).

Turning an act on is the gesture. It gives a **babysitting grant**: bound to
that pull request, the acting account and that one act, stated in words
where I turn it on ("BPR may rerun a failed check on this pull request, once
per check per commit"). The grant ends when I turn the act off, when
babysitting stops or ends, or when the profile's account changes. Paused
babysitting acts on nothing.

Every act follows the rules the auto-merge control follows:

- GitHub is read immediately before, and the act is sent only if every
  precondition still holds on that read.
- It is sent once. After a lost answer GitHub is read before anything is
  sent again, and an act is never sent twice.
- A refusal is recorded in words and raised; nothing is retried.
- Each act writes one activity log entry saying what was done and why, and
  one Standard diagnostic event with its outcome and no content.

Core decides whether an act is due, from the remembered and observed facts
and my setting. The host performs it.

### Rerun checks

The setting has three values: **Never** (the default), **Checks that did not
finish**, and **Any failed check, once**.

- A check that did not finish is a required check whose conclusion is timed
  out, cancelled, or a failure to start. Any failed check is a required
  check with any failing conclusion.
- A check is rerun at most once per head commit. A check that fails again
  is raised as Failing, saying it failed again after a rerun.
- A check that is also failing on the base branch's head is never rerun.
- While a rerun is in progress the failure is not raised, and the row says
  which check is being rerun.
- The rerun is the provider's own rerun of that check's failed jobs, where
  the host offers one and the account may use it. Where it does not, the
  act is unavailable for that check and the failure is raised as the first
  RFC of this pack defines.

### Merge the base in

When on, babysitting asks GitHub to update the pull request's branch with a
merge of its base, when all of these hold on a fresh read:

- GitHub reports the pull request behind a base that must be merged in
  first, and not conflicting;
- it is not a draft, the review decision is approved or no review is
  required, and every required check on the current head passed;
- the repository's rules do not dismiss approvals when new commits are
  pushed. When they do, or when that cannot be read, the act is not taken
  and the raise says why;
- no local draft associated with the pull request has commits that are not
  on the hosted branch.

So it acts only when being behind is the last thing in the way.

- It is a merge, never a rebase, and it names the head it expects, so a
  branch that moved in the meantime is left alone.
- At most once per base head, and at most 6 times in 24 hours for one
  pull request. Past that it raises Blocked and stops acting until I look.
- Afterwards the checks run again on the new head and nothing is raised
  unless one fails. With auto-merge on, GitHub then merges the pull request
  itself; BPR never does.
- An associated local draft is then behind the pull request. Its Feedback
  tab already says so
  ([RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md)),
  and the log entry names the merge commit.

### What babysitting never does

Whatever is turned on, babysitting does not merge or close a pull request,
push, force, rebase, resolve a conversation, reply, approve, dismiss a
review, request or remove a reviewer, change labels, the description or the
draft state, or switch auto-merge on or off. Those stay presses.

### Boundaries

- Both acts are decided without an agent, and no agent's answer can cause
  one ([the preparation RFC](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md)).
- This amends RFC-BPR-0068's boundary and the product contract's non-goals
  in the two places the [amendments](assets/babysit-pr-v1/AMENDMENTS.md) name, and adds a second
  kind of grant beside the one-shot one. Nothing else in them changes.
- Rerunning starts work on the repository's own runners under the
  repository's own workflow. BPR still runs no build, test or repository
  code itself.

The owner settled that Merge the base in asks by default and may be made
automatic when being behind is the only thing in the way (D05). The grant,
the rerun's three values, the remaining conditions and limits, and the never
list are proposals not confirmed: P06 to P09 in the
[decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Acceptance criteria

- **AC01:** Both acts are off for a newly babysat pull request; turning one on shows the grant's words; and with babysitting stopped, paused, ended or the account changed, no act is sent.
- **AC02:** With Checks that did not finish, a required check that timed out is rerun once and not raised while the rerun runs; a required check that failed with a failing conclusion is raised and not rerun; and with Never, nothing is rerun.
- **AC03:** A check that fails again after its rerun is raised as having failed again and is not rerun a second time on that commit; a check also failing on the base branch's head is never rerun.
- **AC04:** Where the host offers no rerun for a check or refuses the account, nothing is sent for it, the reason is recorded, and the failure is raised.
- **AC05:** Merge the base in is sent only when every listed condition holds on a read made immediately before; with any one missing (a conflict, a pending or failed required check, no approval, a draft, approvals dismissed on push or that rule unreadable, unpushed local commits) nothing is sent and the reason is raised or noted.
- **AC06:** The update is a merge that names the expected head; a head that moved between the read and the request leaves the branch unchanged; and no request that rebases or forces exists on this path.
- **AC07:** A second base head merges in once more; the same base head never twice; and a seventh update within 24 hours is not sent and raises Blocked.
- **AC08:** After a lost answer for either act, GitHub is read before anything is sent, and neither act is sent twice.
- **AC09:** Every act appears in the activity log with what was done and why, and as one Standard diagnostic event with no names, branches or logins.
- **AC10:** No code path of babysitting can send any operation in the never list; the review-mutation host refuses one presented under a babysitting grant.
- **AC11:** On `MikeMarcin/BPR-Test`, a babysat pull request with a check that timed out is rerun once, and an approved, green pull request behind its base is updated by a merge, each observed on GitHub through an independent read.
- **AC12:** On a frozen build, the owner accepts Babysitting options…, the grant's words and a log holding one rerun and one merge of the base.

## Proposed delivery

[The grant and the rerun](../issues/30-in-progress/BPR-2555-the-babysitting-grant-and-one-rerun-of-a-check.md),
[merging the base in](../issues/10-backlog/BPR-2556-merge-the-base-in-when-it-is-the-last-thing-in-the-way.md)
and [closeout](../issues/10-backlog/BPR-2557-close-rfc-0139.md) form the second
[milestone](plans/babysit-pr-v1/milestone-plan.json).
