---
id: "RFC-BPR-0122"
title: "Address feedback opens my pull request as a local draft, with each conversation as an item"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-11-11 from the address-review-feedback-v1 pack, where it was RFC-DRAFT-0001","inspected_revision":"b68e572fea0dac33c2164fdf2eea2be8e1fa8eb0","milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"baseline":"91cce126bf211865298f58c79ba86e09bc2b077a"}
depends_on: ["RFC-BPR-0098", "RFC-BPR-0108", "RFC-BPR-0111"]
---

# Address feedback opens my pull request as a local draft, with each conversation as an item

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
| Address feedback (AC01) | "It is an ordinary control: it starts no agent." | It opens the workflow at its current stage. With no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control (P22); **Without an agent** starts nothing. |
| Feedback items (AC04) | Unresolved conversations and reviews with summary text. | Also one item for each required check that failed on the head, with Fix and Not from this change and no reply (P27). Alone it offers the workflow as **Fix the failure**. |
| The Feedback area | A list of items beside the draft's other areas. | The same items, in a workflow whose stage the core decides: the feedback, the proposal, changes and replies, published (P21). |

Earlier wording of the amended criteria:

- AC01 was: "A Returned row and the header of an authored pull request with the same facts offer Address feedback; a pull request the account did not author offers none; and pressing it starts no agent."
- AC04 was: "Feedback lists one item per unresolved conversation whose latest comment is not the author's and one per changes-requested or commenting review with summary text; conversations awaiting the reviewer are listed apart; resolved ones are only counted."

[BPR-2105](../issues/60-done/BPR-2105-address-feedback-and-the-pull-request-association.md)
is Done and stands; its control gains the behaviour of the first row through
[BPR-2571](../issues/60-done/BPR-2571-the-stages-address-feedback-and-the-proposal.md).

## Owner correction: Address feedback opens no folder chooser (2026-12-15)

The owner, of the press on a pull request with no associated draft: "When I
clicked address feedback it went to the author tab and immediately opened up
a file/folder dialog which was confusing and wrong." [[BPR-2632]] corrects
the second bullet of Address feedback below. The press opens Author on its
Workflow tab and opens no dialog; the worktree row and This update offer
Choose Existing…, Set Up a Worktree… and a found worktree's use. A folder
given there while the pull request is shown is judged as before, and an
accepted one opens on Feedback. AC02's verification of the chosen worktree
is unchanged.

## Owner correction: a refused worktree can be fetched and updated (2026-12-15)

The owner, after Use Found Worktree refused a checkout that lacked the pull
request's head: "that's because i did a merge from master using the github
interface. It had no recovery mechanism even though it could offer to run
git pull for me." [[BPR-2633]] corrects the third bullet of Address feedback
below for the worktree row and This update. Choosing a folder still fetches
and moves nothing. A folder refused because it lacks the pull request's head
or is behind it offers **Fetch and Update** beside the reason. On that press
the author's own Git fetches the pull request's head and, only when the
worktree has no uncommitted changes to tracked files, no merge or rebase in
progress and the move is a fast-forward, runs `merge --ff-only` to it (no
hook, no autostash); the folder is then judged again. Diverged history,
uncommitted changes, an unfinished merge or rebase and a failed fetch are
each refused by name with the worktree's branch, index and files as they
were. Nothing is reset, merged into or discarded. The Feedback tab's
recovery task for an associated draft is unchanged.

## Owner correction: Feedback is a report in a document tab (2026-12-15)

The owner, of the Feedback tab in Author's drawer: "for address feedback I'm
finding the drawer super constraining, I have to scroll forever to get to
the bottom, I think it needs to move to a document tab report style. I also
feel like there needs to be a way to ask agent for a suggestion on each item
if we should resolve it as fix, reply only, wont fix etc, and the option to
chat about them like we can in the pr review report." And of the
suggestions: "Should also be one ask for all". [[BPR-2634]] corrects where
the items of the fourth and fifth bullets of Address feedback below are
shown, and adds two things to each item.

