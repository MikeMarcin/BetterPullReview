---
schema: "implement-rfc.card.v1"
id: "BPR-0944"
title: "Keep the available later file when the earlier side is missing, and explain it in the left pane"
status: "Parked"
rfcs: []
depends_on: []
priority: P1
metadata: {"source":"BPR-0943 exact selected endpoint diagnosis","owner_decision":"B: show the later file and allow line comments (2026-12-12, attended handback 16)","owner_deferral":"2026-09-20 RFC-0013 closeout amendment; investigate later, do not implement in the selected-diff closeout","origin_rfc":"RFC-BPR-0013","mandate_revision":"r4","disposition":"owner-deferred follow-up; not an RFC0013 closeout dependency","trimmed_20261207":"AC1-AC3 moved to BPR-1560 (Done); AC4 and AC5 remain","milestone_plan":{"id":"bpr-0944-later-file","path":"docs/rfcs/plans/bpr-0944-later-file/milestone-plan.json"}}
parked_on: "human-review"
acceptance: [{"criterion":"AC4","outcome":"pass","revision":"adcf27754e2ae67c631499b869e00836ca45c248","evidence":{"kind":"command","detail":"application_selected_file_safety_public_path and its jitter rerun with seed 944. The composed installed-Git fixture opened the verified later file without an earlier document or change markers, posted on the exact head path and line, held an off-hunk comment until explicit Post on file, and recovered both panes. The epoch host, review mutation host, genuine merge-base path, core and Qt checks also passed."}},{"criterion":"AC5","outcome":"pending","revision":"adcf27754e2ae67c631499b869e00836ca45c248","evidence":{"kind":"artifact","detail":"Native Cocoa offscreen capture and protected look 3d8a754f3ad17c61bbca6ae54c750582 at /Users/jaeger/.attended-review-state/bpr-0944-2026-12-12.vQ8JXRTa/state. Candidate missing-earlier-file-look, fingerprint f1ab1cf3f499479a61f78afb0eed9ec49f9defce1c4972805c88af2c95e92777, setup cursor 3, frozen executable SHA-256 4e21bb9d1c8df9e7c82f6836a72d3ce00e046a5d65234858f8818ec8baea6dfc."}}]
---

# Keep the available later file when the earlier side is missing, and explain it in the left pane

## Trimmed to AC4 and AC5 (2026-12-07)

[[BPR-1560]] (Done) took this card's AC1 to AC3: Whole PR now compares from
the merge base GitHub names for the head and the base branch tip, as GitHub's
Files changed does, with its acquisition, unavailable behaviour and the
diverged, rename and force-push courses. What is left here is the
presentation of a comparison whose earlier side is missing, which no code
does yet (hygiene audit, 2026-11-15). The original AC1 to AC3 text is in this
card's history before this change.

## The request

The owner's 2026-09-20 screenshot (inspected outside the checkout; no
private paths, OIDs, bytes or pixels are kept) showed the missing-earlier
refusal clearing both panes and placing its explanation above them. The owner
wants the available right-side file to stay useful and the missing-earlier
explanation to occupy the left pane. [[BPR-0943]] made the missing selected
endpoint explicit; it must stay explicit, never silently substituting another
commit or rewriting a retained anchor.

## Owner-deferred follow-up — 2026-09-21

