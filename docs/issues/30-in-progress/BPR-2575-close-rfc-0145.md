---
schema: "implement-rfc.card.v1"
id: "BPR-2575"
title: "Verify and close RFC-BPR-0145"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2570", "BPR-2571", "BPR-2572", "BPR-2573", "BPR-2574"]
closeout_for: ["RFC-BPR-0145"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12","AC13","AC14","AC15","AC16"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0027-close-addressing-feedback.md","draft_title":"Close addressing feedback in three decisions"}
---

# BPR-2575: Verify and close RFC-BPR-0145

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`, `AC13`, `AC14`, `AC15`, `AC16`.

Acceptance assessment for the workflow, and reconciliation of the live text and plan that [amendment A8](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) names: RFC-BPR-0122, 0123 and 0124 and `address-review-feedback-v1`.

## Intended verification

Judge every criterion on the composed application. AC15 is live on `MikeMarcin/BPR-Test` only, with the test account as the reviewer and the fixture agent, observed through an independent read; what it creates it closes.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Address feedback opens the workflow at the stage the core decides from what exists; with no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent, or no agent set up, opens the items and starts nothing; and a prepared evaluation is opened as the proposal with no run. | Pending | Pending | Not implemented |
| **AC02:** The proposal shows every item with its disposition, reason and plan marked as the agent's, and each item that needs my answer with a place to give it; its only stage buttons are Implement and Iterate…. | Pending | Pending | Not implemented |
| **AC03:** Iterate… on the proposal sends my words and selection as a further read-only turn, replaces the proposal with the revision, marks what changed since, keeps a disposition I set by hand, and shows no dialog. | Pending | Pending | Not implemented |
| **AC04:** One press of Implement accepts the dispositions as shown, runs one change run over the items to fix that makes no commit, and then drafts a reply for every item with a disposition and a commit subject and description, with no press in between; an unanswered item that needs my answer is untouched; and an item that could not be fixed is listed with its reason and asks nothing. | Pending | Pending | Not implemented |
| **AC05:** The result shows the changes with their attribution, the replies and what was not done; a file not reverted is kept without a press; and Iterate… on it is a further turn of the same Changes session over the existing changes, redrafts only the replies it affected, marks what changed since, and leaves a file or reply I edited by hand unless I selected it. | Pending | Pending | Not implemented |
| **AC06:** Each drafted reply is an ordinary draft reply on its conversation, marked as drafted by the agent until edited, and a review summary's reply is a pull request comment draft. | Pending | Pending | Not implemented |
| **AC07:** The replies view shows every unsent draft reply of the pull request, by any author of the draft, each with who raised it, the comment answered, its code and its disposition, editable in place, without opening a conversation; a reply can be discarded or held back; and no reply needs a press of its own to be sent. | Pending | Pending | Not implemented |
| **AC08:** The result page lists the commit with its editable message and exactly the files the runs changed and I did not revert, the changes left out, the commits to push, each reply as it will be posted, the resolutions with none ticked and Re-request review ticked for reviewers who requested changes. | Pending | Pending | Not implemented |
| **AC09:** One press of Push and post replies commits through my own Git with my hooks, pushes without force, observes the hosted head, posts every reply not held back with the commit named on replies to fixed items, resolves only what I ticked and requests the ticked reviews; a refused commit, hook or push posts nothing; and an edit or a new comment after the press needs a new press. | Pending | Pending | Not implemented |
| **AC10:** A failed required check on the head is an item with Fix and Not from this change and no reply, and a pull request with a failed required check and no feedback offers the workflow as Fix the failure. | Pending | Pending | Not implemented |
| **AC11:** For a returned pull request with a current evaluation and an associated worktree, Address feedback, Implement and Push and post replies are the only presses needed to publish the response, and no dialog or question appears between them. | Pending | Pending | Not implemented |
| **AC12:** With no agent set up, dispositions set by hand, files edited by hand and replies written by hand reach GitHub through the same third decision; and every tool of the adopted route still works inside its stage. | Pending | Pending | Not implemented |
| **AC13:** No run starts without a press, nothing reaches GitHub before the third decision, and no path here forces a push, rebases, merges the pull request or approves. | Pending | Pending | Not implemented |
| **AC14:** The owner chooses the replies view and the stage layout from rendered candidates before the Qt work. | Pending | Pending | Not implemented |
| **AC15:** On `MikeMarcin/BPR-Test`, with the test account as reviewer and the fixture agent, the three presses end with one commit pushed and the replies posted, observed through an independent read. | Pending | Pending | Not implemented |
| **AC16:** On a frozen build with the fixture agent, the owner accepts a proposal with a round of Iterate…, a result with a round of Iterate…, the replies view and a completed publication. | Pending | Pending | Not implemented |