- **The report.** The items, the stage strip with its decision, the counts,
  the branch's standing and the response open as **Feedback on #N**, a
  report in a document tab where the comparison stands, at the reading
  width the agent's review report uses and under Text zoom. A window has
  one such tab. Every way into Feedback (Home, the header, the Pull Request
  menu, an accepted worktree) opens it. Author's Feedback tab in the drawer
  keeps a summary (the stage, the counts, the branch's standing and **Open
  Feedback Report**), and beside the report the drawer holds the report's
  chats, as it does beside the agent's review report. A local draft has no
  file tabs, so showing code (Show lines, a cited line, a file) closes the
  report's tab; Open Feedback Report brings it back where it was scrolled.
  (No longer: code opens beside the report. The third correction below.)
- **Ask for a suggestion**, on each item, asks the chosen agent about that
  item alone: the evaluation question of RFC-BPR-0123, read-only, with the
  same verdicts (Fix, Reply only, Won't change, Already addressed, Not from
  this change for a check, or Needs your answer) and a reason. The owner's
  "wont fix" is the disposition this product already calls Won't change.
  The answer is shown on the item as the agent's proposal and changes no
  disposition: **Accept** takes it, and the disposition menu chooses
  another. It joins the draft's evaluation: every other item keeps what it
  had. Once an item was asked about the press says **Ask again**. (Where
  the press stands and its name: the correction below.)
- **Ask for all**, beside the counts, is one request for every open item
  that has neither a disposition nor a suggestion made for its latest
  comment, and names how many that is. An item passed over keeps what it
  has. **Ask again for all** asks about every open item, the decided ones
  included, and still changes no disposition. **Accept all (N)** takes every
  suggestion on an item the author has not decided, as before. (Ask for all
  is now Address all and Ask again for all is removed: the correction
  below.)
- **One request at a time.** The core gives each ask an identity and names
  the items it covers; the answer of any other request is dropped, an item
  the answer says nothing of reads Not evaluated, and a run that fails or
  is stopped leaves every suggestion as it was. The host runs the agent.
  No widget starts one.
- **Chat**, on each item, opens the side chat the agent's review report
  opens on a finding, with the item as its subject: the conversation with
  its posts and lines, the review's summary, or the failed check by name.
  It is kept with the pull request, listed in the drawer beside the report,
  read-only, and grants nothing. For a conversation or a review it may
  draft a reply; **Use** puts it with the pull request's unsent replies,
  where the review's own words or a reply already written are replaced only
  by that press. Nothing is sent to GitHub until the response is published.

AC04's items, AC05's dispositions and AC06's placement are unchanged; they
are read in the report instead of the drawer.

## Owner correction: the asks move to the answer, and the report is Author's (2026-12-15)

The owner rejected the attended look at the asks above (session
`1383867aa474bfce9a9ad3b23425532b`, candidate `feedback-ask-all`): "These
feel like the wrong questions in the wrong place. I would put it as a
smaller AI glyph almost like enhance but different next to the answer
dropdown in the top right corner where it's asking. Ask for all doesn't
sound good either. Like "Address all" in blue maybe. I also don't much see
the point of ask again for all.

And why does this feedback document table follow me out of author into
discuss and review? I can't even figure out how to close it."

[[BPR-2639]] replaces the **Ask for a suggestion**, **Ask for all** and
**Ask again for all** bullets of the correction above. What an ask is, what
it may do and how its answer joins the evaluation are unchanged.

- **An item's ask is a glyph beside its answer.** Each item's head ends, at
  the card's top right corner, in the disposition menu, and immediately left
  of it a small button drawn as a spark with a tick in the agent accent. It
  is a sibling of Enhance's nib-and-spark and is neither it nor the Agent
  tab's pair of sparks. It has no words; its accessible name and tooltip are
  **Suggest an answer**, then **Suggest an answer again** once the item was
  asked about. While the agent is asked about the item it is a stop square
  and a press stops the question, as Enhance does. The item's row of tools
  keeps Fix and Chat.
