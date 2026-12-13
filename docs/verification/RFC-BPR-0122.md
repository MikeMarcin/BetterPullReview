# RFC-BPR-0122 verification

BPR-2107 verified the `feedback-items` milestone of `address-review-feedback-v1`
under owner amendment A8. The immutable RFC base is
`91cce126bf211865298f58c79ba86e09bc2b077a`. RFC-BPR-0098, 0108 and 0111 are
Auto-Verified. The implementing cards BPR-2105 and BPR-2106 and the A8
workflow prerequisite BPR-2571 are Done.

## Baseline reconciliation

- The association in `2559a297e` and `e29365457` uses the local draft host's
  verified repository, checked-out branch and commit relationship. The same
  public button reopens an associated draft.
- The item list, placements and private dispositions in `a59496fd7` and
  `590524a90` consume the read review, comments and head checks. The host reads
  exact reviewer lines and the core chooses whether they can be placed on the
  candidate. No disposition invokes the publishing host.
- The A8 stage selection in `24c1749d6` uses the current evaluation and observed
  draft state. BPR-2107 presents the agent action and its manual variant on the
  entry surfaces, consumes each press for its own draft and only starts an
  evaluation with an eligible agent and the observed stage. Required failed
  checks can enter from Overview as Fix the failure.

## Owner acceptance

AC07 **Accept**, saved 2026-12-10 UTC. The frozen build of `2117ee17a999`
served the signed-in author's conversations-v1 fixture on a matching worktree
one commit ahead, with ten items placed, one changed line, four conversations
waiting on the reviewer and six resolved. Decision `8cc3f1d5-250e-41c3-bd82-206d78e59f33`
in session `2d1c5af48444aeb7841f14035f14d7a3` at handback 113 applied to
`feedback-item-cards`, fingerprint
`c43dbe03c7a1b488f83d3ad4bd7df68f9fb56b370ca43c36fc46f649302c6020`.
[BPR-2106](../issues/60-done/BPR-2106-feedback-items-placement-and-dispositions.md#owner-look).

The owner also accepted the later Feedback drawer redesign on frozen
`2832b15ac`, session `92dd4a6f11ae6a648440fb4f7d2d7d7e` on 2026-12-11.
[BPR-2607](../issues/60-done/BPR-2607-evaluate-feedback-select-items-and-code-reference-links.md).

## Current desktop verification

At `60b05d26c` the Home button keeps its agent cue when the author changes
grouping, hides state headers or removes the agent. The flat-list regression
failed before the correction. A host mismatch neither supplies items nor
authorizes an evaluation. A manual choice opens the associated draft, and
a matching press at the first stage starts exactly one evaluation.

The macOS dev checks include `core_address_feedback`, `core_feedback_items`,
`core_feedback_workflow`, `qt_home_list_scale_100`, `qt_workbench_window_scale_100`,
`qt_pull_request_overview_page`, `application_address_feedback_public_path`,
`application_overview_feedback_public_path` and
`application_feedback_evaluation_desktop_public_path`. The worktree course
exercised same, ahead, behind, diverged, wrong repository and wrong branch.
The evaluation course inspected the returned item's New reply badge and
its removal after resolution. The source and mutation inventory checks passed.

Before the final Home grouping correction, the three desktop entry courses
and `application_home_open_feedback_public_path` also passed with jitter seed
2107, time scale 3, two contention workers and 125% font stretch. The latter
covers Home's opening progress. The grouping regression separately covers
the agent cue.

## Designated live exercise

The offscreen desktop opened MikeMarcin/BPR-Test #224 through Overview's
manual action. MikeMarcinTest had requested changes with two conversations
and one review summary. The worktree was one commit ahead. Exactly one
unchanged line was placed. The changed line had no candidate placement.
Fix persisted on the local draft. The driver compared HEAD, branch, refs,
index, status, file bytes, FETCH_HEAD and the GitHub review snapshot before
and after the desktop exercise. All were unchanged. It closed the pull
request and removed its temporary branch. No paid agent ran.

The GitHub head was `4d85223f806c8fde4c3eaf59d57d54794cf3f268` and
the local candidate was `99c72a1217e1eb5fb945ad2481df20e4c016b60a`.
This run included the draft and hostname checks and preceded only the
Home grouping cue correction. It did not exercise live agent evaluation.
A first attempt on #222 timed out because the clone lacked a base tracking
ref. The driver supplied that ref before launch on #223 and #224. Both
passed. The driver closed the earlier pull requests and removed their branches.
