---
schema: "implement-rfc.card.v1"
id: "BPR-2664"
title: "A fix run shows its work product, and a branch behind its pull request is recovered before the run"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2664--BPR-2664--f8f39f1a2267.json","found_by":"owner, 2026-12-17: \"I have no idea what it was trying to push or what it changed I never got to see any work product of addressing the feedback to fix. Nothing is in this update or chat or the feedback report tab just a black hole of visibility. I hate that.\"","related_cards":["BPR-2633","BPR-2663","BPR-2572","BPR-2109","BPR-2112"],"related_rfcs":["RFC-BPR-0145","RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0124","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before the report's result line, its Fetch and Update and the session's words were designed"}
acceptance: []
---

# BPR-2664: A fix run shows its work product, and a branch behind its pull request is recovered before the run

## What the owner saw

2026-12-17. The owner had merged main into the pull request with GitHub's
own button, so the pull request's head had commits the local branch lacked,
then ran a real Address feedback fix. When it ended, the one thing on screen
was a red line under **Commit 0 Files**:

> Push refused: #… has commits this branch does not. Nothing was sent;
> nothing is forced.

> I have no idea what it was trying to push or what it changed I never got to
> see any work product of addressing the feedback to fix. Nothing is in this
> update or chat or the feedback report tab just a black hole of visibility. I
> hate that.

Afterwards the worktree had no local change and no local commit.

## What happened, from the code

Nothing was pushed, nothing was attempted, and nothing the agent wrote was
lost or sent elsewhere:

- **No push ran.** A fix run never pushes. `local_changes_host::push`
  returns before Git runs unless the core offers Push, and Push and post
  replies plans a push step only with a commit to make or a commit not yet
  on GitHub (`core::response_pushes`). The red line is This update's
  **standing** banner: `local_changes_panel` showed "Push refused: …
  Nothing was sent" whenever GitHub's branch had commits the worktree
  lacked (`behind`, `diverged`, `unknown_tip`), pressed or not. It read as
  a push that had been tried.
- **Nothing discards the agent's edits.** The fix, commit and push path
  runs no reset, checkout, clean, stash or worktree recreation in the
  author's worktree. Its only writes there are the agent's own, a Revert
  the author presses, the put-back of a file the author edited by hand and
  did not choose (Iterate… alone, which restores the author's bytes), and
  stage, commit and push. The resets and cleans in `installed_git_process`
  are the review workspaces' and never the author's worktree.
- **The run works where the draft is.** The agent's folder and working
  directory are the draft's own worktree (`local_change_subject::Worktree`),
  the folder the Feedback report names.

So with no change and no commit left, the run changed nothing: case (a),
with the correction that the flow did not go on to push. What the run itself
said (the report's "The run changed no file" card and each item's line) was
above a page that had moved on to drafting replies, and the only thing in
view was the unrelated banner. Why that agent changed nothing cannot be read
from the code; its own words were the card's "The agent says" line.

Two real defects sit under that:

1. A fix run could start on a branch the pull request was ahead of, so
   whatever it did could not be pushed, and nothing offered to bring the
   branch up first. The head only said "pull in your worktree".
2. The run's outcome was not said as an outcome: no line said the run
   changed nothing, item by item, and the one prominent line was about a
   push.

## Change

- **Core** (`bpr/core/feedback_fix_product.hpp`). `feedback_run_product_of`
  says what a fix run left: the files changed and not reverted, a branch or
  tag that moved, each item of the run with what came of it, and
  `no_change` when nothing did. `feedback_product_headline` says it in one
  sentence ("The run changed no file and made no commit.").
  `decide_feedback_recovery` says what a branch its pull request is ahead of
  can do: Fetch and Update where it only lacks commits, a merge by hand where
  each has commits the other lacks, and in both no fix run until then.
- **Host**. `author_worktree_host::update_existing` judges the associated
  worktree, runs BPR-2633's fetch and fast-forward when the core plans it,
  and judges it again; every refusal is BPR-2633's, by name.
- **Qt**. The Feedback report's head offers **Fetch and Update** while the
  core does, and says what it will do; Implement, Fix accepted items, an
  item's Fix and Iterate… wait for it and say why. After a run the report
  says the result above the changes, item by item, and the run's session
  turn says the same under the agent's account. This update's standing line
  says the branch's standing and its recovery, and "Push refused" only when
  a push was pressed.

## Not done here

Diverged history (the branch and the pull request each have commits the
other lacks) is refused by name with what to do, not merged. A merge commit
in the author's worktree is what `arch.author-worktree-commands` forbids
today ("merge other than by fast-forward") and BPR-2633 chose; lifting that
is a decision for the owner, not a side effect of this card.

## Acceptance

- **AC1** Core: the product (no change, files, a moved branch, each item,
  the reverted), its headline and Markdown; the recovery step for every head
  state; a response with nothing to send plans no push
  (`core_feedback_fix_product`).
- **AC2** Host, on real repositories with the hosted branch ahead:
  `update_existing` fetches and fast-forwards the associated worktree and
  hands it back; uncommitted changes and diverged history are refused by
  name with the worktree as it was (`author_worktree`).
- **AC3** Through the real composition with the Fixture agent and a worktree
  whose remote head is ahead: the report offers Fetch and Update and starts
  no run until the branch is at the head; a run that changes nothing says so
  in the report and in its session, item by item, with no push refusal shown
  (`application_feedback_fix_behind_desktop_public_path`).
- **AC4** The report with Fetch and Update and a result fits at every width
  and scale (`qt_drawer_surfaces_fit_scale_100`, `_125`, `_200`).
- **AC5** Format, tidy, the composition digest and the documentation gate.