Owner amendment r4 transferred this work out of RFC-BPR-0013's terminal
acceptance; the
[amended RFC](../../rfcs/RFC-BPR-0013-performance-resilience-resource-limits.md#owner-amendment-r4--2026-09-21)
and [ledger](../../verification/RFC-BPR-0013.md#owner-amended-closeout-r4--2026-09-21)
retain its origin. It is no RFC's closeout dependency.

## Parked on the owner's decision (2026-12-08)

An agent read the card against main at `db4f478c0` before building anything.
AC4 and AC5 are buildable, but they leave the product contract open (the
card's own `decision_required`), and the case they serve has changed since
the owner asked.

### Where main is

- The owner's 2026-09-20 screenshot was a modified file whose *base branch
  tip* lacked the path, while GitHub's M was against the merge base
  ([[BPR-0943]]'s diagnosis). [[BPR-1560]] now compares Whole PR from the
  merge base GitHub names, as Files changed does, so that case no longer
  reaches the refusal: the path is in the merge base.
- The refusal is still reachable where the earlier selected material cannot
  be read: an earlier pushed head GitHub no longer serves (a force-push whose
  old head is gone), a merge base that cannot be fetched, or a Git cache
  object that does not match. `run_modified_missing_endpoint_course` in
  `tests/end_to_end/setup_destination_public_path_tests.cpp`
  (`ModifiedMissingEndpointCourse`) drives it today: both panes clear, and the
  status line says "Comparison unavailable … earlier selected revision".
- Nothing presents a one-sided comparison yet. The diff result, its line
  correspondence and every publication anchor assume two documents, so AC4
  needs a new result kind through the epoch host, the diff workbench and the
  drawer, not a presentation tweak.

### The question

What should a file whose earlier side cannot be read show, and what may the
reviewer do there?

- **A. The later file, read-only, explanation in the left pane** (AC4 and
  AC5 as written). The right pane shows the head's file, the left pane says
  why the earlier side is missing and how to recover (Refresh, or choose
  another comparison). No change marks, no next or previous change, no line
  comments, suggestions, tour stops or agent asks on it: with no earlier side
  there is no diff to anchor them to. Cost: a one-sided result kind through
  core, the epoch host, the workbench and the composed course; one owner look.
- **B. As A, and line comments allowed on the later file.** A comment is
  anchored to the head line and goes through the existing placement and
  [[BPR-2454]] warning (GitHub decides whether it attaches; Post on file
  otherwise). More useful, but it is the first place a comment is written
  without a diff the reviewer can see, and the placement can only be checked
  once GitHub's own diff of the file is read.
- **C. Keep today's refusal, and move its explanation into the left pane**
  (AC5 alone). Both panes stay empty of code; the left pane carries the
  explanation instead of the status line. Smallest change; the later file is
  not shown.
- **D. Close the card as superseded by [[BPR-1560]].** The reported case is
  fixed; the remaining cases are rare and already explicit.

**Recommendation: A.** It is what the owner asked for on 2026-09-20 (keep the
available file useful), it keeps [[BPR-0943]]'s rule that a missing side is
never fabricated, and it adds no new way to write a comment. B can follow if
the read-only file proves too limiting.

When answered: A or B moves the card to Ready with the chosen anchoring rule
written into AC4; C trims AC4; D closes it in Done with
`metadata.resolution: "superseded"` naming [[BPR-1560]].

## Owner decision — 2026-12-12

The owner selected B, “Show the later file and allow line comments,” in session
`87e0648c1b41789c1978a68a231a702e`, handback 16, at question revision
`6959a3f73`. This adopts option A's later-file presentation and recovery
guidance, plus exact-head plain line comments and their existing placement
and warning flow. AC5 still requires the frozen implementation look.

## Acceptance

- AC4: When the earlier selected material is unavailable but the later file is
  verified and readable, preserve/render the available right-side file rather
  than clearing both panes. Keep the partial/unavailable comparison explicit;
  do not fabricate a two-sided diff, correspondence or publication anchor.
  Allow plain line comments on the exact, verified current head path and line.
  Use GitHub's own diff to check placement and the existing BPR-2454 warning
  and explicit Post on file action when a plain comment cannot attach.
- AC5: Put the missing-earlier explanation in the left pane, with accessible
  text and appropriate dark/light/high-contrast presentation. Prove loading,
  cancellation, file/epoch changes and recovery cannot retain stale source or
  stale explanations through the production composition and safe native renders.

Load `frontend-design:frontend-design` before the Qt work. An owner look on a
frozen build with a fixture that holds a missing-earlier file closes the presentation criterion.

## Verification and execution record

Candidate `adcf27754e2ae67c631499b869e00836ca45c248` passed
`application_selected_file_safety_public_path` through the installed-Git and
GitHub fixture composition. It renders the verified later file, rejects stale
file selection, and restores both panes when another comparison is available.
The course posted an inline comment at the exact head line and held an off-hunk
comment until the reviewer chose Post on file, with the exact head line link.
The jitter rerun passed with seed 944, time scale 3, two contention workers and
font stretch 125.

The composed captures covered light, dark and high contrast. The frozen Release
launcher opened the missing-earlier fixture on `review.cpp`. Cocoa offscreen
reproduced its left explanation and later file with the same frozen executable.
AC5 awaits the owner's look in attended review `3d8a754f3ad17c61bbca6ae54c750582`,
state `/Users/jaeger/.attended-review-state/bpr-0944-2026-12-12.vQ8JXRTa/state`, handoff cursor 3.
