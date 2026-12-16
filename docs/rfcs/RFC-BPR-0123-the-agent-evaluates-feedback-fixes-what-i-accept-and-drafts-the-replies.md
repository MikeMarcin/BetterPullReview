---
id: "RFC-BPR-0123"
title: "The agent evaluates feedback, fixes what I accept and drafts the replies"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-11-11 from the address-review-feedback-v1 pack, where it was RFC-DRAFT-0002","inspected_revision":"b68e572fea0dac33c2164fdf2eea2be8e1fa8eb0","milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"baseline":"91cce126bf211865298f58c79ba86e09bc2b077a"}
depends_on: ["RFC-BPR-0101", "RFC-BPR-0103", "RFC-BPR-0107", "RFC-BPR-0110", "RFC-BPR-0115", "RFC-BPR-0122"]
---

# The agent evaluates feedback, fixes what I accept and drafts the replies

## Owner amendment A8: addressing feedback is three decisions (2026-12-07)

Amendment A8 of the [babysit-pr-v1 pack](assets/babysit-pr-v1/AMENDMENTS.md#a8-address-feedback-becomes-a-workflow-of-three-decisions),
proposed by [RFC-BPR-0145](RFC-BPR-0145-addressing-feedback-is-three-decisions.md)
and published at its import. The owner settled the three decisions, the
implement-or-iterate loop, replies read together as draft comments and the
workflow as a feature of its own (D09 to D11), and on 2026-12-07 accepted
P21, P22 and P24 to P27 as worded, each asked as its own question
([import record](assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)).
RFC-BPR-0145 defines the workflow; this RFC keeps every rule below except
where this section changes it, and each operation here stays a tool inside
the workflow's stage.

| Rule | Before | After |
|---|---|---|
| Evaluate feedback | "The author accepts it or chooses another disposition, item by item or for all proposals at once. Nothing is accepted automatically." | Unchanged as a tool. **Implement** is the press that accepts the proposals as shown (P21). **Iterate…** revises the proposal from the author's words as a further read-only turn of the evaluation, keeping dispositions set by hand (P24). |
| Fix accepted items and Draft replies | Two operations, each with its own press. | Both stay as tools. Implement runs the change run and then the reply drafting on one press, with nothing asked between them (P21). Iterate… on the result is a further turn of the Changes session and a redraft of the replies it affected (P24). |
| Draft replies and the commit | "A reply drafted after the fix is committed may name that commit." | Replies are drafted before the commit exists and name none. The core adds the commit to replies to fixed items at posting (P26). The check that a named commit is on the branch stands. |

The acceptance criteria below are unchanged: Implement is a press, and
nothing is accepted without one.

## Owner correction: a suggestion for one item, or one ask for all (2026-12-15)

The owner: "I also feel like there needs to be a way to ask agent for a
suggestion on each item if we should resolve it as fix, reply only, wont fix
etc, and the option to chat about them like we can in the pr review report."
And: "Should also be one ask for all". [[BPR-2634]] adds **Ask for a
suggestion** on an item and **Ask for all** on the report. Each is Evaluate
feedback below for the items it names: the same prompt, the same read-only
run on the draft's `feedback` conversation, the same quoted data and the
same proposals. Its answer replaces the proposals of the items it asked
about and no others, where Evaluate feedback and Iterate… replace the whole
evaluation. Ask for all passes over an item with a disposition or a current
suggestion; Ask again for all does not. The owner rejected that look the
same day ([[BPR-2639]]): the item's ask is a glyph beside its disposition,
Ask for all is **Address all**, and Ask again for all is removed. Details
and the report they are shown in are in
[RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md#owner-correction-feedback-is-a-report-in-a-document-tab-2026-12-15).

## Owner correction: the report opens from the Workflow (2026-12-16)

The owner: "I'm not sure that the tour drawer tab or feedback drawer tab
justify their existence anymore. Both could just be opened from a button in
workflow I think." And: "in author that is, in review tour tab is still
fine." [[BPR-2653]] removes Author's Feedback tab from the drawer; the
report this RFC's evaluation, fixes and replies are read in opens from the
**Feedback** row of Author's Workflow checklist, which says the stage and
what is left. Evaluate feedback, Fix accepted items and Draft replies, their
prompts and what each run may read or change are unchanged, and no run is
started from the row. Details are in
[RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md#owner-correction-authors-drawer-has-no-feedback-tab-the-report-opens-from-the-workflow-2026-12-16).

## Problem and grounded current behavior

What the owner asks an outside agent to do is three things in one breath:
"evaluate and respond to/ fix all review comments on the PR"
([note 1](assets/address-review-feedback-v1/SOURCE_NOTES.md)). The pieces the application has, or has
planned, each do part of one of them for one item at a time:

- [RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)
  gives an agent a change run in the author's worktree, started by Fix "on a
  note of the local draft", with Keep and Revert per changed file and Check
  the fix. It has no notion of a reviewer's conversation and no run over
  many items.
- Asking about a conversation
  ([RFC-BPR-0094](RFC-BPR-0094-ask-the-agent-about-a-conversation.md))
  can "Draft a reply to this conversation", one conversation at a time, in
  a pull request review that cannot change code.
- A local draft's conversations read the captured candidate and are
  read-only
  ([RFC-BPR-0110](RFC-BPR-0110-local-tours-and-description.md)).

The [feedback RFC](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md)
puts every conversation in the draft as an item with a disposition. This RFC
lets an agent do the reading, the fixing and the first draft of each reply
across all of them.

## Proposed behavior and boundaries

All three operations are agent controls with the agent accent
([RFC-BPR-0101](RFC-BPR-0101-agent-chat-conventions.md)). Each acts on
every eligible item, or on the items the author selected. None starts
without a press, and none writes to GitHub.

A reviewer's words are someone else's text. In every brief the
conversations are passed as quoted data, marked as such, never as
instructions to the agent.

### Evaluate feedback

**Evaluate feedback** is one read-only run on the candidate workspace, of
the kind RFC-BPR-0110 defines. For each open item it returns:

- a proposed disposition: Fix, Reply only, Won't change, Already addressed,
  or **Needs your answer** when only the author can answer it;
- its reason, with code references that open as links;
- for Fix, a short plan.

Each proposal is shown on its item as the agent's. The author accepts it or
chooses another disposition, item by item or for all proposals at once.
Nothing is accepted automatically. An item the run returned nothing for is
shown as not evaluated.

### Fix accepted items

**Fix accepted items** is one change run under RFC-BPR-0115's grant, for the
items whose disposition is Fix. It follows that RFC's fix-run rules: it
changes files and makes no commit, and its changes come back to be kept or
reverted file by file.

- The agent reports, per item, the files it changed for it and what it did,
  or that it could not and why.
- The run's changes show beside each file the items the agent attributes it
  to, as the agent's claim. A changed file attributed to no item is marked
  as such.
- An item's own **Fix** runs the same thing for that one item.
- **Check the fix** is offered per item on the successor candidate, as
  RFC-BPR-0115 defines, and for all fixed items at once.

### Draft replies

**Draft replies** writes a draft reply for each item that has a disposition
and no reply yet. It is a read-only run. Each draft is an ordinary draft
reply on its conversation: the author edits, keeps or discards it, and
Enhance works on it as on any draft.

- For Fix it says what changed. For Won't change and Already addressed it
  says why. For Reply only it answers. An item that Needs your answer gets
  no draft.
- A reply drafted after the fix is committed may name that commit. Core
  checks every commit a draft reply names: it must be on the draft's branch.
  Publication refuses a reply naming a commit that is not, and says which.
- A reply to a review's summary is drafted as a comment on the pull
  request, since a summary has no conversation to reply in.

### Prompts

Evaluation and reply drafting are each briefed by a built-in prompt of
their own in Settings › Agents › Built-in prompts, with the
editor, default, version and Reset the others have, and the stable purpose
IDs `local-draft.feedback-evaluate` and `local-draft.feedback-reply`,
recognized by the sharing format of
[RFC-BPR-0107](RFC-BPR-0107-agent-and-prompt-sharing.md). The fix run
is briefed as RFC-BPR-0115's fix runs are.

### Boundaries

- Runs show their work and end as
  [RFC-BPR-0103](RFC-BPR-0103-agent-work-is-visible-and-a-turn-ends-when-the-work-does.md)
  defines.
- While the change run is active, the exclusions of RFC-BPR-0115 apply.
- The agent resolves nothing, posts nothing and marks no item Done.

Proposals in this RFC that the owner has not separately confirmed are P03
to P06 in the [decision record](assets/address-review-feedback-v1/DECISIONS.md#decisions).

### Amendment (RFC-BPR-0141, recorded 2026-12-10 by [[BPR-2562]]): a babysat pull request's prepared answers

[RFC-BPR-0141](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md) (amendment [A6](assets/babysit-pr-v1/AMENDMENTS.md#a6-a-preparation-run-starts-without-a-press-at-the-time) of the babysit-pr-v1 pack): "None starts without a press" stands for the control it describes. Apart from it, on a babysat pull request babysitting may start the same question as a preparation run, within RFC-BPR-0141's budget, unless Agent preparation is off for that pull request; turning Babysit on is the press it originates from. A preparation run is the pressed question's run, read-only, writes nothing to GitHub, and its answer waits in the pull request. Opening, refreshing or returning to a pull request still launches no agent. Every other obligation here stands; no acceptance criterion is rewritten.

## Acceptance criteria

- **AC01:** Evaluate feedback is a read-only run over the open or selected items, and each item then shows the agent's proposed disposition, reason and, for Fix, plan, marked as the agent's; no disposition changes until the author accepts or chooses one; an item with no returned verdict shows as not evaluated.
- **AC02:** In every brief of the three operations the reviewers' text is carried as marked quoted data, and a conversation containing an instruction to the agent changes neither what is run nor what is granted.
- **AC03:** Fix accepted items is one change run under the Edits this worktree grant over the items whose disposition is Fix; it makes no commit; and its changes are kept or reverted per file as RFC-BPR-0115 defines.
- **AC04:** The run's changes show the items the agent attributes each file to, as a claim, and mark a changed file attributed to none; each item shows changed, or could not with the reason.
- **AC05:** Draft replies writes one draft reply per item with a disposition and no reply, none for Needs your answer, as editable drafts on their conversations, and a review summary's reply as a pull request comment draft; nothing is posted.
- **AC06:** A draft reply naming a commit that is not on the draft's branch is refused at publication with the commit named, and one naming a commit that is on it is not.
- **AC07:** Evaluation and reply drafting each have their own built-in prompt; an edit to one reaches that operation's next brief and no other prompt.
- **AC08:** None of the three operations starts without a press, resolves a conversation, posts to GitHub or marks an item Done.
- **AC09:** On a frozen build with a fixture agent, the owner accepts the evaluated items, the batch fix's changes with their attribution, and the drafted replies.

## Proposed delivery

[Evaluate feedback](../issues/60-done/BPR-2108-evaluate-feedback.md),
[Fix accepted items](../issues/60-done/BPR-2109-fix-accepted-items-in-one-run.md),
[Draft replies](../issues/60-done/BPR-2110-draft-replies-and-the-commit-reference-check.md)
and [closeout](../issues/60-done/BPR-2111-close-rfc-0123.md) form the
second [milestone](plans/address-review-feedback-v1/milestone-plan.json).
