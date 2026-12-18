---
id: "RFC-BPR-0145"
title: "Addressing feedback is three decisions: take it up, implement or iterate, then push and post"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0008","inspected_revision":"1469e64e152b56018158513599ce24921b7406b2","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"amends":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0124"],"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0114", "RFC-BPR-0115", "RFC-BPR-0122", "RFC-BPR-0123", "RFC-BPR-0124"]
---

# Addressing feedback is three decisions: take it up, implement or iterate, then push and post

## Owner correction: Implement is never a dead button, and Return in an answer keeps the place (2026-12-18)

The owner went through a real pull request's feedback, eight points from the
reviewer:

> I addressed all of them even the ones that had the yellow box that says it
> needs my answer. Which by the way when I hit enter in that box it scrolled
> me back to the top which was annoying. But all eight are either fix or
> reply only And the implement button is disabled, not clickable. So I'm
> stuck. As far as I can tell, there's nothing I can do to actually address
> this feedback

Nothing about the eight items held it. Whether Implement could be pressed was
worked out in the window from the fix run's availability alone, and its
reason was only a tooltip. [[BPR-2683]] changes this:

- **The core decides Implement.** `core::decide_feedback_implement`
  (`bpr/core/feedback_implement.hpp`) takes the items, the evaluation, the
  items already answered and what the host says of a run, and returns whether
  a press may be made, what it would accept, fix and reply to, and when it
  may not, the reason in plain words, the items in the way and the one action
  that mends it. The window shows that and decides nothing.
- **A capture that is behind holds no feedback fix.** RFC-BPR-0115 starts a
  change run only when no refresh is pending. A feedback fix is briefed from
  the reviewers' words, not from the capture, and its run records the
  worktree as it is when it starts, as every change run does. The report
  offers no Refresh, and before [[BPR-2674]] a pull request's capture did
  not follow its worktree at all, so a pending refresh only held Implement
  with nothing to do about it. `decide_change_run` no longer blocks
  `fix_feedback` on `RefreshPending`. Every other kind of change run still
  waits for the refresh.
- **Nothing to fix is not nothing to do.** With every item decided by hand
  and none of them Fix, Implement drafts the replies, and what would hold a
  fix run (the branch behind its pull request, no agent that can change
  files) does not hold it.
- **Whenever Implement cannot be pressed, a line over its row says why.** In
  the attention amber, with what to do: "Nothing to implement yet: 3 items
  have no disposition. Choose Fix, Reply only or another answer on each, in
  its top right corner. Undecided: …" names the first three and counts the
  rest, and **Go to the first** scrolls to the first of them and puts the
  keyboard on its disposition; a branch behind its pull request says the
  recovery's words and offers **Fetch and Update** there; the host's own
  reason for a fix run that cannot start is said as it is. The tooltip says
  the same and is never the only place.
- **Return in an answer's field keeps the answer and the place.** The field
  is one line, as Iterate…'s is, so Return keeps the answer and so does
  Shift+Return: there is no line to break. Under a kept answer one quiet line
  says it is kept, and while the item has no disposition, that Implement
  passes over it until it has one. The report's cards are rebuilt when an
  answer or a disposition is kept; the rebuild now carries what I hold
  (RFC-BPR-0136): the item I am in, or else the first in view, stays where it
  was on the page, the keyboard goes back to the same control of the same
  item, and an answer being typed keeps its words, cursor and selection and
  is not committed by the rebuild.

## Owner correction: the stages are read in a report tab (2026-12-15)

