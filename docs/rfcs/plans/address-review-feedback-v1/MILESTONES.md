# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **address-review-feedback-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## feedback-items

From a Returned pull request the author opens a local draft on their worktree and sees every review conversation as an item with a place and a disposition.

**Work:** `BPR-2105`, `BPR-2106`, `BPR-2107`

**Prerequisites:** None

**Completion:**

- Address feedback opens or creates the associated local draft only on a verified worktree, and changes nothing in it.
- Items come from unresolved conversations and reviews with summaries, are identified by conversation, and are placed on candidate lines only when the mapping carries them unchanged.
- Dispositions are private, and the whole area is usable with no agent.
- A required check that failed on the head is an item with Fix and Not from this change and no reply, and Address feedback opens the workflow of RFC-BPR-0145 at its current stage, starting Evaluate feedback only when none is current and an agent is set up.

**Boundary:** Reading and organising only: no agent run and no publication. Needs the local draft shell and pull request association of RFC-BPR-0108 and RFC-BPR-0111 first.

## agent-feedback-work

The author has an agent evaluate every item, fix the ones they accept in one run, and draft the replies.

**Work:** `BPR-2108`, `BPR-2109`, `BPR-2110`, `BPR-2111`

**Prerequisites:** feedback-items

**Completion:**

- Evaluation proposes and the author disposes; nothing is accepted automatically.
- Reviewers' text is quoted data in every brief and cannot change what is run or granted.
- One change run fixes the accepted items without committing, with changes kept or reverted per file and attributed to items as a claim.
- Replies are drafts; a reply naming a commit not on the branch is refused at publication.
- Evaluation and reply drafting each have their own built-in prompt.
- Evaluation can take a further read-only turn from the author's words, and replies are drafted before any commit exists and name none.

**Boundary:** Nothing is posted, resolved or marked Done by an agent. Needs RFC-BPR-0115's change runs and RFC-BPR-0110's local-draft sessions first.

## publish-response

One press pushes the commits and then posts the replies, and Home stops calling the pull request the author's move once the reviewers have been asked again.

**Work:** `BPR-2112`, `BPR-2113`, `BPR-2114`

**Prerequisites:** feedback-items

**Completion:**

- The plan is exact and finite; push precedes replies; a failed push posts nothing.
- A partial failure resumes only the remainder and never posts a reply twice.
- Nothing is resolved or requested that the author did not tick.
- A changes-requested pull request reads Waiting once every requesting reviewer has been asked again and no conversation awaits the author.
- RFC-BPR-0098's live text is reconciled with that change.
- The one press commits exactly the files the workflow's runs changed and the author did not revert, through the author's own Git, before the push, and leaves other worktree changes named and untouched.
- Re-request review is ticked by default for reviewers who requested changes, and a held-back reply is not posted.
- RFC-BPR-0122, 0123 and 0124 carry amendment A8 in their live text.

**Boundary:** The one press makes the commit of the workflow's changes through the author's own Git (amendment A8, 2026-12-07); no force push, merge or approval action, and no agent commit. Needs RFC-BPR-0114's Push first. Usable with replies written by hand, so it does not wait on agent-feedback-work.
