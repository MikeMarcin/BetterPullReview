# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **babysit-pr-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## watch-and-raise

From Home I turn babysitting on for a pull request of mine; BPR reads it closely, keeps quiet about what is not mine to act on, tells me once when it is my move, and keeps a log of what happened.

**Work:** `DRAFT-0001`, `DRAFT-0002`, `DRAFT-0003`, `DRAFT-0004`

**Prerequisites:** None

**Completion:**

- Every row of the quiet-or-raise table is decided by the core from remembered and observed facts, with no clock, request or Qt.
- A failed check that is not required, or that also fails on the base, neither raises nor makes a babysat row Failing.
- One batched read per account per cycle, a rate floor, catch-up after the application was not running, and an end on merge or close.
- A raise is one metadata-only notification, a row sentence and a log entry; a round of comments raises once.
- Babysitting is started, shown, paused and stopped from Home without a new section, and the owner accepts the surface and the label.

**Boundary:** Reading, deciding and telling only: nothing is written to GitHub and no agent runs. A design round for the row, the mark and the log comes before the Qt work.

## mechanical-acts

Babysitting can rerun a check that did not finish and merge the base in when being behind is the last thing in the way: by itself where I turned that on for a pull request, and otherwise not at all until I press.

**Work:** `DRAFT-0005`, `DRAFT-0006`, `DRAFT-0007`

**Prerequisites:** watch-and-raise

**Completion:**

- Both acts are off by default and are sent only under a babysitting grant bound to the pull request, the account and that act.
- A check is rerun at most once per commit, and never when it also fails on the base.
- The base is merged in only when every stated condition holds on a fresh read, as a merge naming the expected head, within the stated limits.
- No act is sent twice, and no operation in the never list can be sent by babysitting.
- The live text of RFC-BPR-0068 and the product contract is reconciled with the two acts.

**Boundary:** Two deterministic GitHub writes and nothing else: no merge of a pull request, push, rebase, reply, resolution or approval, and no agent. Both are off by default; the owner settled that the base is asked about by default and may be made automatic.

## uninteresting-updates

A pull request I reviewed that is updated only by a merge of its base, or by changes my settings already ignore, is marked seen for me, and one with real changes shows only those as new.

**Work:** `DRAFT-0008`, `DRAFT-0009`, `DRAFT-0010`

**Prerequisites:** watch-and-raise

**Completion:**

- A file is uninteresting only for one of four stated reasons, decided deterministically; everything is interesting when the earlier material cannot be read.
- An uninteresting file keeps its receipt with a recorded origin, and Show as new undoes it.
- An update with only uninteresting files is marked Seen without a press, never marks a comment read, and can be undone from the row.
- A dismissed approval or a new review request keeps the row in Needs me, and nothing is submitted to GitHub.
- A pull request that is not babysat behaves exactly as before.

**Boundary:** Local ledger and Home only: no GitHub write, no Viewed checkbox, no agent. Independent of mechanical-acts.

## check-tools

A check question can read the build it asks about through the servers or tools of the agent's own that I named, so a failure reported from a build server such as TeamCity gets an answer.

**Work:** `DRAFT-0017`, `DRAFT-0018`

**Prerequisites:** None

**Completion:**

- Check tools is empty by default, and with it empty the check question launches exactly as before.
- With names in it, the check question is given exactly those tools and nothing else, and a start report showing any other tool stops the run.
- No other fresh run loads an MCP server, and the MCP servers setting still decides conversations alone.
- BPR reads no server definition, passes no credential and sends no request to a check's details address.
- The live text of RFC-BPR-0104 and RFC-BPR-0119 is reconciled for the check question.

**Boundary:** The check question only, pressed or prepared. Independent of babysitting, but it changes how RFC-BPR-0119's question is launched, so it is built with or after BPR-2080.

## prepared-answers

A raise arrives with an agent's answer already prepared: why the check failed, what the feedback amounts to, what changed since my review and whether my comment was addressed, within a budget.

**Work:** `DRAFT-0011`, `DRAFT-0012`, `DRAFT-0013`, `DRAFT-0014`

**Prerequisites:** watch-and-raise, uninteresting-updates, check-tools

**Completion:**

