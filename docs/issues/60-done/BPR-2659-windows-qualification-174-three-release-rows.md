---
schema: "implement-rfc.card.v1"
id: "BPR-2659"
title: "Three Windows Release rows fail under 0.6.0 qualification load and two of them report nothing about why"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2659--BPR-2659--c356728d6f71.json","found_by":"0.6.0 release build 174 (da772c429), windows-x64 Release qualification, comprehensive profile; the same three rows failed identically in build 171","related_cards":["BPR-2532","BPR-2535"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"Each row passes solo on the build 174 Windows Release image: notification 4/4 (42.9-44.8 s), device binding restart 6/6 (30.7-31.0 s quiet, 43.6-50.1 s beside the WSL chain), babysat preparation 4/4 (15.4-16.4 s)."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"The changed notification script passes 2/2 on Windows against the build 174 image (39.4, 41.8 s); with its backstop forced to 4 s it fails as PROCESS_TIMEOUT naming the result and elapsed time."}},{"criterion":"AC3","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: the three rows pass 3/3 each; coding-format-check passes."}},{"criterion":"AC4","outcome":"pending","revision":"next Windows Release qualification","evidence":{"kind":"command","detail":"A full Windows Release suite containing this change: the three rows' results, any agent-setup: line, and the device-binding-restart: lines if that row times out again."}}]
---

# BPR-2659: Three Windows Release rows under 0.6.0 qualification load

## Finding

The 0.6.0 build 174 Windows Release qualification (MSVC, signing PC,
`--jobs 4`, with the Ubuntu WSL chain running at the same time) failed 3 of
1174 rows. Build 171 failed the same three rows with the same messages. The
suite schedules rows in the same order every time, so each row overlaps the
same neighbours. All three pass on macOS.

