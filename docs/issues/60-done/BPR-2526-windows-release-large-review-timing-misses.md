---
schema: "implement-rfc.card.v1"
id: "BPR-2526"
title: "Windows Release large-review launch and history courses miss their timing targets"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)","milestone_plan":{"id":"bpr-2526-windows-large-review-startup","path":"docs/rfcs/plans/bpr-2526-windows-large-review-startup/milestone-plan.json"}}
acceptance: [{"criterion":"Measure Windows launch and fix the regression or justify a platform limit","outcome":"pass","revision":"25c87de7a1079bfe1574a3d427e985b3ece72130","evidence":{"kind":"command","detail":"Creating absent profile databases and redundant schema writes cost startup time. ed0325893 reduced settings recovery from 249.3 to 62.2 ms. Process to Home ranged from 809.82 to 838.83 ms within the unchanged 1,000 ms budget."}},{"criterion":"Identify where History shutdown blocks Windows input","outcome":"pass","revision":"25c87de7a1079bfe1574a3d427e985b3ece72130","evidence":{"kind":"command","detail":"Diagnostic log close took 116.089 ms of a 133.478 ms gap. dfe44fff3 moves close to the worker and waits for the final record. Final History shutdown gaps ranged from 13.44 to 15.44 ms."}},{"criterion":"Three standalone and three in-suite Windows Release passes for launch and History","outcome":"pass","revision":"25c87de7a1079bfe1574a3d427e985b3ece72130","evidence":{"kind":"command","detail":"JaegAW, Windows Release, directLarge20, directLarge21, directLarge22, directFull7, directFull8, directFull9. Launch and History passed all 12 runs at unchanged limits. The extra responsiveness test failed once in directLarge21 at theme_dark, 131.9 ms against the 100 ms limit. One suite passed all 1,185 checks. The others each had one unrelated failure. There were no skips. The earlier directLarge19 refresh failure remains separate."}}]
---

# BPR-2526: Windows Release large-review launch and history courses miss their timing targets

## Finding

- `application_large_review_launch` consistently misses the "Mac fixture
  responsiveness budget" in Windows Release, solo included
  (`course_wall_ms` about 10563).
- `application_large_review_history` missed its shutdown-phase
  input-responsiveness target once (a 295 s course). Build 148 passed the same
  course at 295.5 s.

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

Optimized Release timing is gating (AGENTS.md, Debug timings); the owner
accepted these misses for 0.5.5 only.

## Acceptance

- Decide from measurement whether the launch budget, named for the Mac
  fixture, is the right Windows budget or whether Windows launch has a real
  regression; fix the product or record a per-platform budget with its reason.
- Find where the history course's shutdown phase blocks input on Windows.
- Both courses pass in Windows Release, solo and in the suite, across three
  runs.

## Mac round (2026-12-07): the misses now name themselves

The Windows logs above are on the station; this round had only the Mac. Two
facts made the launch miss impossible to attribute from the log alone, and
both are fixed in `tests/end_to_end/large_review_benchmark.cpp`:

