---
id: "RFC-BPR-0116"
title: "A returning pull request says what changed, and whether a comment was addressed"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-11-10 from the agent-assistance-v1 pack, where it was RFC-DRAFT-0001","inspected_revision":"90785ae34aeccf63724b9e5e7a70446f89341ec5","milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"baseline":"a9663a706fd72061f60b615bd8e749ee0ddb66b5"}
depends_on: ["RFC-BPR-0009", "RFC-BPR-0094", "RFC-BPR-0101", "RFC-BPR-0102"]
---

# A returning pull request says what changed, and whether a comment was addressed

## Problem and grounded current behavior

When a pull request comes back to Needs me with new commits, the reviewer
re-reads it by hand to answer two questions: what changed since I looked, and
did the author deal with what I raised. The application knows the moment, and
offers Seen and Approve again for it
([BPR-2049](../issues/60-done/BPR-2049-seen-and-approve-again-for-an-approval-with-new-commits.md)),
but offers no help answering either question.

Core has named both questions since the first agent work and no surface asks
them. `agent_entry_point` lists `analyze_latest_upload` and
`evaluate_proposed_fix` among "the eight `docs/ux/ai-experience.md` names"
([agent_chat_scope.hpp](../../src/core/include/bpr/core/agent_chat_scope.hpp)),
and outside core nothing refers to either: every Agent tab send uses
`ask_about_selection`, `workshop_comment` or `ask_about_conversation`.

The nearest existing thing is asking about a conversation
([RFC-BPR-0094](RFC-BPR-0094-ask-the-agent-about-a-conversation.md)),
whose suggested prompts are "Summarize this conversation", "Is the concern
raised here right?" and "Draft a reply to this conversation". None of them
compares the conversation with the commits that followed it.

[RFC-BPR-0009](RFC-BPR-0009-defect-fix-verification-workflow.md) keeps
"author fix claims distinct from reviewer verification" and lists
"automatically claiming a defect is fixed or verified" as a non-goal. The
owner asked for these two entry points to get a surface
([notes 2 and 3](assets/agent-assistance-v1/SOURCE_NOTES.md)).

## Proposed behavior and boundaries

### What changed since my review

Where a pull request has commits newer than the reviewer's last submitted
review or last Seen, the pull request offers **What changed since my
review**: beside Seen and Approve again, and among the Agent tab's
suggestions. It is an agent control with the agent accent of
[RFC-BPR-0101](RFC-BPR-0101-agent-chat-conventions.md).

- A press sends one question through `analyze_latest_upload`. Its subject is
  the pull request, in the sense of
  [RFC-BPR-0102](RFC-BPR-0102-agent-questions-say-what-they-point-at.md),
  and the brief names both revisions: the head the reviewer last reviewed or
  marked Seen, and the current head.
- The answer is an ordinary Agent tab reply: what the new commits changed,
  which of the reviewer's own open conversations they touch, and what it
  could not determine. Its code references are links.
- When the earlier revision's material cannot be read (a rewritten branch
  whose earlier commits are gone, material that was never cached), the
  control is unavailable and says why. A summary of the whole pull request
  is never presented as what changed.
- It changes nothing: no Seen, no attention state, no GitHub write.

### Was this addressed

A review thread the reviewer has commented in offers **Was this addressed?**
when the pull request has commits newer than the reviewer's last comment in
it: among the thread's Ask agent prompts, and as its own control on the
thread.

- A press sends one question through `evaluate_proposed_fix`. Its subject is
  the conversation, exactly as `ask_about_conversation` takes one, and it
  needs no selection. The brief carries the thread, the lines it was
  attached to as they were when the reviewer commented and as they are at
  the current head, and any author reply.
- The answer leads with one of four words: addressed, partly, not addressed
  or cannot tell, and then the evidence with code references. It is shown as
  the agent's claim.
- It resolves no thread, changes no defect's disposition under RFC-BPR-0009
  and posts nothing. Drafting a reply from it is the existing explicit
  action.

