---
schema: "implement-rfc.card.v1"
id: "BPR-2661"
title: "0.6.0 build 176: BPR-2660's deferred epoch handoff runs inside the publishing pass on macOS, application_logging blocks on a full stderr pipe, and the app source digest is stale"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 176 (2739fc0bf), macOS Release qualification","related_cards":["BPR-2660","BPR-2658","BPR-2317","BPR-2120"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"application_commit_filter_public_path passes three times on the macOS dev preset; it failed every run before the change at 'Commits can be opened before the first epoch handoff'."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"application_worker_executor's new pass-boundary check fails three of three runs against BPR-2660's single-timer deferral and passes with the post-then-timer deferral."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"test_application_logging --full-log with stderr on an already full pipe: build 176's Release binary hangs until a 40 s backstop; this branch's completes (9.6 s Debug). application_terminal_diagnostics passes."}},{"criterion":"AC4","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"application_review_round_trip_composition_contract and application_composition_source_contract pass with the resealed digest a4720cf0…."}}]
---

# BPR-2661: BPR-2660 regressions in 0.6.0 build 176

## Finding

0.6.0 build 176 (`2739fc0bf`, which includes [[BPR-2660]]) failed four
macOS Release rows.

1. `application_commit_filter_public_path`: "Commits can be opened before
   the first epoch handoff". BPR-2660 queued a large review's first epoch
   handoff with `decision_executor::post_after_input`, which the Qt lane
   ran from a 1 ms precise single shot. The publication's turn takes far
   longer than 1 ms, so the timer is already due when it ends, and the
   Cocoa dispatcher fires a due timer in the same `processEvents` pass.
   The handoff therefore ran before the pass that published the Overview
   returned, and the course (standing in for the reviewer) had no turn
   before it. A trace of the course's opening loop showed the snapshot
   held and the reading destination set at the first check after the
   publication, in every run. With `post` (before BPR-2660) the handoff
   waited for the next pass, because Qt never delivers a post in the pass
   that posted it.
2. `application_terminal_diagnostics`: a 10 s subprocess timeout in
   `application_logging --full-log`. Not load: BPR-2660 made the logging
   course print each wait's name to `std::cerr`, and this row runs
   `--full-log` with stderr on a pipe it has already filled. The first
   write blocked until the backstop killed the course. Build 176's Release
   binary, run the same way by hand, hangs past 40 s; with stderr free it
   finishes in 5.6-5.7 s on this Mac (three runs), so the 10 s Release
   backstop is not resized.
3. `application_review_round_trip_composition_contract` and
   `application_composition_source_contract`: BPR-2660 changed
   `window_review_lanes.cpp/.hpp` and `observed_completion_lane.hpp` and
   left the production application source digest from [[BPR-2658]].
4. `application_address_feedback_public_path`: not this cause. Its
   `conversations-v1` fixture (about ten files and twenty-one
   conversations) is under the read host's 100-record large-projection
   threshold, so its first handoff is delivered directly and never
   reaches `post_after_input`. Build 176's own Release app passes the
   course three times in a row here (11 s each), and so does this branch
   (dev preset, 18.3 s each). The build 176 row's output was not
   available to this card; its failure stays unexplained until that log
   is read.

## Change

- `event_loop_executor::post_after_input` posts first and starts the 1 ms
  precise timer from the posted task. The post ends the current pass on
  every dispatcher; the timer then still runs after the input, timers and
  painting already due, which is what BPR-2660 measured on Linux and
  Windows.
- `worker_executor_tests` checks that a deferral queued in a 20 ms turn
  has not run when the pass that ran the turn returns, and runs in a later
  pass.
- `application_logging_tests` sends each wait's progress line through
  `record_terminal_diagnostic`, the course's own bounded terminal queue,
  which drops and counts a record it cannot deliver instead of blocking.
- The composition contract's app source digest is resealed to
  `a4720cf00a0d57e58c32c8f3f277c0ec4ff3c191168eed98f708320c66718a20`,
  the source BPR-2660 left; this card changes no `src/app` file.

No test assertion was weakened.

## Evidence

macOS (Apple silicon), dev preset (Debug), this branch:

- `application_commit_filter_public_path`: failed before the change at
  the AC1 assertion (two runs); passes after, three of three (27.5,
  26.2, 25.6 s). `application_address_feedback_public_path` passes three
  of three (18.3 s each).
- `application_worker_executor`: the new check failed three of three runs
  against BPR-2660's executor; passes with this one.
- `application_terminal_diagnostics`, `application_logging*`,
  `application_github_window_read_host`, both composition contracts,
  `application_unavailable_diff_public_path`,
  `application_first_tab_comparison` and the large-review functional rows
  pass. The large-review timing rows (`responsiveness`, `launch`,
  `active_work`, `pathological`) miss Debug budgets, including
  `composition_startup_render` and launch markers that precede the
  handoff; Debug timings are nongating and recorded without credit.