- The refusal said only "Mac fixture responsiveness budget exceeded". Nothing
  in it is Mac-only: each platform's limits are its own (`PlatformLimitBasis`),
  and Windows gates them too. It now reads "fixture responsiveness budget
  exceeded:" followed by every gating limit it missed as
  `name=measured>limit`, then every gating input miss as
  `phase_input_gap=gap>100.0(wall=,gui_cpu=,gui_wait=,action=)`. The
  active-work, pathological and held-provider refusals do the same, and the
  optimized every-phase input check ("fixture input target missed outside
  the platform's named phases:") names its phases with the same split.
- The history course's epoch refresh and source selection misses now name
  the phase, its gap with the gap's GUI-thread processor time and wait, and
  its elapsed time against both limits.

`LARGE_REVIEW_TIMING_LIMIT_MISSED:` prints the whole message, so the next
Windows run's ctest log answers both acceptance questions directly: which
launch-course limit misses, and whether the history shutdown gap is GUI-thread
work (`gui_cpu` near the gap), a scheduler wait (`gui_wait`), or the GUI
thread blocked (neither), and how much of it is `begin_shutdown` itself
(`action`). No limit, phase or course changed.

Mac Release (`qualification-release`, M4 Pro, load average 45-56 from other
builds), the launch and responsiveness rows, which run the same
`--responsiveness` course:

| Run | Launch course `files_drawer_open` | Responsiveness `files_drawer_open` | `shutdown` gap (action) |
|---|---|---|---|
| 1 | 88.7 of 100 | 70.4 of 100 | 17.4 (13.5), 20.6 (17.0) |
| 2 | 54.0 of 100 | 67.4 of 100 | 20.9 (17.3), 18.0 (13.6) |

Both rows passed both times. `files_drawer_open` is the tightest gating
limit on the Mac: it holds the whole phase, as one GUI-thread interval, to
the 100 ms input target, and the phase waits for `quiet()` (the comparison's
geometry rebuild after the pane narrows) and a full `window.grab()`. The
2026-10-01 Windows station reports (`docs/verification/BPR-0967-station/`)
had the same phase at 70.8-98.2 of 100 in both rows, the closest of the
Windows limits after the input gaps BPR-1264 later fixed. It is the leading
suspect for the launch row's miss, not a finding: the build 151 log names
the limit, and this round could not read it. The history course could not
reach its shutdown phase here: under this load it missed an epoch refresh
limit on both attempts (GUI-thread wait 35-72 s of a 239-331 s course,
retried as `LARGE_REVIEW_TIMING_RETRYABLE` allows).

The change was exercised with a temporary 1 ms input target (reverted
before commit): the responsiveness row refused with every limit named, as
above.

### What remains (Windows station)

1. Build the candidate's `windows-qualification-release` tree and run
   `ctest -R "^application_large_review_(launch|responsiveness|history)$"`
   solo, three times, and in one full Release suite.
2. From the launch row's `LARGE_REVIEW_TIMING_LIMIT_MISSED:` line, record
   which limit misses and by how much. If it is `files_drawer_open` (or
   another whole-phase input), decide between making the drawer's relayout
   cheaper on Windows and holding the phase as the zoom phases are held
   (dispatch and every gap at 100 ms, the whole relayout as a completion);
   either is a limit decision for the owner, with the Windows numbers.
3. From the history row, record the shutdown gap's `gui_cpu`, `gui_wait` and
   `action` and attribute it.
4. Acceptance stays as written: both courses pass three times solo and in
   the suite.

## Windows round (2026-12-07): a startup regression, not a budget question

Station: JaegAW (i9-10900KF, 128 GiB), Qt 6.12.1, MSVC 14.51,
`windows-qualification-release` at 001daaa52 (main `0604cdd84` plus
test-only logging). Run solo through an interactive scheduled task with
the offscreen QPA. Logs: `C:\bpr-winev\evidence\largerev\` (three solo
runs of the three rows), plus `ab`, `ab2` and `ab3` (A/B runs).

- Launch and responsiveness rows: every run misses on the same two limits
  and no others that recur. `composition_startup_render` and
  `main_to_home_render` (limit 1000 ms) measured 5457.9 (cold first run),
  1489.4, 1565.9, 1577.4, 1384.5 and 1629.1 ms. The launch script's
  `ProcessToHomeMarkerMs` (limit 1000) measured 1550.8, 1622.3 and
  1667.7 ms. `files_drawer_open`, the suspect named above, passed. Single
  misses: `theme_dark` 175.4 once, and `fixture_connect` and
  `paged_review_and_git_load` gaps of about 124 ms on the cold run only.
- History: passed 3 of 3 solo (331.87, 319.76, 302.97 s). The shutdown gap
  measured 76-83 ms, under the 100 ms target, with `gui_cpu` 0. On Windows
  no wait is measured (`WaitMeasured:false`), so the gap is the GUI thread
  blocked, not working.
- Ruled out, by A/B on the same station:
  - The lane against build 151's executable: build 151 measured 1281-1618
    ms and the lane 918-1462 ms, so this lane did not regress it.
  - Defender scanning of TEMP: no effect.
  - The Windows font directory against a minimal one: no effect.
- The comparison that matters is the same station's own record.
  `docs/verification/BPR-0967-station/windows-*release-summary.json`
  (2026-10-01, Qt 6.11.2) measured `composition_startup_render` at
  515.1-600.8 ms and `ProcessToHomeMarkerMs` at 547.5-561.3 ms. Startup to
  Home has therefore grown about 2.7x on the same hardware since October,
  and build 151 already carries the growth.

Conclusion: the launch miss is a regression to find, not a budget to
raise. Raising the Windows limit to about 2000 ms (worst warm plus 22%,
the Linux BPR-2215 precedent) would hide it. No limit was changed.

Next step (station work):
- Bisect `composition_startup_render` on JaegAW between the BPR-0967
  basis (682ea1392) and 0604cdd84. Qt 6.11.2 to 6.12.1 is the first
  suspect, and so is any composition-time work added since.
- Profile the slow build's startup to Home, for example with ETW or a
  timer trace around the composition steps.
- Then fix, or bring the owner a per-platform limit with the cause named.
- Still unrun: the in-suite runs (the 2026-12-07 suites stopped at
  preflight, see BPR-2532). The owner ended the round before the bisect.

## Direct Windows checks on 2026-12-13

On JaegAW, the two archived four-job Windows Release suites at `a0479832c`
missed composition startup four times (1,051.9, 1,066.6, 1,116.6 and
1,045.5 ms). Main to Home ranged from 1,060.8 to 1,132.0 ms. History
passed in 373.875 and 393.329 s. No threshold changed.

### Startup

Four instrumented launches on an isolated copy put median agent settings
recovery at 249.3 ms, activity and babysitting at 210.3 ms, Discuss at
68.3 ms and view filters at 64.7 ms. Fresh-profile reads were creating
private databases. The fix at `ed0325893` skips creation only for confirmed
absence. Agent setup initializes in one transaction and avoids rewriting
the current schema. Recovery fell to 62.2 ms in the private timing probe.

For the paired runs I used the original optimized MSVC objects and benchmark
driver from `a0479832c`, replacing only the affected production objects.
The same offscreen runner and manifest arguments measured these times
from the process start to Home, including loader time.

| Pair | Original (ms) | With startup fix (ms) |
| --- | ---: | ---: |
| 1 | 4,986.4 | 1,093.2 |
| 2 | 1,374.4 | 850.5 |
| 3 | 1,345.1 | 814.6 |

### History shutdown

With timestamps at shutdown boundaries, the 133.478 ms gap included
116.089 ms closing the owned diagnostic log. The initiating action took
35.5 ms. GUI CPU was zero and the platform did not measure wait time.
At `dfe44fff3` the existing diagnostic worker closes the log and the
application waits for that final record before reporting completion.
In three uninstrumented runs with both fixes on the original benchmark,
History passed with shutdown gaps of 13.7262, 13.6570 and 12.6728 ms.

The combined Windows executable took 1,462.0, 736.8 and 927.0 ms from
process start to Home. The cold launch included 409.4 ms before main and
missed both startup limits. The second launch missed the dark theme limit
at 104.3 ms. The third passed. Responsiveness missed startup on the first
run and passed twice. These direct measurements isolate the changes.
Three clean registered runs and the full-suite checks remain outstanding.

macOS dev passed 48 startup checks and 16 log retirement checks. Four of
five integration checks passed. Debug `application_large_review_launch`
missed its timing checks even on retry (composition 1,070.7 ms, load gap
169.6 ms, review modality 118.9 ms). No pass credit or Release timing
waiver follows from the Debug policy.

### First registered Windows series on 2026-12-13

On JaegAW I read the CTest and JUnit records for `directLarge1` through
`directLarge3` in `C:\bpr-winev\direct2526-d6224c89f8`. They matched
the station hashes. The Release candidate `e545472e5` contained both
fixes above. Each run used a single CTest job for the three registered
rows. Other station load was unmeasured. Each attempt exited 8.
All three responsiveness invocations passed.

| Run | Launch | History time | History input gap over 100 ms |
|---|---|---:|---|
| 1 | Dark theme took 103.55 ms | 416.385 s | Refresh 2 took 184.67 ms between pulses |
| 2 | Pass | 411.143 s | Final preparation after Previous upload took 1,450.60 ms between pulses |
| 3 | Pass | 440.635 s | Refresh 7 and 21 had gaps of 168.26 and 168.53 ms |

The first launch's composition and main to Home times were 830.77 and
846.54 ms. Its dark theme action took 35.76 ms and the longest gap was
48.94 ms. The **whole phase** exceeded the budget. The two refresh
failures stopped before shutdown. In the second History run shutdown
took 180.03 ms with a 25.87 ms maximum gap and 24.84 ms action. That
run's long preparation gap recorded zero GUI CPU time. Windows reports
no scheduler wait measurement here. No conclusion about the cause of
that gap follows from the zero alone. I kept these results separate
from the shutdown trace and subsequent qualification runs.

### Second registered Windows series on 2026-12-13

On JaegAW I repeated the three serial CTest rows at `8b9101d79` in
`directLarge4` through `directLarge6` under the same station directory.
The benchmark SHA-256 was
`998be4b550bb8bc01529ddd8979c5004574cccc7c6e05ecd8a22064a820cc6a9`.
I checked the JUnit and CTest logs and all twelve JSON reports against
the station hashes. Each group exited 8. The timings below are in ms.
The two composition columns distinguish the two executions of the
responsiveness course. Process to Home includes loading the launch image.

| Run | Responsiveness composition | Launch composition | Process to Home | Dark theme in responsiveness / launch | History |
|---|---:|---:|---:|---|---|
| 4 | 780.0 | 757.6 | 795.2 | 90.3 / 256.9 | Pass, 488.255 s |
| 5 | 5,140.4 | 6,551.0 | 6,588.4 | 390.4 / 102.5 | Preparation still active at refresh 32, 547.470 s |
| 6 | 781.2 | 786.6 | 824.5 | 100.7 / 101.8 | Refresh 2 gap 109.8, 484.593 s |

Run 4 passed responsiveness. Launch missed only the whole dark-theme
phase (action 28.9, longest input gap 31.9). History shutdown took
2,316.0 with action 12.3, maximum gap 13.3 and 15.6 GUI CPU at the
Windows counter's resolution. Scheduler wait was unavailable. The long
drain left the event loop responsive.

Run 5 missed the 1,000 ms startup and 15,000 ms first-source limits in
both executions. First source took 18,736.1 and 21,587.4. Light theme
took 328.3 and 101.3 against 100. Launch also missed the 12,000 ms
paged load by 240.9. The history report retained a 164.1 gap at refresh
2 (GUI CPU 46.9). One preparation job was still outstanding when the
course clock expired. The 100 five-second aggregate machine samples
started after the two launches, during History. They cannot identify
the cause of the startup outlier.

Run 6 missed only dark theme in the two startup rows. History failed
its input limit at refresh 2 (action 1.9, GUI CPU 62.5, scheduler wait
unavailable) despite completing that refresh in 3,309.9 of 12,000.
Neither failed History execution reached the shutdown measurement.
Three clean solo runs are still missing. The 100 ms and 1,000 ms
limits are unchanged.

### Theme notification check on 2026-12-13

A private instrumented macOS arm64 Release build separated the mode
gesture, observation of a durable write and final rendered frame. In
three paired dark-theme runs, Qt's synchronous palette change already
reached 2,717 of 2,897 child widgets. The application then sent the
same event to every child. Limiting that second delivery to the
remaining 180 reduced the gesture from 11.43, 12.05 and 19.56 ms to
9.26, 9.39 and 9.34 ms. The time until the write was observed and the
last render remained in the measured phase. These are local diagnostic
runs, with no Windows performance credit.

The new Qt regression failed on the duplicate delivery. It now checks
inherited colours, a child window with its own palette, an accent-only
edit, identical reapplication and an unrelated window. The Mac dev
selection passed 5/5 and the optimized selection passed 6/6. In the
registered optimized responsiveness and launch runs, dark-theme actions
took 9.37 and 9.24 ms and the whole phases took 40.33 and 37.90 ms.
Neither the 100 ms limit nor the persistence and rendering requirements
changed. Windows `directFull1` started on the previous candidate.

### Windows Release suite at 8b9101d79

`directFull1` on JaegAW used four jobs with the three large-review
timing tests exclusive. It finished on 2026-12-13. I checked the
selected names and test results against the manifest and JUnit and
checked the four report hashes under
`C:\bpr-winev\direct2526-d6224c89f8\directFull1\reports`.
This build predates the theme notification change.

- Responsiveness passed in 13.62 s. Composition took 811.0 ms and
  main to Home took 826.5 ms. The longest input gap was 69.4 ms.
- Launch failed in 17.74 s. Composition took 772.0 ms and main to Home
  took 787.9 ms. The outer process reached Home in 811.1 ms. Dark
  theme took 89.3 ms. The third Overview column change exceeded 100 ms
  at 126.4 ms. The binary fallback took 1,565.7 ms against 1,250.
  Its longest input gap was 576.3 ms against 100 and its action took
  116.3 ms. The gap recorded zero GUI CPU. In solo runs 4–6 the same
  phase took 236.2–373.7 ms, with gaps of 18.3–26.4 ms.
- History failed in 533.38 s. Refresh 2 took 6,535.8 ms of 12,000,
  but its gap was 164.7 ms against 100 with 46.9 ms GUI CPU. The
  report also recorded gaps of 250.8 ms in the paged load and
  106.7 ms in the fifth source selection. The course stopped before
  measuring shutdown. Windows did not measure scheduler wait.

The complete suite had 17 failures. The two measured startup renders
met the current limit in this suite. Neither failed course earns a
successful repetition.

### Third registered Windows series on 2026-12-13

On JaegAW, `directLarge7` through `directLarge9` ran the three CTest
rows serially at `a3a203b98`. The Release benchmark SHA-256 was
`6da8f9565aa8ff2b3783a847b271e87a160103d1a9726d59fbbd554bf40be71c`.
I matched the CTest, JUnit and phase reports with the station copies
under `C:\bpr-winev\direct2526-d6224c89f8`. All three groups exited 8.
The first three columns of measurements are in milliseconds.

| Run | Responsiveness composition | Launch composition | Process to Home | Responsiveness | Launch | History |
|---|---:|---:|---:|---|---|---|
| 7 | 1,866.8 | 937.3 | 988.9 | Failed | Failed | Failed, 510.952 s |
| 8 | 1,023.6 | 842.2 | 882.6 | Failed | Failed | Failed, 492.765 s |
| 9 | 817.6 | 782.5 | 824.6 | Passed | Passed | Failed, 462.496 s |

In run 7 the first test also missed the load input, review modality,
drawer, theme and wheel limits. Launch missed only the dark theme phase
at 117.4 ms. In run 8 the first test also missed the metadata render at
253.1 of 250 ms. Launch missed the file selection gap at 125.6 ms, dark
theme at 100.2 ms and the measurement gap at 115.8 ms.

- History 7 failed at refresh 20, with a 2,681.0 ms input gap and
  26,497.6 ms elapsed against 12,000. Refresh 2 had an 83.0 ms gap.
- History 8 failed at the first source selection, with a 388.2 ms gap
  and 6,945.8 ms elapsed against 2,000. Refreshes 2 and 31 also missed.
  Their gaps were 1,659.4 and 417.7 ms.
- History 9 completed shutdown in 447.5 ms with a 22.5 ms action and
  23.6 ms maximum gap. The earlier gaps at refresh preparation 10, 31
  and 32, source preparation 32, historical base selection and its
  preparation still failed the 100 ms check. The largest was 659.9 ms.

I compared five-second machine CPU samples with the recorded wall
durations. I bounded the start from both ends of the three-test run,
allowing all unmeasured time on either side and a further second at
each end. Three sample endpoints inside refresh 20 of run 7 recorded
99.88%, 100% and 100%. Two inside refresh 2 of run 8 recorded 99.94%
and 100%. Both longest gaps recorded zero GUI CPU. Windows provided
no thread scheduling delay measurement. System activity cannot
distinguish blocked work from runnable work in these gaps. The failures
stand and the limits are unchanged.

### Conversation placement during History refresh

I traced refreshes 2 through 5 on separate offscreen Windows builds.
The read host prepares a complete review before it publishes. When the
head changed, the old selection still existed at publication. The UI
thread built that review again before rejecting the stale source. Then
the epoch handoff cleared the selection and published the same unplaced
conversations again.

At `e32a7c3a0` the application checks the exact source before building a
replacement. A mismatch clears the cached roots and leaves the prepared
server content, Markdown context and hostname in place. Clearing a
matching source or a commit filter still removes its placements.

On JaegAW I timed the Qt callback containing the longest conversation
publication at each refresh. Values are ms, including work done while
the selection cleared.

| Refresh | Before | Of which second publication | After |
|---|---:|---:|---:|
| 2 | 90.50 | 19.27 | 248.35 |
| 3 | 67.39 | 14.35 | 50.68 |
| 4 | 63.75 | 14.74 | 52.80 |
| 5 | 58.91 | 11.99 | 45.13 |

All four extra publications disappeared. Refresh 2 still had a
221.46 ms first publication in the second trace. The private probes
stopped deliberately after epoch 5. Neither earns timing credit.

The regression exercises the changed head, the preserved server text
and decoding again on return to the exact head. The Mac dev architecture
and composition checks passed 4/4. The arm64 Release selection passed
16/16 including the permalink, commit filter, merge base, local and
unattachable comment paths, publication push and all three timing tests.
The 32-epoch History run took 105.84 s, with a 17.20 ms maximum gap at
refresh 2 and 12.58 ms at shutdown.

### Registered Windows Release checks at e32a7c3a0

On JaegAW the three CTest groups `directLarge10` through `directLarge12`
in the same station directory each ran all three rows with one job.
I checked all nine JUnit results and the station hashes of the reports.
The benchmark SHA-256 was
`98a9ff1aabafed2d2e41b7b8a39fd719aeb35dc34987b094a50e73d45897f7b6`.
All nine rows failed. Times are in ms except for the History duration.

| Run | Responsiveness composition | Launch composition | Process to Home | Refresh 2 maximum gap | History |
|---|---:|---:|---:|---:|---|
| 10 | 1,584.6 | 4,151.0 | 4,191.5 | 78.6 | 531.088 s |
| 11 | 1,068.8 | 1,222.8 | 1,261.2 | 72.4 | 541.943 s |
| 12 | 965.0 | 1,072.6 | 1,129.6 | 91.6 | 541.715 s |

Run 10 reached all 32 epochs. Refresh 10 missed the 100 ms input limit
at 675.9 ms, with zero measured GUI CPU time and no scheduler wait
observation. The first two rows also reported later misses including
light theme, Overview columns, metadata and first source.

Run 11 failed the two startup rows solely on startup. History reached
epoch 32 and still had one preparation job after Previous upload at
the course deadline. Run 12 failed responsiveness on dark theme at
120.3 ms. Launch also missed startup, metadata and a paged load input
gap. History verified 26 epochs and reached the course deadline during
refresh 27. The measured phases totalled 539,976 ms of the 540,000 ms
course. None of the History runs reached shutdown. No timing limit
or completion condition changed.

### Windows Release suite at e32a7c3a0

JaegAW ran `directFull2` at four jobs. I checked the station digests,
CTest results and retained measurements. Four large-review rows failed.

| Row | Observation in ms |
|---|---|
| Responsiveness | Startup 835.67 and main to Home 854.29 passed. Dark theme took 100.334 against 100. |
| Launch | Startup 917.19, main to Home 941.94 and process to Home 971.66 passed. The child exited 1 after Overview columns took 126.8 against 100. |
| Pathological | Paged review and Git load input gap 122.8 against 100, with 93.8 of GUI CPU. |
| History | Reached all 32 epochs with zero model resets in 439.40 s. Source selection 19 took 1,929.6 against 2,000, with an input gap of 262.86 against 100. Refresh 12 preparation tail also had a 197.38 gap. |

The source selection gap recorded zero GUI CPU and no measured wait.
That observation does not identify the cause. No limit changed. The
other suite failures and their repeats are recorded on [[BPR-2582]].

### Third direct Windows Release suite on 2026-12-13

I matched the retained reports to the executable on JaegAW at fb6e5676b.
The four-job directFull3 run had 1,181 passes and four failures in 5,422.07
seconds, including preflight. All 1,182 JUnit names matched the selected
graph after preflight. None were skipped.

- History finished in 431.65 s. The largest input gap was 83.74 ms.
  Shutdown took 128.96 ms with a 14.99 ms gap. Pathological passed too.
- Responsiveness passed. Composition took 802.39 ms, main to Home
  819.65 ms. The longest input gap was 75.23 ms. Dark theme took
  97.49 ms.
- Launch failed. Composition took 988.01 ms, main to Home 1,020.30 ms,
  process to Home 1,070.25 ms. The child also missed the large-file
  selection limit at 3,078.02 ms, dark theme at 154.67 ms, and several
  input limits. Rapid selection had a 444.07 ms gap with 15.625 ms of
  GUI CPU. No startup or input limit changed.

[[BPR-2582]] records the three other failures and their individual repeats.

### Fourth direct Windows Release suite on 2026-12-13

On JaegAW, `directFull4` at `99c61987a` passed launch (13.98 s),
responsiveness (13.29 s) and history (430.53 s) together. I matched the
three recorded timings against the registered JUnit results. Launch
took 881.84 ms for composition, 897.57 ms from main to Home and
920.43 ms from process start to Home. Responsiveness recorded 840.78 ms
and 859.21 ms for the first two intervals. The longest input gaps were
54.86, 56.75 and 66.40 ms respectively. No limit changed.

The preceding standalone `directLarge13` did not qualify. Process to
Home took 8,579.63 ms, responsiveness took 10,826 ms from main to Home
and history recorded a 768.15 ms gap. A single passing set in the suite
does not establish the three required repetitions. [[BPR-2582]] records
the full selection and failures.

### Fifth direct Windows Release suite on 2026-12-13

I matched the hashes of the four benchmark reports from `directFull5`
on JaegAW at `d42b2b745` and all 1,182 JUnit rows, with 1,179 passing,
three failing and zero skipped. History passed in 419.15 s, with a
67.95 ms maximum gap. Shutdown took 128.77 ms with a 13.72 ms gap.
The other two courses passed their startup limits and each missed one
later limit. All times in the table are in ms.

| Course | Failed phase | Elapsed | Limit | Mode gesture | Longest pulse gap in the phase |
|---|---|---:|---:|---:|---:|
| Launch | Light appearance | 204.79 | 100 | 3.96 | 29.49 |
| Responsiveness | Dark appearance | 146.57 | 100 | 25.77 | 37.30 |

`native_release_contract` was the third failure. [[BPR-2583]] records
the configuration fix. The failures remain in this result.

### Measuring the settled frame on 2026-12-13

The readiness timer captured the entire window. After the same native
event delivered its other callbacks, the required recheck captured the
window again. Those two captures overwrote one image. The optimized Mac
regression requiring one frame per theme failed before the correction.
The readiness recheck remains. The interaction course now captures its
frame once at the settled state, before the measurement ends. This keeps
the durable write, quiet application, render, visibility check, pulse
accounting and all original budgets. It changes the measuring code only.

For a controlled comparison on JaegAW I linked two private Release
drivers with the `d42b2b745` libraries. Both timed the frame grabs. In
three paired runs the original driver grabbed twice per theme, the
corrected one once. The report counted 41 and 25 interaction frames
respectively. Whole phases as measured by the course, in ms, were

| Theme | Original | One settled capture |
|---|---|---|
| Light | 52.34, 58.52, 50.74 | 42.18, 40.91, 46.78 |
| Dark | 72.33, 70.73, 72.03 | 64.07, 60.67, 80.28 |

The saving does not account for the full spikes on `directFull5`.
These six diagnostic runs earn no Windows qualification credit.
The nine registered arm64 Release checks passed including the timing
control, active work, responsiveness, launch and History. Light and dark
took 53.92 and 72.24 ms in responsiveness, 24.81 and 35.11 ms in launch.

### Sixth direct Windows Release suite on 2026-12-13

I matched JUnit, head `8e2279243`, the four reports per run and
the JaegAW benchmark SHA-256
`e144fca3f1bd862f549bfd76fb172dfd449e3966bba1d114c08c4721c90c49c9`.
The first three runs were standalone. Each launch and responsiveness
course captured 25 interaction frames. All twelve course results passed.
[[BPR-2584]] records the unchanged startup budget.

| Run | Launch s | Responsiveness s | History s | History shutdown gap ms | Longest theme ms | Longest input gap ms |
|---|---|---|---|---|---|---|
| `directLarge14` | 13.63 | 13.93 | 431.08 | 14.06 | 77.95 | 81.82 |
| `directLarge15` | 13.24 | 13.13 | 415.38 | 13.73 | 77.96 | 97.89 |
| `directLarge16` | 13.43 | 13.41 | 430.67 | 17.47 | 75.42 | 84.54 |
| `directFull6` | 13.28 | 13.03 | 411.92 | 18.30 | 76.33 | 75.65 |

`directFull6` passed 1,175 of 1,182 with no skips in 5,087.56 s.
Five boundary checks could not use the pinned checker. After an offline
repair in the private checkout and staging the pinned digest, all five
passed separately. `sqlite_prompt_pack_storage` failed its first saved
profile read. [[BPR-2226]] records the Windows fix at `25c87de7a`.
`application_large_review_active_work` reached quiescence in 176.7 ms,
over 150 ms. Its input gap during close was 22.46 ms. That row passed
in the five earlier direct suites. The limit stands. The run supplies
one set of passing launch and History rows after the capture change.

### Windows Release verification on 2026-12-14

I used the same optimized MSVC build on JaegAW throughout this set,
revision `25c87de7a`, benchmark SHA-256
`50448a92c8cd7798ff87b3f39876f1885f1f9438eddf85bba0a36a65c388ab10`.
I matched the four report digests per run to the preserved files and
checked the JUnit results. The later Home layout fix in [[BPR-2627]]
is outside this build.

#### Earlier observations on this build

The active-work close check missed the 150 ms limit at 312.2 ms in
the remote shell. On the qualification account its registered test
passed three times in 11.43, 11.50 and 11.20 seconds. I kept the 150 ms limit.

Launch and responsiveness passed in `directLarge17` through
`directLarge19`. The first two History shutdown gaps were
13.69 and 14.21 ms. History failed in `directLarge19` at `epoch_refresh_2`
with a 304.11 ms input gap, 46.875 ms of GUI CPU and 1.43 ms of action
time. Scheduling delay was unavailable. The course did not reach
shutdown. This remains a failed refresh observation with an unknown
cause. It earns no credit in the six runs below.

#### Repeat measurements

The first three rows are individual Release course runs. The last
three are comprehensive Windows Release suites. Times in the first
three columns are seconds. Gaps are milliseconds. The last column
is the largest input gap across launch, responsiveness and History.

| Run | Launch | Responsiveness | History | First refresh gap | Shutdown gap | Largest gap |
|---|---|---|---|---|---|---|
| `directLarge20` | 13.75 | 13.58 | 415.80 | 88.14 | 14.38 | 88.14 |
| `directLarge21` | 13.33 | 13.35 | 420.93 | 66.32 | 13.44 | 82.66 |
| `directLarge22` | 13.38 | 13.50 | 406.23 | 59.73 | 15.05 | 64.01 |
| `directFull7` | 13.23 | 13.16 | 408.86 | 87.40 | 14.01 | 87.40 |
| `directFull8` | 13.21 | 13.37 | 408.58 | 67.79 | 13.79 | 69.08 |
| `directFull9` | 13.12 | 13.12 | 411.36 | 79.28 | 15.44 | 79.28 |

Startup measurements in milliseconds, with the 1,000 ms limit unchanged.
The two values in each pair are launch and responsiveness, in that order.

| Run | Composition 1 | Composition 2 | Main to Home 1 | Main to Home 2 | Process to Home |
|---|---|---|---|---|---|
| `directLarge20` | 782.53 | 853.66 | 799.20 | 870.21 | 821.99 |
| `directLarge21` | 800.53 | 828.36 | 816.47 | 844.90 | 838.83 |
| `directLarge22` | 770.93 | 826.80 | 787.07 | 845.07 | 809.82 |
| `directFull7` | 782.89 | 835.64 | 798.56 | 852.41 | 820.80 |
| `directFull8` | 790.48 | 820.03 | 806.11 | 835.97 | 829.39 |
| `directFull9` | 785.26 | 821.97 | 801.21 | 838.09 | 823.66 |

All 12 required launch and History results passed at the original
limits. Each launch and responsiveness run captured 25 interaction
frames. Five of six additional responsiveness results passed. In
`directLarge21` the dark theme change took 131.9 ms against its
100 ms limit. Its largest input gap was 49.49 ms. The elapsed time
miss stands and the row is a failure.

Each suite included three preliminary checks and 1,182 JUnit cases.
There were no skips. `directFull7` passed all 1,185 checks.
`directFull8` and `directFull9` each passed 1,184. Only the three
large review rows count here for those two runs.

- In `directFull8`, `application_profile_window_review_restoration_public_path`
  failed during `auth-seed` before `auth-reading-home`. The second
  window's review history failed to load. The 60 s wait expired
  with epoch status 8. The same test passed in `directFull9` and
  separately in 311.86 seconds.
- In `directFull9`, `application_first_tab_comparison` displayed the
  correct comparison, but its `first_tab_second_head` input gap reached
  237.1 ms with 62.5 ms of GUI CPU and 1.3 ms of dispatch. The limit
  remains 100 ms. `directFull2` had a 189.5 ms gap at that step.
  Both misses reported a catalogue conflict. Neither timing passed.

Total times were 4732.65, 4575.98 and 4648.81 seconds.
I matched each selection and manifest to the timings and JUnit results.
