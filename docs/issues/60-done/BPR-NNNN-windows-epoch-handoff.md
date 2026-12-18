---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "0.6.0 build 178 Windows: the deferred first epoch handoff lands at a different pass than on macOS, and two courses fail"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 178 (09893c446), windows-x64 qualification","related_cards":["BPR-2660","BPR-2661","BPR-2317"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"application_header_source_navigation_large fails on macOS at 'accepted Review with no selected file disables command with reason' once the handoff lands two passes after the publication, as it does on Windows; it passes with the course's epoch wait in five runs, one of them jittered."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"application_worker_executor's new pass-count check fails against a single post (the deferral runs in the next pass) and passes with the two-post deferral; BPR-2661's checks still pass."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"macOS dev preset: application_feedback_response_across_windows_public_path, application_commit_filter_public_path, application_first_tab_comparison, both composition contracts, test_waits_contract and coding-format-check pass."}},{"criterion":"AC4","outcome":"pending","revision":"next 0.6.0 qualification","evidence":{"kind":"command","detail":"Windows Release suite containing this branch; application_feedback_response_across_windows_public_path's 60 s epoch wait was not reproduced off Windows."}}]
---

# BPR-NNNN: the deferred first epoch handoff on Windows

## Finding

0.6.0 build 178 (`09893c446`, with [[BPR-2660]] and [[BPR-2661]]) failed
two Windows rows that passed through build 175. Builds 176 and 177 never
reached the Windows test run, so 178 was the first Windows run of the
deferred handoff.

1. `application_header_source_navigation_large`: "accepted Review with no
   selected file disables command with reason", 3.5 s into the course.
2. `application_feedback_response_across_windows_public_path`: "the
   window's comparison epoch is ready" expired after 60 s. The
   `registerTimer ... 28500000 ms` warning beside it is a 7 h 55 min
   precise timer that `timeSetEvent` cannot hold; Qt falls back to a
   coarse timer. It is not this timer.

## Cause

`event_loop_executor::post_after_input` posted, and the posted task
started a 1 ms precise single shot. Where that timer lands depends on the
dispatcher. Qt 6.12's Win32 dispatcher runs a precise timer on a
multimedia timer thread, which posts a `QTimerEvent`. Each pass sends
the posts queued before it began, so the handoff ran at the start of
the second pass after the publication, ahead of that pass's input and
coarse timers. Cocoa often fires the timer in the pass that started it.

Row 1 is a race in the course. It entered Review and asserted the
accepted Review's reason without waiting for the epoch. With the
handoff two passes after the publication, Review settles first. The
epoch is then `inactive`, and the command's status tip says "The
changed-file catalogue is unavailable. Refresh the pull request." To
reproduce this on macOS, give the deferral Windows' delivery (two posts).
The row then fails in two runs of two with that tip and
`EpochStatus == inactive`. A 300 ms deferral fails it the same way.

Row 2 is not explained. On macOS the course passes with the deferral
delayed by 20 ms, 300 ms or 2 s, with Windows' delivery, with Windows'
15 ms `Sleep(1)` in the state wait, and under eleven jitter seeds. No
path was found that loses the handoff. A read host drops a pending
handoff only when another snapshot is installed, and both install paths
deliver or complete it. The Win32 timer path delivers its event too.
The Windows output carries nothing but the expired wait.

## Change

- `post_after_input` posts a post and uses no timer. The first post ends
  the pass that queued the deferral. The next pass delivers the input,
  timers and painting already due. The task runs in the pass after that.
  This is the same on every platform, and it no longer needs a timer
  thread, a `timeSetEvent` slot or the `WM_TIMER` fallback that queued
  messages can starve.
- `worker_executor_tests` counts passes in `processEvents` calls. The
  deferral runs no sooner than the second pass after the pass that
  queued it. The check fails against a single post. BPR-2661's
  checks are unchanged.
- `header_source_navigation_public_path_tests` waits for the review's
  comparison epoch to be ready before it asserts what an accepted
  Review's command says.

No `src/app` file changed, so the app source digest stands.

## Evidence

macOS (Apple silicon), dev preset (Debug), this branch:

- `application_worker_executor`: passes. The new check reports the
  deferral in pass 3 when it was queued in pass 1. With a single post
  it reports pass 2 and fails, three runs of three. The old timer
  reported pass 106-169 in a spin with no sleep.
- `application_header_source_navigation_large`: passes 5 of 5, one of
  them with `BPR_TEST_JITTER_SEED=2667`;
  `application_header_source_navigation` passes.
- `application_feedback_response_across_windows_public_path`: passes 5 of
  5, one of them jittered.
- `application_commit_filter_public_path`,
  `application_first_tab_comparison`,
  `application_review_round_trip_composition_contract`,
  `application_composition_source_contract`, `test_waits_contract` and
  `coding-format-check` pass.

## Open

- AC4: a Windows Release run of both rows. If row 2 recurs, capture the
  read host's pending handoff, the window's `EpochStatus` and the epoch
  host's state at the expiry; its cause is still open.
- Linux timing for [[BPR-2660]]'s
  `paged_review_and_git_load_input_gap`. That card measured the timer,
  and the two posts give the same pass boundary on glib, but the gap was
  not measured again.
- Before the first handoff, a reviewer in Review sees "The changed-file
  catalogue is unavailable. Refresh the pull request." for the two
  passes the handoff waits. That reason reads as a failure, not as
  loading. This card leaves it as it is.