Evidence: `D:\BetterPullReview-release-v060\evidence\qualification174\release-qualification.log`
and `qualification171\release-qualification.log` (UTF-16). Solo reruns ran
one at a time in the interactive session, through scheduled tasks, against
the unchanged build 174 tree. Their logs are in
`D:\BetterPullReview-release-v060\temp\claude-diag\`. The WSL chain kept the
host at 35-64 % CPU for most of them.

| Row | Build 174 | Build 171 | Solo, build 174 image |
|---|---|---|---|
| `application_native_notification_attended_contract` | Failed, 67.63 s | Failed, 64.75 s | 4/4, 42.9-44.8 s |
| `application_device_binding_restart` | Timeout, 60.19 s | Timeout, 60.07 s | 6/6, 30.7-31.0 s quiet, 43.6-50.1 s with WSL load |
| `application_babysat_preparation_public_path` | Failed, 52.84 s | Failed, 50.40 s | 4/4, 15.4-16.4 s |

## Causes and changes

**Native notification: a backstop the same length as the budget, and a
headline that blamed the evidence.** The script runs four application
children, each with `--automated-run-budget-ms 25000` and an
`execute_process` `TIMEOUT 25`. The run budget starts only after startup
has scheduled the run, so the backstop always ends first. A slow child is
killed before it can refuse with `automated_budget_exhausted`. That breaks
the rule in `build-and-test-reference.md` that a child's backstop must
exceed its run budget. The signal-observation cut then checked only its
verdict and printed "signal-evidence cut false-greened" with empty output
and no result.

The courses take 9-11 s each when run alone on Windows. In both builds the
first three courses passed and the fourth produced no output at all. A
diagnostic kill at 4 s on Windows shows that a killed child keeps what it
has already written. A run that has reached its first tick prints
`NATIVE_NOTIFICATION_BUNDLE_IDENTITY`. So the build 174 signal-cut child had
not finished startup (an epoch fixture seed) when it was killed, which fits
a 25 s kill: 67.6 s total minus the first three courses' ~42 s. Its
neighbours included the workbench composition, review round-trip and
overview-since-review contracts. This is load, not a product failure. The
script then misreported it.

`tests/end_to_end/application_native_notification_attended_contract.cmake`
keeps the 25000 ms run budget and the row's 150 s timeout. Each child's
backstop is now 34 s, which is the budget plus room for startup and
shutdown; four children take at most 136 s. A kill now fails as
`PROCESS_TIMEOUT` with the result, elapsed seconds, backstop and budget.
The other failures also name the result and elapsed time. The
signal-observation cut separates a false green (exit 0 or
`TRAY_SIGNAL_OK`) from a run that ended before its
`tray_signal_count_mismatch` refusal. `application_queue_composition_contract.cmake`
has the same 25 s / 25000 ms pairing and passed in both builds; this card
leaves it unchanged.

**Device binding restart: load, with no evidence on a timeout.** The course
runs seven application lifetimes. On macOS about 26.5 s of its 29 s is
fixed real-time waiting: four device-flow polls or rotations of about 5 s
each and the preview course's 6 s retired-renewal deadline. On Windows it
takes 30.7-31.0 s when the host is quiet, the same as Linux (29.2-29.5 s
in builds 168 and 171) and as 0.5.5 (35.8-36.0 s in suite). So there is no
product regression. Beside the WSL chain alone it took 43.6-50.1 s. In the
suite it overlaps `application_device_binding_relaunch`,
`application_device_binding_launch_renewal`, the appearance contracts and
epoch maintenance. In build 174, relaunch took 55.7 s there against 9.6 s
solo, and launch renewal took 155.9 s. Load pushed restart past its 60 s
row timeout.

The row timeout is unchanged. It is a release decision whether this
course's 60 s timeout (about 2x a quiet run) should follow the
three-times-isolated sizing guide. Its siblings have 180 and 240 s.

The course did have a defect that hid the cause. It printed nothing until
it passed, and BPR-2535 gave each of its 21 waits a 60 s ceiling, the same
as the row timeout, so no wait could name itself before CTest killed the
course. Both builds left an empty `***Timeout`.
`tests/end_to_end/device_binding_restart_tests.cpp` now prints
`device-binding-restart: <wait> elapsed_ms=<n>` to unbuffered stderr after
each wait. The next timeout will show the last step reached and the time
it took. Pass and fail behaviour are unchanged.

**Babysat preparation: the one-press Check wait that BPR-2532 retired
elsewhere.** The course pressed Check once and gave Ready 45 s. Both
builds failed at exactly that wait ("Check it works passes on the stub
claude") after ~50 s. The check's status and version runs are each allowed
15 s (`agent_status_timeout_milliseconds`). Under suite load one can time out, and the check then fails. A person
would press Check again, but the course waited without saying how the
check ended. The neighbours included
`application_profile_window_review_restoration_public_path` (370 s) and
`application_babysat_update_reasons_public_path`. Run alone, the check
passes and the course takes 15-16 s.

`tests/end_to_end/babysat_preparation_public_path.cpp` now uses
`e2e::finish_agent_setup`, as BPR-2532 made its courses do. It waits out a
running check, prints a failed check's rows and presses Check again (three
presses at most), and names the rows if it gives up within 120 s. The row's
timeout stays at 180 s. Nine other courses still use the copied one-press
wait. None of them failed here.

## Verification

- Windows, build 174 Release image, solo, one row at a time in the
  interactive session: the three rows pass 4/4, 6/6 and 4/4, as in the
  table. `application_device_binding_relaunch` passes 2/2 (9.6, 9.9 s).
- Windows, the changed notification script run against the build 174
  image: 2/2 pass (39.4, 41.8 s). With the backstop forced to 4 s it fails
  as `native notification positive: PROCESS_TIMEOUT (Process terminated
  due to timeout) after 4 s; backstop 4 s, run budget 25000 ms`. The two
  C++ changes were not built on Windows.
- macOS arm64, dev preset (load average 14-18): the three rows pass 3/3
  each. The restart course printed the timings above. Coding format
  check passes. clang-tidy 22 on the restart course passes. On the babysat
  course it reports only three `performance-avoid-endl` findings on
  existing attended-sample lines (305, 314, 318) that this change does not
  touch.

## Status

Done. AC4 waits on the next Windows Release qualification.

## Row timeout for the restart course

The release session raised `application_device_binding_restart` from a 60 s to a 120 s row timeout. A quiet run takes about 31 s on Windows and Linux, mostly fixed device-flow waits, and the repository sizes row timeouts at three times the largest isolated run (`docs/development/run-budget-survey-2026-09-25.md`); its siblings have 180 s and 240 s. The row timeout bounds a hang. It is not a timing budget, and no budget changed.