- **Address all** replaces Ask for all, at the right end of the counts'
  row: its words and glyph in the agent accent on a wash of the accent. It
  is not filled, so the stage's decision in the foot stays the page's one
  filled button. It asks about the same items Ask for all did (open, no
  disposition, no suggestion made for the latest comment), says how many in
  its tooltip, reads **Addressing N items…** while its request runs and is
  not shown when no item is left to ask about.
- **No asking every item again.** Ask again for all is removed, with its
  plan and its request's `Again` in the core. An item's own glyph asks
  about that item again, whatever it has.
- **Accept all (N) stays.** The asks propose and change no disposition, so
  taking proposals is a separate press: Accept on an item, or Accept all in
  the foot. It is not folded into Address all because Address all only asks,
  and the stage's Implement already takes what is proposed and unanswered.
- **The report's tab is Author's.** The tab was one of the window's document
  tabs, which Review and Author share, and nothing took it out of the strip
  when the mode changed. The core now decides it
  (`decide_feedback_report_tab`): leaving Author for Overview, Review or
  Discuss closes the tab and remembers that it was open; returning to Author
  opens it once; a report the author closed stays closed; with no draft on
  GitHub it closes. Opening the report from any mode enters Author. The
  report's page is shown only in Author. Showing code from the report (a
  cited line, Show lines) still closes its tab as the correction above says,
  and that close is the author's: the mode does not bring the report back.
  (No longer: the correction below.)
- **It can be closed.** The strip had left a tab's close control to the
  platform style, which on macOS draws it only while the pointer is over the
  tab. Every document tab (a file's, an agent report's, Feedback's, the
  tour's) now has a close control the strip draws at rest. The report's
  title row ends in **Close report**, as the tour's document has Close tour,
  and Close Tab (Ctrl+W, Cmd+W on macOS) closes it as before.

The other four questions of that look (the report tab, one item's ask, the
item chat and code closing the report) came back unanswered and stay open.

## Owner correction: the report stays open beside its code, and gains Find and Next undecided (2026-12-15)

The owner's second look (attended session
`9f8c59baa19939056007b3a5d8230194`, a pull request opened as a local draft
with a worktree) rejected two candidates and added a wish to a third.

- `code-closes-report`, rejected: "Not sure why it doesn't keep my in author
  to click on a code link. At the very least if it moves me to review it
  should still keep feedback open as a tab in author. I wish cmd+f find
  worked on this page."
- `return-after-code`, rejected: "It should not close the report it should
  stay open in author."
- `address-all-first-stage`, answered **Always show**: Address all stays in
  the head at the first stage too, as built. Nothing changes. The owner's
  note: "I wish I could jump to next not decided. Right now it seems I have
  no way to even know that there is one that wants my answer still unless
  I'm looking at it."