- Preparation is on from the moment Babysit is turned on, and no agent run starts for a pull request whose Agent preparation is off.
- A preparation run is the pressed question of its kind, read-only, recorded as started by babysitting.
- No run and no answer causes a GitHub write, a worktree change, a Seen, a receipt, a disposition, a draft reply or an act.
- The budget holds: once per subject, 6 per pull request and 20 per profile in 24 hours, one at a time, 5.00 dollars where cost is reported, 5 minutes.
- A raise waits at most 3 minutes for its answer and carries only the answer's leading word.
- A prepared Why the check failed uses exactly the check tools the agent has, and no other kind of preparation run is given one.
- The live text that says nothing runs without a press is reconciled for preparation runs.

**Boundary:** Questions that already exist or are planned; no fixing, pushing or replying, and nothing reached outside BetterPullReview but a check tool I named. The owner settled that turning Babysit on is the press. The answers for a pull request of mine also need RFC-BPR-0119's and RFC-BPR-0123's questions built; the answers for a reviewed one need only RFC-BPR-0116, which is built.

## address-feedback

Answering a returned pull request of mine is three decisions in one workflow: Address feedback, Implement or Iterate as often as I like, then Push and post replies, on a page that shows every change and every reply, read together, before anything reaches GitHub.

**Work:** `DRAFT-0022`, `DRAFT-0023`, `DRAFT-0024`, `DRAFT-0025`, `DRAFT-0026`, `DRAFT-0027`

**Prerequisites:** None

**Completion:**

- With a current evaluation and an associated worktree, Address feedback, Implement and Push and post replies are the only presses needed to publish a response, and no dialog or question appears between them.
- Iterate takes my words on the proposal and on the result, any number of rounds, and keeps what I set or edited by hand.
- Every drafted reply is an ordinary draft reply, and the replies view the owner chose shows all of them with what each answers, editable in place, with hold back and no approval per reply.
- The third press makes the commit through my own Git, pushes without force, posts the replies after the hosted head is observed, and sends nothing twice; nothing reaches GitHub before it.
- The workflow publishes a response prepared entirely by hand, and every tool of the adopted route still works inside its stage.
- The live text of RFC-BPR-0122, 0123 and 0124 and the plan address-review-feedback-v1 are reconciled with amendment A8.

**Boundary:** A feature of its own: nothing in it refers to babysitting. It amends adopted, unbuilt design and stands on its operations, which must exist first: change runs, Push, feedback items, evaluation, the fix run, reply drafts and Publish response (RFC-BPR-0114, 0115, 0122 to 0124). The place and layout of the replies view are chosen by the owner in its first card.

## one-write-buttons

A raised pull request shows its status and one button, and for a check to rerun, a base to merge in or a reviewer to ask again that one press does it; a raise is obvious on Home, the application's icon and its menu bar or tray item.

**Work:** `DRAFT-0019`

**Prerequisites:** mechanical-acts

**Completion:**

- The status states where the pull request stands, what is wrong, what the button will do and exactly one primary button, with no agent run to produce it.
- Each raise gets the button its row of the table names, decided by the core.
- Rerun, Merge the base in and Ask again are each one write on a fresh read under a one-shot grant, never sent twice.
- A raise's notification opens the status and offers no write, and the count of raised, unseen babysat pull requests is visible until I look.

**Boundary:** Presses only, each a single write that already has a rule. No agent, no worktree. Useful before any agent work is built.

## raise-to-decision

A raise on a babysat pull request of mine opens the decision that is waiting in Address feedback, usually onto a proposal that was prepared, and I am told when changes and replies are ready for me to publish.

**Work:** `DRAFT-0020`, `DRAFT-0021`

**Prerequisites:** one-write-buttons, prepared-answers, address-feedback

**Completion:**

- Address feedback and Fix the failure on a raise open the workflow at its current stage and write nothing to GitHub.
- A run of the workflow that ends while I am not looking at the pull request raises once and opens the waiting stage.
- Babysitting starts no Implement, Iterate or publication.
- Without an associated worktree the buttons that need none still work, and turning Babysit on offers the folder once.

**Boundary:** Only what babysitting adds to the workflow. No agent run but the prepared evaluation starts without a press, and nothing an agent wrote is published without a press on a page that shows it.