The owner: "for address feedback I'm finding the drawer super constraining,
I have to scroll forever to get to the bottom, I think it needs to move to a
document tab report style. I also feel like there needs to be a way to ask
agent for a suggestion on each item if we should resolve it as fix, reply
only, wont fix etc, and the option to chat about them like we can in the pr
review report." And: "Should also be one ask for all". [[BPR-2634]] moves
the strip, its three decisions, the items and the response from Author's
drawer into the **Feedback on #N** report tab; the drawer's Feedback tab
keeps a summary and **Open Feedback Report**. The three decisions, their
order and what each may do are unchanged. Two presses are added that are
not decisions and move no stage by themselves beyond what an evaluation
already does: **Ask for a suggestion** on one item and **Ask for all**
beside the counts, each a read-only evaluation of the items it names whose
answer joins the proposal instead of replacing it; and **Chat** on an item,
the review report's item chat. Iterate… still revises the whole proposal.
([[BPR-2639]], the owner's rejection of that look: the item's ask is a glyph
beside its disposition, Ask for all is **Address all**, and the report's tab
is Author's alone.)
The full correction is in
[RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md#owner-correction-feedback-is-a-report-in-a-document-tab-2026-12-15).

## Owner correction: the stage is said in the Workflow, not in a drawer tab (2026-12-16)

The owner: "I'm not sure that the tour drawer tab or feedback drawer tab
justify their existence anymore. Both could just be opened from a button in
workflow I think." And: "in author that is, in review tour tab is still
fine." [[BPR-2653]] removes Author's Feedback tab from the drawer. The
summary it kept is a **Feedback** row of Author's Workflow checklist: the
stage by the names this RFC gives it (The feedback, The proposal, Changes
and replies, Published), how many items are to answer and how many are
undecided, a recovery task under it, and **Open Feedback Report**. The
three decisions, their order and what each may do are unchanged, and are
still made in the report. The full correction is in
[RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md#owner-correction-authors-drawer-has-no-feedback-tab-the-report-opens-from-the-workflow-2026-12-16).

## Owner correction: the fix run is a session in the report's chats (2026-12-17)

The owner: "When we actually go to address feedback with the agent it seems
like I have no visibility into what it's doing. This should start a session
in the chats drawer so I can follow the transcript." [[BPR-2663]]: the run
that changes the worktree (Implement, Fix accepted items, an item's Fix,
Iterate… on the result) is a turn of the draft's **Changes session**
(RFC-BPR-0115), and that session is one of the chats in the drawer beside
the Feedback report, named **Changes to this worktree**. A fix run that
starts with the report in front opens the drawer on it: the running turn
says what was asked, with the live line and helper rows every chat's running
turn has, and **Stop**, which is the report's Stop. Ended, the turn holds
the agent's account, without the block the report reads. Close comes back to
the list, where the session is the first row ("Changing files…" while a run
goes, "Run finished" for one not read yet, and how many runs it holds); the
row opens it again. The session is read there and written from the report,
so it has no composer. Asking for a suggestion, Address all, Check the fix
and Draft replies are questions, not runs that change the worktree: they are
no turn of the session and open nothing. The three decisions, their order
and what each may do are unchanged. `core::change_session_chat` decides the
session's turns, its row and which run reveals it; the change host's
projection names the agent; `qt::change_session_chat` presents it with the
shared chat header and transcript.

## Owner correction: a fix run shows what it came to, and a branch behind its pull request is recovered first (2026-12-17)

The owner merged main into the pull request with GitHub's button, then ran a
real fix. All that showed afterwards was a red line under **Commit 0 Files**:
"Push refused: … has commits this branch does not. Nothing was sent; nothing
is forced."

> I have no idea what it was trying to push or what it changed I never got to
> see any work product of addressing the feedback to fix. Nothing is in this
> update or chat or the feedback report tab just a black hole of visibility. I
> hate that.

No push had been tried. That line was This update's standing banner for a
branch GitHub's is ahead of, worded as a refusal. And a fix run that does not
start (the worktree could not be recorded: more than 4,096 branches and tags,
or Git not answering) set a failure that no surface showed, because every
surface showed a run only while it ran or once it ended. [[BPR-2664]] changes
this:

- **A branch its pull request is ahead of starts no fix.** The core's
  `decide_change_run` blocks `fix_feedback` on `PullRequestAhead` (GitHub's
  branch is behind, diverged or at a tip the worktree lacks), and the host
  reads GitHub's branch again before it records the worktree, so a pull
  request that moved since the window looked is caught too. Implement, Fix
  accepted items, an item's Fix and Iterate… are unavailable and say why.
- **Fetch and Update first.** Where the branch only lacks commits, the
  report's head and This update, under its standing line, offer **Fetch and Update**: the
  fetch and fast-forward of [[BPR-2633]], on the associated worktree, and the
  worktree row offers it beside Open. Uncommitted changes, a failed fetch, an
  unfinished merge and diverged history are each refused by name with what to
  do next, and the worktree is left as it was. Diverged history is not
  merged: the author's worktree commands stay fast-forward only, never a
  merge commit, a reset, a stash or a force.
- **The standing is said as a standing.** This update says "#N has commits
  this branch does not. Fetch and Update before pushing. Nothing was sent;
  nothing is forced." and keeps "Push refused" for a push that was pressed
  and refused.
- **A run that does not start says so.** The host's projection carries
  `Refused` and the reason in BetterPullReview's own words (Git's own reason
  where Git gave one); the report's card shows "The run did not start", the
  refusal is kept as a turn of the Changes session, and Implement's pending
  Draft replies is let go. No item of such a run is recorded.
- **What the run came to.** Above the changed files the report says the
  result: "The run changed no file and made no commit.", the agent's own
  reason, and each item the run was asked with what came of it. The run's
  turn in the Changes session ([[BPR-2663]]) says the same under the agent's
  account. Once the host no longer holds the run, the report says it from
  what the draft keeps ("The last fix run changed …").
- **A worktree with many refs still runs.** Past 4,096 branches and tags the
  record keeps their count and one SHA-256, so a move is still found, though
  not named. The stash is recorded with them: a run that puts its edits away
  in `git stash` leaves no file changed and no commit, and is now reported.
- **A run in flight is not let go** when its draft is read again or the run
  itself moves the branch: it ends, is read and is recorded.

A fix run never pushes: Push and post replies plans a push step only with a
commit to make or a commit not yet on GitHub.

## Problem and grounded current behavior

The owner, on how a returned pull request should be answered
([notes 6 and 7](assets/babysit-pr-v1/SOURCE_NOTES.md)):

> for a babysat review that needs real replies and changes I want that to be
> a decision to Address the feedback, a decision to implement or iterate on
> the agent's solution to the feedback, and then a decision to push the
> changes and post the replies.

> What I don't want is to individually get spammed with so many questions
> and dialogs that babysit is more painful than doing it outside of the tool
> myself.

> That middle part of implement/iterate is possibly a loop with more
> decisions btw if we choose iterate. And even after implement we may want
> to iterate again. I think this address feedback workflow is something that
> belong as a first class feature and probably not shoehorned in.

The feature exists as adopted design, in three RFCs:
[RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md)
(Address feedback, feedback items, dispositions),
[RFC-BPR-0123](RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md)
(Evaluate feedback, Fix accepted items, Draft replies) and
[RFC-BPR-0124](RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md)
(Publish response). One card of it is built: Address feedback and the
association of a pull request with a local draft
([BPR-2105](../issues/60-done/BPR-2105-address-feedback-and-the-pull-request-association.md)).
BPR-2106 to BPR-2114 are in Backlog, so its shape can still change before
it is built.

Three things in that design do not match what the owner now asks.

- **It is a set of controls, not a workflow.** For an ordinary returned
  pull request the author presses Address feedback, Evaluate feedback,
  accepts the proposals, presses Fix accepted items, Keep on each changed
  file, Commit, Draft replies, Publish response… and then its preview. Each
  is a control of the Feedback area with its own rule. Nothing says which
  comes next.
- **There is no way to say "not like that".** RFC-BPR-0123 lets the author
  accept a proposal or choose another disposition, item by item, and
  RFC-BPR-0115 lets them revert a file. Neither takes the author's words
  about the proposal or the result as a whole, although a change run
  already can: "a follow-up ("not like that, keep the old name") is a turn
  in it"
  ([RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)).
- **Drafted replies have nowhere to be read together.** The owner: "if
  there's actual replies to make they should become draft comments on the
  BPR review and the babysit should direct me to approve them. I guess we
  don't have a good UX for this right now so we may need to create a new
  one ... if you could add replies to a review on github I would just do
  that but since we cant we'll need something else to see a bunch of
  diverse draft replies in a view. I guess we have filters in discuss."
  RFC-BPR-0123 already makes each one "an ordinary draft reply on its
  conversation". The application's own rule matches the owner's: a reply is
  "sent on its own, never in a review" (`draft_standing::reply`,
  [draft_roster.hpp](../../src/core/include/bpr/core/draft_roster.hpp)).
  A draft reply is found as a row among my drafts and read inside its own
  conversation; Discuss filters conversations by unread, unresolved, bots,
  replies to me and my own threads (`discuss_filters`,
  [conversation_cards_view.hpp](../../src/adapters/qt/include/bpr/qt/conversation_cards_view.hpp)),
  and has no filter for drafts. Twelve drafted replies are twelve
  conversations to open; the only place they appear together is
  RFC-BPR-0124's preview, at the moment of sending.

## Proposed behavior and boundaries

### One workflow, three decisions

The Feedback area becomes a workflow of three stages. One decision moves it
from each stage to the next, and a stage's **Iterate…** keeps it where it
is.

| Stage | What it shows | Its buttons |
|---|---|---|
| The feedback | The items, before anything is proposed | **Address feedback** |
| The proposal | The agent's solution: what it would do about each item and why, and the questions only I can answer | **Implement**, **Iterate…** |
| Changes and replies | What was done: the changes, every reply as a draft, and what could not be done | **Push and post replies**, **Iterate…** |
| Published | What reached GitHub and who was asked to look again | none |

The stage is decided by the core from what exists: an evaluation, changes
not yet pushed, draft replies not yet sent. It is not a mode I am locked
into. Every control of the adopted route stays inside its stage as a tool
(a disposition per item, an item's own Fix, Keep and Revert per file, the
commit box, a reply written by hand, Check the fix), and none of them has
to be pressed.

### Decision one: Address feedback

Address feedback, where RFC-BPR-0122 offers it, opens the workflow at its
current stage.

- When there is no current evaluation and an agent is set up, the same
  press starts Evaluate feedback, and the control carries the agent accent
  to say so. Its menu offers **Without an agent**, which opens the items
  and starts nothing. With no agent set up, that is what the press does.
- An evaluation is current for an item when it was made for that item's
  latest comment. Items that arrived since are shown as not yet evaluated,
  and the next round covers them.
- An evaluation prepared beforehand
  ([the preparation RFC](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md))
  is an evaluation like any other: the press opens straight onto the
  proposal.

### The proposal, and iterating on it

The proposal is RFC-BPR-0123's evaluation, shown whole: each item with its
proposed disposition, its reason and, for Fix, its plan. An item that Needs
your answer shows its question with a place to answer in a sentence. All of
it is marked as the agent's.

**Iterate…** takes what I say, in my own words, about the whole proposal
or about the items I selected, and returns a revised proposal in place of
the last, with what changed since marked. It is a further read-only turn of
the evaluation. I can iterate as often as I like; each round is one
sentence from me and ends at the same two buttons. A disposition I set by
hand stays as I set it.

### Decision two: Implement

**Implement** is one press that takes the proposal as it stands and carries
it out:

1. Every proposed disposition is accepted as shown, except where I chose
   another. An item that needs my answer is included with my answer in the
   brief when I gave one, and left open when I did not.
2. One change run in my worktree for the items to fix, under
   RFC-BPR-0115's grant, exclusions and fix-run rules. The agent makes no
   commit.
3. A draft reply for every item with a disposition, written after the run
   so that it says what was actually changed, and a drafted commit subject
   and description in the commit box.

Nothing is asked between the steps. The run's work is visible while it
runs and **Stop** ends it where it is: the run is a turn of the Changes
session in the drawer's chats beside the report, which opens when the run
starts ([[BPR-2663]]). An item the run could not fix is not a question: it
is listed in the result with the reason.

### Changes and replies, and iterating again

The result is one page of what would be sent:

- **The changes**, as the run's changes are shown, each file with the
  items the agent attributes it to. A file I have not reverted counts as
  kept; no file needs a press.
- **The replies**, read together as the next section defines.
- **What was not done:** items the run could not fix and items still
  waiting for my answer.

**Iterate…** takes my words about the whole result or about the items,
files or replies I selected. It is a further turn of the same Changes
session, on top of the changes already there, followed by a redraft of the
replies it affected. What changed since the last round is marked. A file
or a reply I edited by hand is left as I left it unless I selected it.
There is no limit on rounds, and iterating is equally available after a
response was published and the reviewer answered again.

### Replies are draft comments on the review, read together

Each drafted reply is an ordinary draft reply on its conversation, as
RFC-BPR-0123 defines: private, editable, discardable, with Enhance. It is
marked as drafted by the agent until I edit it.

What is new is a **replies view** that shows every unsent draft reply of
the pull request in one pass. For each it shows who raised the item, the
comment being answered with the code it is on, the disposition, and the
draft beneath it, editable where it stands. I can edit a reply, discard
it, or **hold it back** so that it stays a draft and is not sent with the
rest. Reading the page and pressing the stage's button is the approval;
there is no approval per reply.

The view lists draft replies whoever wrote them, so it also serves replies
written by hand. Its place and layout are not fixed here. The owner's
suggestion, a **Draft replies** filter in Discuss, is the first candidate;
a sheet inside the Feedback area in the manner of the
[review report](../design/review-report-v2/README.md) is another.
The owner chooses from rendered candidates before it is built.

### Decision three: Push and post replies

The result page is the preview: it shows exactly what one press of **Push
and post replies** will send, in RFC-BPR-0124's sense of an exact, finite
plan. With nothing to push the button reads **Post replies**.

- **The commit** that will be made: its subject and description, editable,
  and its files: those the workflow's runs changed and I did not revert, as
  they are on disk. Every other change in the worktree is left as it was
  and named as not included.
- **The commits** that will be pushed, and to which branch.
- **Each reply** exactly as it will be posted. A reply to a fixed item ends
  with the commit this press makes, added by the core.
- **Resolve**, per conversation, none ticked.
- **Re-request review**, ticked for each reviewer whose review requested
  changes.

The press commits through my own Git as RFC-BPR-0114's Commit does, with my
identity, signing and hooks; pushes, never forcing; observes the hosted
head; posts the replies that are not held back; resolves what I ticked; and
requests the reviews. Failure, resumption and never sending twice are
RFC-BPR-0124's. A new comment from GitHub, or any edit after the press,
needs a new press.

### A failed check is an item too

A required check that failed on the pull request's head is an item of the
workflow beside the conversations: its name, the provider's summary and,
where there is one, the answer to why it failed
([RFC-BPR-0119](RFC-BPR-0119-ask-the-agent-why-a-check-failed.md)).
Its dispositions are Fix and Not from this change. It gets no reply. A
pull request with a failed required check and no feedback offers the same
workflow under the name **Fix the failure**.

### What is never asked

Between the three decisions there is no dialog and no question, apart from
the two the adopted rules already ask once each: the worktree, when the
pull request has no associated local draft, and the one-time grant for a
change run. Not asked: accepting each proposal, keeping each file, a
separate commit, a separate request to draft replies, approving each
reply, a confirmation after the preview.

### Boundaries

- No run starts without a press. The one exception is not this RFC's: an
  evaluation that babysitting prepared.
- Nothing reaches GitHub before decision three. An agent posts nothing,
  resolves nothing and makes no commit.
- No force push, rebase, merge of the pull request or approval.
- Reviewers' words, a check's summary and my own earlier rounds are passed
  to every run as marked quoted data, as RFC-BPR-0123 requires.
- The workflow works without an agent: I set dispositions, edit files and
  write replies by hand, and the third decision publishes them the same
  way.
- This amends RFC-BPR-0122, RFC-BPR-0123 and RFC-BPR-0124 where the
  [amendments](assets/babysit-pr-v1/AMENDMENTS.md) say, before their remaining cards are built.

The three decisions, the loop, the replies as draft comments read
together, and the workflow being a feature of its own are the owner's (D09
to D11). How each is met here is proposed and unconfirmed: P21, P22 and P24
to P27 in the [decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Owner decisions at import (2026-12-07)

P21, P22 and P24 to P27 are settled: the owner accepted each on 2026-12-07, asked one at a time ([import record](assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)). Amendment A8 is published on RFC-BPR-0122, 0123 and 0124 and on the plan `address-review-feedback-v1`.

## Acceptance criteria

- **AC01:** Address feedback opens the workflow at the stage the core decides from what exists; with no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent, or no agent set up, opens the items and starts nothing; and a prepared evaluation is opened as the proposal with no run.
- **AC02:** The proposal shows every item with its disposition, reason and plan marked as the agent's, and each item that needs my answer with a place to give it; its only stage buttons are Implement and Iterate….
- **AC03:** Iterate… on the proposal sends my words and selection as a further read-only turn, replaces the proposal with the revision, marks what changed since, keeps a disposition I set by hand, and shows no dialog.
- **AC04:** One press of Implement accepts the dispositions as shown, runs one change run over the items to fix that makes no commit, and then drafts a reply for every item with a disposition and a commit subject and description, with no press in between; an unanswered item that needs my answer is untouched; and an item that could not be fixed is listed with its reason and asks nothing.
- **AC05:** The result shows the changes with their attribution, the replies and what was not done; a file not reverted is kept without a press; and Iterate… on it is a further turn of the same Changes session over the existing changes, redrafts only the replies it affected, marks what changed since, and leaves a file or reply I edited by hand unless I selected it.
- **AC06:** Each drafted reply is an ordinary draft reply on its conversation, marked as drafted by the agent until edited, and a review summary's reply is a pull request comment draft.
- **AC07:** The replies view shows every unsent draft reply of the pull request, by any author of the draft, each with who raised it, the comment answered, its code and its disposition, editable in place, without opening a conversation; a reply can be discarded or held back; and no reply needs a press of its own to be sent.
- **AC08:** The result page lists the commit with its editable message and exactly the files the runs changed and I did not revert, the changes left out, the commits to push, each reply as it will be posted, the resolutions with none ticked and Re-request review ticked for reviewers who requested changes.
- **AC09:** One press of Push and post replies commits through my own Git with my hooks, pushes without force, observes the hosted head, posts every reply not held back with the commit named on replies to fixed items, resolves only what I ticked and requests the ticked reviews; a refused commit, hook or push posts nothing; and an edit or a new comment after the press needs a new press.
- **AC10:** A failed required check on the head is an item with Fix and Not from this change and no reply, and a pull request with a failed required check and no feedback offers the workflow as Fix the failure.
- **AC11:** For a returned pull request with a current evaluation and an associated worktree, Address feedback, Implement and Push and post replies are the only presses needed to publish the response, and no dialog or question appears between them.
- **AC12:** With no agent set up, dispositions set by hand, files edited by hand and replies written by hand reach GitHub through the same third decision; and every tool of the adopted route still works inside its stage.
- **AC13:** No run starts without a press, nothing reaches GitHub before the third decision, and no path here forces a push, rebases, merges the pull request or approves.
- **AC14:** The owner chooses the replies view and the stage layout from rendered candidates before the Qt work.
- **AC15:** On `MikeMarcin/BPR-Test`, with the test account as reviewer and the fixture agent, the three presses end with one commit pushed and the replies posted, observed through an independent read.
- **AC16:** On a frozen build with the fixture agent, the owner accepts a proposal with a round of Iterate…, a result with a round of Iterate…, the replies view and a completed publication.

## Proposed delivery

[The design round](../issues/60-done/BPR-2570-design-round-for-the-workflow-and-the-replies-view.md),
[the stages, Address feedback and the proposal](../issues/60-done/BPR-2571-the-stages-address-feedback-and-the-proposal.md),
[Implement and the result](../issues/60-done/BPR-2572-implement-the-result-and-iterating-again.md),
[the replies view](../issues/60-done/BPR-2573-the-replies-view.md),
[Push and post replies](../issues/60-done/BPR-2574-push-and-post-replies.md) and
[closeout](../issues/60-done/BPR-2575-close-rfc-0145.md) form a
[milestone](plans/babysit-pr-v1/milestone-plan.json) of their own that depends on no
babysitting milestone.