[[BPR-2643]] replaces the last sentence of **The report** in the first
correction above ("A local draft has no file tabs, so showing code … closes
the report's tab") and the last sentence of **The report's tab is Author's**
in the second ("Showing code from the report … still closes its tab").

- **Code opens beside the report.** A local draft's file is a document tab
  ([[BPR-2642]]). A cited line, Show lines or a file chosen while the report
  is in front opens that file's tab in front of the report's, in Author; the
  report's tab stays in the strip and the mode does not change. The report
  is never closed for its code, and the core state that kept a report
  closed after it was left for code is removed.
- **Leaving Author keeps where the report stood.** The report's tab still
  leaves the strip with Author and comes back with it
  (`decide_feedback_report_tab`). A report that stood behind the code when
  Author was left comes back behind the code; one that was in front comes
  back in front.
- **Find works on the page.** View > Find (Cmd+F, Ctrl+F) opens the pane's
  Find bar over the report: it finds the words the page shows (the head, the
  items, the proposals, the replies, the buttons), in reading order, counts
  them, marks and scrolls to the one in front, and steps with Find Next and
  Find Previous, wrapping. Match Case and Whole Word apply; there is no
  regular expression and no selection scope. Escape or its Close closes it.
  No other report page had a Find; the bar is `source_find_bar` in a page
  scope and the search is `report_page_find`, which any report page can use.
  The core decides who owns the key (`decide_find_key`) and the step and its
  wrap (`step_report_find`).
- **What is left to decide is counted, and reachable.** The counts' row
  says how many items have no disposition (**3 undecided**), and **All
  decided** when none is left. **Next undecided**, beside it, and Option-D
  (Alt+D) scroll to the next such item in the report's order and put the
  keyboard on its disposition, beginning again at the top after the last.
  An item is undecided until the author chooses a disposition; an agent's
  proposal is not a decision. The core decides the items, the next one and
  the words (`undecided_feedback_items`, `next_undecided_feedback_item`,
  `undecided_feedback_words`).

## Owner correction: Author's drawer has no Feedback tab; the report opens from the Workflow (2026-12-16)

The owner, after accepting every candidate of attended session
`29993bc4f280f1f875d47937854b3b35`, 2026-12-16:

> I'm not sure that the tour drawer tab or feedback drawer tab justify their
> existence anymore. Both could just be opened from a button in workflow I
> think.

And, asked where: "in author that is, in review tour tab is still fine."

[[BPR-2653]] replaces the sentence of **The report** in the first correction
above that begins "Author's Feedback tab in the drawer keeps a summary".
Author's drawer beside the code is **Workflow** and **Agent**; it has no
Feedback tab, shown or hidden.

- **A row of the Workflow.** A draft associated with a pull request has a
  **Feedback** row at the head of the checklist's **On GitHub** section,
  before the update from the target and the push that send what answering
  it makes. Its one button is **Open Feedback Report**, which opens the
  report's tab or brings it in front, as the tab's button did. A draft not
  on GitHub has no such row.
- **What the tab said, said there.** The row's line says the stage and what
  is left in the report's words: "Not read yet", "The feedback, 4 to
  answer", "The proposal, 4 to answer, 3 undecided", "Changes and replies,
  4 to answer, all decided", "Published", "Nothing to answer", or
  "Conversations not read" where GitHub gave none. The read's counts in
  full (to answer, waiting on the reviewer, resolved) are the line's
  tooltip and the report's head. The row's mark follows: not yet, under way
  from the proposal on, done once published or with nothing to answer.
- **A recovery task is not hidden behind a tab.** While the branch must be
  recovered (behind the pull request, diverged from it, a detached head,
  another branch), the row is marked stopped and its standing and steps are
  written under it in the danger ink, as the tab showed them. A branch that
  needs nothing is said in the report's head alone.
- **The chats.** "Chats about this feedback" stay where the first
  correction put them: the drawer's one tab, **Chats**, beside the report.
  Nothing of them was the Feedback tab's.
- **Every way in is unchanged**: Home, the header, the Pull Request menu and
  an accepted worktree open the report itself, in Author. Behind it Author's
  drawer is left on Workflow.

The core decides the row (`core::decide_feedback_workflow_row`,
`core::feedback_row_words`, `core::with_feedback_row`); Qt draws it in the
checklist it already draws. AC04 to AC06 are unchanged.

## Owner correction: a review whose conversations are all resolved is settled (2026-12-17)

The owner, 2026-12-17:

> I'm getting reviews in address feedback even though everything underneath
> the review has been resolved. There's no to mark the review itself resolved
> so that comment should be treated as resolved if all it's children are
> resolved.

[[BPR-2665]] narrows AC04's review item. A review's conversations are the
threads holding a comment submitted with it (one it opened, or a reply it
made in another's thread), as GitHub's read names each comment's review. A
review with at least one such conversation, all of them resolved, is settled:
it is not an item, adds nothing to the resolved count (its conversations are
already counted) and a disposition chosen for it is kept and not shown. A
conversation reopened on GitHub brings it back under the same identity.
Unchanged: a review with no conversation of its own is an item by its summary
alone; an outdated conversation still open is not resolved and keeps its
review; with the conversations not read, nothing settles a review. The core
decides it (`core::select_feedback_items`); the host only carries each
comment's review into `core::feedback_post_input::Review`.

## Problem and grounded current behavior

The owner leaves BetterPullReview to answer a review: "I often leave BPR go
to my agent and ask it to evaluate and respond to/ fix all review comments
on the PR", and wants "that flow fully within BPR as some sort of extension
to the current local draft PR workflow for live PR work"
([note 1](assets/address-review-feedback-v1/SOURCE_NOTES.md)).

The application already knows when that work is waiting. Home gives an
authored pull request the next move **Returned** when "the review decision
is changes requested, or at least one unresolved review conversation's
latest comment is not mine"
([RFC-BPR-0098](RFC-BPR-0098-home-says-whose-move-my-pull-request-is.md)).
The row says so and offers nothing to do about it but open the pull
request, which shows the conversations and has no access to the code that
must change.

The place where the author's code can change is a local PR draft
([RFC-BPR-0108](RFC-BPR-0108-local-pr-drafts.md)). It reaches a live
pull request in one direction only: "If an actual PR is subsequently found
for the same intended branch/destination, offer a verified association". A
pull request that never had a local draft has none, and a local draft shows
the candidate, its notes, evidence, description and tour, but none of the
pull request's review conversations.

## Proposed behavior and boundaries

### Address feedback

A Returned row on Home, and the header of a pull request the signed-in
account authored when it has the facts that make a row Returned, offer
**Address feedback**. The press opens the current Feedback stage. At the first
stage it can evaluate the items with the selected eligible agent. **Without an
Agent** opens the current stage for manual work.

- When the pull request has an associated local draft, it opens that draft
  on its Feedback area.
- When it has none, it opens Author on its Workflow tab, where the
  worktree row asks for the worktree (Choose Existing… uses the same folder
  chooser as Prepare pull request…); no chooser opens by itself (owner
  correction below). A folder given there creates a local draft associated
  with the pull request, after verifying both of these: the worktree's
  repository resolves, through RFC-BPR-0108's chain, to the pull request's
  head repository; and the checked-out branch is the pull request's head
  branch.
- A local head equal to the pull request's head, or ahead of it, is
  accepted and shown as such. A local head that is behind or has diverged
  is a specific recovery task that names both commits. BPR moves no branch
  and fetches nothing to make them agree unasked; a refused folder offers
  Fetch and Update, a fast-forward only (owner correction above).
- Opening changes nothing in the worktree, as RFC-BPR-0108 already
  requires of opening any local draft.

### Feedback is a working area of the draft

A local draft associated with a pull request gains a **Feedback** area
beside Changes, Evidence, Description and Tour. It lists **feedback items**:

- one for each unresolved review conversation whose latest comment is not
  the author's;
- one for each submitted review that requested changes or commented and
  whose summary has text;
- one for each required check that failed on the pull request's head. When
  these are the only items, Overview opens Feedback as **Fix the failure**.

Each item shows who raised it, the conversation as Comments renders it, and
its place in the candidate. Conversations whose latest comment is the
author's are listed apart as waiting on the reviewer, and resolved
conversations are counted, not listed.

An item is identified by its conversation or review, not by its position.
New comments arrive through the existing refresh. A conversation resolved on
GitHub leaves the list. An item that receives a new comment after the author
dealt with it returns to the list marked as having a new reply.

### Placing an item on the candidate

A conversation was attached to lines of some commit of the pull request, and
the candidate may be ahead of it. BPR places the item on the candidate's
lines only when the existing line mapping carries the attached lines to the
candidate unchanged. Otherwise the item says the lines have changed since
the comment and shows them as the reviewer saw them. No place is guessed.
GitHub's outdated mark is shown where GitHub reports one.

### A disposition per item

The author gives an item one **disposition**: Fix, Reply only, Won't change
or Already addressed. A failed check offers Fix and Not from this change and
has no reply. Choosing a disposition saves it with the private local draft.
An item whose response has been published is Done.

The no-agent path is complete. The author can set dispositions, edit files
([RFC-BPR-0113](RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md)),
write replies by hand and publish them
([the publishing RFC](RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md))
without ever starting a run.

### Boundaries

Only pull requests the signed-in account authored offer Address feedback.
Reviewers' text is shown through the existing safe Markdown presentation.
This RFC adds the area and its items; evaluation, fixing and reply drafting
are [the agent RFC](RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md).

Proposals in this RFC that the owner has not separately confirmed are P01
and P02 in the [decision record](assets/address-review-feedback-v1/DECISIONS.md#decisions).

### Owner direction, 2026-11-12: the window it opens is author state

When the owner chose the pull request window for local drafts, they said
"Local draft is more of a state than a mode since we're talking about letting
this same mode be used for addressing PR feedback"
([accepted design](../design/local-draft-pr-window-v1/README.md)). The window
Address feedback opens is therefore the pull request window in author state
(branch beside the title with ahead and behind, the Edit view, Local Changes
with staging, commit and push), as amended into
[RFC-BPR-0113](RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md) and
[RFC-BPR-0114](RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md)
and built on lane `claude/v0-5-0-prerelease-targets-52265d`. The Feedback area
is a drawer tab of that window. Evidence was cut from 0.5.0.

## Acceptance criteria

- **AC01:** A Returned row and the header of an authored pull request with the same facts offer Address feedback, and a pull request the account did not author offers none. Pressing it opens the workflow of RFC-BPR-0145 at the stage the core decides; with no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent, or no agent set up, opens the items and starts nothing.
- **AC02:** With an associated local draft, Address feedback opens it on Feedback. With none, it creates one only when the chosen worktree resolves to the pull request's head repository and has its head branch checked out, and nothing in the worktree changes.
- **AC03:** A local head equal to or ahead of the pull request's head is accepted and labelled; a head behind or diverged is a recovery task naming both commits, and BPR moves no branch and fetches nothing.
- **AC04:** Feedback lists one item per unresolved conversation whose latest comment is not the author's, one per changes-requested or commenting review with summary text, and one per required check that failed on the head, with Fix and Not from this change and no reply; conversations awaiting the reviewer are listed apart; resolved ones are only counted.
- **AC05:** An item is placed on candidate lines only when the line mapping carries its lines there unchanged; otherwise it says the lines changed and shows the reviewer's lines, and no place is guessed.
- **AC06:** A new comment on a dealt-with item returns it to the list marked as having a new reply; a conversation resolved on GitHub leaves the list; and choosing a disposition writes nothing to GitHub.
- **AC07:** On a frozen build serving an authored pull request with review conversations and a matching worktree, the owner accepts Address feedback and the Feedback area.

## Proposed delivery

[Address feedback and the association](../issues/60-done/BPR-2105-address-feedback-and-the-pull-request-association.md),
[feedback items and their placement](../issues/60-done/BPR-2106-feedback-items-placement-and-dispositions.md)
and [closeout](../issues/60-done/BPR-2107-close-rfc-0122.md) form the first
[milestone](plans/address-review-feedback-v1/milestone-plan.json).

## Verification

[[BPR-2107]] records AC01–AC07. The [verification record](../verification/RFC-BPR-0122.md)
includes the amended workflow entry, the original owner judgment and the
live two-account check on BPR-Test.
