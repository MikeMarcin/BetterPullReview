---
schema: "implement-rfc.card.v1"
id: "BPR-2664"
title: "A fix run shows its work product, and a branch behind its pull request is recovered before the run"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2664--BPR-2664--f8f39f1a2267.json","found_by":"owner, 2026-12-17: \"I have no idea what it was trying to push or what it changed I never got to see any work product of addressing the feedback to fix. Nothing is in this update or chat or the feedback report tab just a black hole of visibility. I hate that.\"","related_cards":["BPR-2633","BPR-2663","BPR-2572","BPR-2109","BPR-2112"],"related_rfcs":["RFC-BPR-0145","RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0124","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before the report's result line, its Fetch and Update and the session's words were designed"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_fix_product|core_local_draft_change_run|core_author_worktree|core_change_session_chat)$'", "detail": "Passes: the run's product (no change, files, a moved branch, each item, the reverted, the kept) with its headline and Markdown; the recovery step for every head state; a response with nothing to send plans no push; fix_feedback blocked on PullRequestAhead and no other run; more refs than are named kept as a count and a digest that finds a move; refs/stash read and a stash made during the run reported."}}, {"criterion": "AC2", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(local_draft_change_run|author_worktree)$'", "detail": "Passes on real repositories: a refused start is the projection's Refused with the reason and a NotStarted turn; GitHub's branch is read again before recording and a moved pull request starts no run; a run that stashes its edit reports the stash; 4,097 tags still run and a tag made by the run is found; a run with the agent is kept across a reopen of its draft. update_existing judges, fetches, fast-forwards and judges again; Update is offered beside Open while the bound worktree is behind; uncommitted changes and diverged history are refused by name with the worktree, its change and its commit as they were, nothing stashed."}}, {"criterion": "AC3", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_feedback_response_desktop_public_path$'", "detail": "Passes (scenario behind) through the real composition with a hosted bare repository whose branch gained a commit: This update says the standing and not Push refused; Implement is unavailable and says why; a press starts nothing; Fetch and Update in the report refuses uncommitted changes by name with the worktree as it was, then fast-forwards to GitHub's commit with nothing pushed, GitHub not written and the report still in front; Implement asks for Refresh, then a run that changes nothing says 'The run changed no file and made no commit.' with each item and the agent's reason, no push refusal, and the session's turn says what was found after it."}}, {"criterion": "AC4", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_drawer_surfaces_fit_scale_(100|125|200)$'", "detail": "Passes at 100, 125 and 200 percent: Author's tabs with a branch behind its pull request never pan, and This update's Fetch and Update is whole at every width."}}, {"criterion": "AC5", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <changed sources>; python3 scripts/verify_architecture_boundaries.py --root . --gate architecture|core; python3 scripts/verify_documentation.py --root .", "detail": "Format check passes; clang-tidy passes on the changed sources; architecture_boundaries and core_dependency_boundary report 0 violations (run with the main checkout's engine, since the MASK rule skill is not deployed in this worktree); application_review_round_trip_composition_contract passes with its pins unchanged; DOCUMENTATION_OK."}}]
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

So no edit was lost or sent elsewhere, and no push was tried. With no change
and no commit left, one of two things happened, and the code cannot say which
on the owner's machine: the run never started (below, the nearest match), or
the agent ran and changed nothing. A third was possible and unreported: an
agent that put its edits away with `git stash` leaves the same clean
worktree. In every case the one prominent line was the unrelated banner.

Two real defects sit under that:

1. A fix run could start on a branch the pull request was ahead of, so
   whatever it did could not be pushed, and nothing offered to bring the
   branch up first. The head only said "pull in your worktree".
2. The run's outcome was not said as an outcome: no line said the run
   changed nothing or did not start, and the one prominent line was about a
   push.

## Reproduced with the Fixture agent

A separate diagnostic pass ran the real composition with the Fixture agent on
a worktree whose hosted branch was ahead, and found the nearest match to the
owner's case: **the fix run never started, and nothing said so.** A failure
before the agent is launched (the worktree could not be recorded: more than
4,096 branches and tags, or Git not answering within its deadline) set
`Failure` on the projection without `Ended`, and the report's card showed a
run only while it ran or once it ended. Draft replies then stayed disabled
behind Implement's pending flag. The run's kept turn went to the `changes`
thread, which no surface read before [[BPR-2663]].

## Change

1. **A branch its pull request is ahead of starts no fix.**
   `core::change_run_facts::PullRequestAhead` and
   `change_run_block::pull_request_ahead` block `fix_feedback` (other runs
   are unaffected). The change host reads GitHub's branch again before it
   records the worktree (`set_recheck`, composed to the Changes host's Check
   Again) and decides once more. Implement, Fix accepted items, an item's
   Fix and Iterate… are unavailable and say why
   (`core::decide_feedback_recovery`).
2. **Fetch and Update first.** `author_worktree_host::update_existing`
   judges the associated worktree, runs [[BPR-2633]]'s fetch and
   fast-forward where the core plans it, and judges it again.
   `decide_worktree_offer` offers Update beside Open for a bound worktree
   that is behind (`worktree_row_facts::Behind`, `set_behind`). The button is
   in the report's head and in This update under its standing line; the head's
   words say
   what the press does instead of "fetches nothing for you". The shown draft
   is read again in place afterwards, so the report stays in front.
3. **The banner.** "Push refused" is said only of a push that was pressed
   and refused. The standing state reads "#N has commits this branch does
   not. Fetch and Update before pushing. Nothing was sent; nothing is
   forced." A commit's own failure message was already preferred over the
   standing line and still is.
4. **A run that does not start is visible.** The host's `refuse` sets
   `local_change_projection::Refused` with the reason, records a turn
   (`local_change_turn::NotStarted`, "BetterPullReview did not start this
   run. …") and publishes; the card shows "The run did not start" and names
   the words as BetterPullReview's; Implement's and Iterate's pending flags
   are let go; no item of such a run is recorded.
5. **The run's product.** `core::feedback_run_product_of` and
   `feedback_product_headline` say what the run left ("The run changed no
   file and made no commit."), with the agent's own reason and each item it
   was asked; the report shows it above the changed files and the run's turn
   in the Changes session carries it under the agent's account
   (`change_session_run::Product`). When the host no longer holds the run,
   the report says it from what the draft keeps
   (`feedback_kept_product_of`).
6. **Many refs.** Past `maximum_recorded_refs` the record keeps a count and
   one SHA-256 (`recorded_worktree::RefDigest`); a moved ref is found and
   said, not named. Reads fail by name with Git's own reason.
7. **A run in flight is kept** when its own draft is read again (a title
   edited, the branch moved by the run): `local_draft_change_host::open`
   keeps it, and the composition does not close the host under it.
8. **The stash** (`refs/stash`) is recorded before and after: a run that
   puts its edits away leaves no file changed and no commit, and the report
   now says "The stash changed during the run…".

## Not done here, and why

- **Diverged history is refused by name, not merged.** A merge commit in the
  author's worktree is what `arch.author-worktree-commands` forbids
  ("merge other than by fast-forward") and [[BPR-2633]] chose. Lifting that
  rule is the owner's decision.
- **Diagnostic log lines** for a change run's start, refusal and end and for
  a refused push. The log is a typed port with its own schema and tests, and
  the local-draft composition holds none for these hosts. It needs its own
  card.
- **Leaving the draft while a run is in flight** (another draft opened, the
  window closed to Home) still stops the run without a kept turn: the turn
  could only be written to a draft that is no longer open. Asking before
  leaving needs its own card.
- **Refresh after Fetch and Update.** The draft's candidate is behind the
  worktree after the fast-forward, so the standing rule asks for Refresh
  before a run, and Implement says so. Whether the update should refresh the
  draft itself is a question for the owner's look.

## Acceptance

- **AC1** Core: the product (no change, files, a moved branch, each item,
  the reverted, the kept), its headline and Markdown; the recovery step for
  every head state; a response with nothing to send plans no push; the
  feedback-fix block; refs past the bound by digest; the stash; Update
  beside Open (`core_feedback_fix_product`, `core_local_draft_change_run`,
  `core_author_worktree`, `core_change_session_chat`).
- **AC2** Host, on real repositories: a refused start is the projection's
  and a kept turn; GitHub's branch is read again before recording; a stash
  made by the run is reported; more than 4,096 tags still run; a run is kept
  across a reopen (`local_draft_change_run`). `update_existing` fetches and
  fast-forwards the bound worktree, is offered beside Open, and refuses
  uncommitted changes and diverged history by name with the worktree as it
  was (`author_worktree`).
- **AC3** Through the real composition with a hosted branch that is ahead:
  the standing is not said as a refused push; no run starts; Fetch and
  Update is offered in the report and This update, refuses uncommitted
  changes by name, then fast-forwards with nothing pushed and the report
  still in front; a run that changes nothing says so in the report and in
  its session, item by item, with the agent's reason
  (`application_feedback_response_desktop_public_path`, scenario `behind`).
- **AC4** This update with Fetch and Update fits at every width and scale
  (`qt_drawer_surfaces_fit_scale_100`, `_125`, `_200`).
- **AC5** Format, tidy, the architecture gates and the documentation gate.

## Awaiting the owner's look (2026-12-17)

Attended-review session `071024a4e5b71447fbfa3eccc7597022`, external state
directory `/Users/jaeger/bpr-attended-review/fix-run-visibility-v001/attended-review`.
Lifecycle: initialized, three candidates ready and protected, none answered,
not served. Its offline page is `review.html` in the state directory.

The frozen tests-on build is
`/Users/jaeger/bpr-2664-fix-run-visibility-v001.xrclhubl`, frozen from
50a2a55fa213 (the lane's HEAD at the freeze) and checked by each launcher's
own `--check`: Fixture agent only, a local Git repository, nothing reaches
GitHub.

This card's candidates are `behind-pull-request` (launcher
`launch-response-behind.py`) and `no-change-run` (launcher
`launch-response-no-change.py`). The first also asks, in its note, whether
Fetch and Update should refresh the draft: Implement still says "Refresh
first" after it, as after any branch move.

## Owner verdict

Attended session `071024a4e5b71447fbfa3eccc7597022` (state `/Users/jaeger/bpr-attended-review/fix-run-visibility-v001/attended-review`, handed back 2026-12-18): `fix-run-chat-session`, `behind-pull-request` and `no-change-run` all accepted, no notes. Host stopped and frozen build removed.