Core today says `evaluate_proposed_fix` "acts on what the reviewer has
selected". This RFC changes that rule: it acts on a conversation. The same
entry point serves Check the fix on a local draft
([RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)).

### Each has its own prompt

Each of the two operations is briefed by a built-in prompt of its own in
Settings › Agents › Built-in prompts, with the editor, default,
version and Reset the other built-in prompts have, and stable purpose IDs
`review.latest-upload` and `review.proposed-fix`. Editing one changes no
other prompt. This follows the owner's request for self-review
([note 4](assets/agent-assistance-v1/SOURCE_NOTES.md)) and is a proposal here; see P02 in the
[decision record](assets/agent-assistance-v1/DECISIONS.md#decisions).

### Boundaries

Nothing starts either run but the reviewer's press. Opening, refreshing or
returning to a pull request launches no agent. Both are read-only runs under
the grants the Agent tab already has.

### Owner decisions of 2026-11-12

- P02 is settled: this action has one editable prompt of its own. Its
  instructions reach Claude as an inline `--append-system-prompt` and Codex
  `exec` as `developer_instructions`, pasted where unverified or switched off
  (RFC-BPR-0107's amendment of 2026-11-12).
- Its first answer is a fresh run (RFC-BPR-0101's amendment of 2026-11-12):
  no native session, nothing saved. It is one model call with no tools: the context it needs is in the request. Ask more on the answer promotes it into a
  resumed session whose first turn carries the answer.

### Implementation notes (2026-11-12)

- The earlier revision is the later of my last submitted review and my Seen,
  ordered by the pull request's commits. The change between it and the head
  is read from the review's own objects (the files that differ, each at both
  commits, compared with the review's diff engine) and carried in the
  request as unified text, at most 96 KiB and 64 files, the rest counted.
  Only the pull request's files are compared.
- Was this addressed? is offered on a review thread I commented in when the
  head differs from the commit my last comment there was written on. Its
  request carries the thread, my comment's lines at that commit and the
  thread's lines at the head (for a thread the fix made outdated, the same
  line numbers at the head, with context).
- Both run on `assistance_first_answer`: fresh, one tool-free Claude call
  (an agent without a tool-free mode runs the same request fresh with the
  Agent tab's tools and no scratch folder), with the action's own prompt as
  the system prompt and neither the review skill nor earlier Agent tab turns.
  The answer is shown in the Agent tab with Ask more; Was this addressed?'s
  lead word is shown above it as "Agent's claim: …".
- While the earlier revision cannot be read, the Pull Request menu item's
  words say why and the Agent tab shows the same reason where its suggestion
  would stand. Record: [verification](../verification/RFC-BPR-0116.md).

### Owner amendment (2026-11-13): comments absorb notes

The owner accepted [RFC-BPR-0127](RFC-BPR-0127-comments-absorb-notes.md) on 2026-11-13: one comment is Local, Draft or Published, private notes become Local comments (marked with a computer icon, "Only on this computer"), and the Notes tab goes. For this RFC: a Local comment is never asked "was this addressed"; Save as note reads Keep local (on the pull request). Every other obligation here stands; no acceptance criterion is rewritten, and the change is built and verified under RFC-BPR-0127.

### Owner amendment (2026-11-13): the Ask model

The owner chose the Ask model of [RFC-BPR-0128](RFC-BPR-0128-ask-quick-asks-three-scopes-reports-in-a-file-tab.md) on 2026-11-13: one Ask control at the pull request, a file and a thread listing the quick asks (macros with Quick ask ticked) filtered by context, Was this addressed? on any thread, a merge of main as one line, and a long answer read as a report in a file tab. For this RFC: Was this addressed? is offered on any review thread, not only one I commented in, and also on a file and on the pull request; its control leaves the thread's header for the thread's Ask; its claim is a chip in the thread's header. What changed answers as a report card and report. A merge of the base branch is one line wherever commits are listed. Every other obligation here stands; no acceptance criterion is rewritten, and the change is built and verified under RFC-BPR-0128.

### Owner amendment (2026-11-17): the past is read at the press

The owner, 2026-11-17: "Ideally fetching those historical things doesn't slow down our loading of the current state for reviewing", then "Put it off until you need it is probably the right lazy approach". Opening a returning pull request reads nothing of its earlier revision. What changed since my review is offered whenever the earlier reviewed (or Seen) head differs from the head; a press reads the change, fetching what the review lacks off the actor the review's own reads use, and then asks. AC02 is read as: when the earlier revision's material cannot be read, the press is refused on the Agent tab with that reason, and no answer labelled as what changed is sent; the control is no longer made unavailable in advance. Built and verified under [[BPR-2251]].

### Owner amendment (2026-12-08): Seen from Home's row menu too

The owner, 2026-12-08: "Let me mark a pr seen from home too. Right now I'm getting spammed by PRs I've reviewed that get new minor commits I don't care about like merge base." This narrows the owner's 2026-11-16 call that moved Seen off Home ("its dumb to put that on home, I'm going to look at the new commits from within the review"): Home's rows still carry no Seen button, but a queue row's menu offers Mark New Commits Seen, with ⇧⌘U (Ctrl+Shift+U) read by the list, exactly where the review offers Seen (`core::seen_offered`). It sends the review's own queue Seen for the head the row shows; nothing is submitted to GitHub. Whether a push that only merges the base branch should leave the row quiet without a Seen is an open design question, not decided here. Every other obligation here stands; no acceptance criterion is rewritten.

### Amendment (RFC-BPR-0141, recorded 2026-12-10 by [[BPR-2562]]): a babysat pull request's prepared answers

[RFC-BPR-0141](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md) (amendment [A6](assets/babysit-pr-v1/AMENDMENTS.md#a6-a-preparation-run-starts-without-a-press-at-the-time) of the babysit-pr-v1 pack): "Nothing starts either run but the reviewer's press" stands for the control it describes. Apart from it, on a babysat pull request babysitting may start the same question as a preparation run, within RFC-BPR-0141's budget, unless Agent preparation is off for that pull request; turning Babysit on is the press it originates from. A preparation run is the pressed question's run, read-only, writes nothing to GitHub, and its answer waits in the pull request. Opening, refreshing or returning to a pull request still launches no agent. Every other obligation here stands; no acceptance criterion is rewritten.

## Acceptance criteria

- **AC01:** What changed since my review is offered only when the pull request has commits newer than the reviewer's last review or Seen; a press sends `analyze_latest_upload` with both revisions named in the brief; and the reply's code references open as links.
- **AC02:** When the earlier revision's material cannot be read, the control is unavailable with that reason, and no whole-pull-request answer is labelled as what changed.
- **AC03:** Was this addressed? on a thread sends `evaluate_proposed_fix` with the conversation as its subject, with no selection required, and its brief carries the attached lines as they were and as they are.
- **AC04:** The answer leads with addressed, partly, not addressed or cannot tell and is shown as the agent's claim; the thread is not resolved, no defect's disposition changes and nothing is posted.
- **AC05:** Each operation is briefed by its own built-in prompt with its own editor, default, version and Reset; an edit reaches that operation's next brief and no other prompt.
- **AC06:** Opening, refreshing and returning to a pull request with new commits launches no agent, and neither operation writes to GitHub or changes attention state.
- **AC07:** On a frozen build serving a pull request with commits newer than a review and a commented thread, the owner accepts both controls and their answers.

## Proposed delivery

[What changed since my review](../issues/60-done/BPR-2073-what-changed-since-my-review.md),
[Was this addressed?](../issues/60-done/BPR-2074-was-this-addressed-on-a-thread.md) and
[closeout](../issues/60-done/BPR-2075-close-rfc-0116.md) form the first
[milestone](plans/agent-assistance-v1/milestone-plan.json).

## Closeout, 2026-11-16

Auto-Verified, delivered through
[RFC-BPR-0128](RFC-BPR-0128-ask-quick-asks-three-scopes-reports-in-a-file-tab.md)
on the owner's decision of 2026-11-16 to close it. Every criterion is
evidenced on [[BPR-2075]] and in the [verification](../verification/RFC-BPR-0116.md#closeout-2026-11-16).
