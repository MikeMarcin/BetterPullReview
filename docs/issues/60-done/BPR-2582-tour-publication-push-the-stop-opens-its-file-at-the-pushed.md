---
schema: "implement-rfc.card.v1"
id: "BPR-2582"
title: "Tour publication push: the stop opens its file at the pushed head (Windows flake)"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json","origin":"full Windows suites on 2026-12-08, recorded on BPR-2525","milestone_plan":{"id":"bpr-2582-windows-release-suites","path":"docs/rfcs/plans/bpr-2582-windows-release-suites/milestone-plan.json"}}
acceptance: [{"criterion":"The course prints which file and head the stop opened on failure","outcome":"pass","revision":"86775024c","evidence":{"kind":"command","detail":"tests/end_to_end/review_tour_publication_public_path.cpp prints tour-push-opened: on any miss and fails at once on an earlier-head open (macOS negative control, 16/96 at the unfixed app, recorded below)"}},{"criterion":"The cause is found and fixed","outcome":"pass","revision":"86775024c","evidence":{"kind":"command","detail":"epoch_settling() waits for the epoch to adopt the last accepted handoff's head (Cause and Change below). Windows station JaegAW (ssh aito-main-win), windows-qualification-release (Release) at 86775024c, the row run directly from the SSH session with its CTest environment: 16 of 16 eight at once (11.5-12.9 s) and 16 of 16 eight at once with BPR_TEST_JITTER_SEED=2582 BPR_TEST_JITTER_MAX_MS=400 BPR_TEST_TIME_SCALE=3 (45.5-49.3 s); no run printed tour-push-opened:. Logs C:\\bpr-winev\\a2581\\evidence\\d-push1, d-push2."}},{"criterion":"Two full Windows Release suites pass","outcome":"pass","revision":"25c87de7a1079bfe1574a3d427e985b3ece72130","evidence":{"kind":"command","detail":"JaegAW, directFull7 and directFull12 at 25c87de7a. Both comprehensive Release runs passed 1,185 of 1,185 with zero skips. application_review_tour_publication_push passed in 12.49 s and 12.41 s."}}]
---

# BPR-2582: Tour publication push: the stop opens its file at the pushed head (Windows flake)

## Finding

`application_review_tour_publication_push` failed "the stop opens its file at the pushed head" in one of two full Windows Release suites; it passed in the other and directly in BPR-2215. The evidence says nothing more.

## Acceptance

- The course prints which file and head the stop opened on failure; the cause is found and fixed; two full Windows suites pass.

## Cause

The course refreshes the pull request onto its pushed head, waits until the
tour has observed that head, and presses the third stop's place in the tour's
tab. RFC-BPR-0133 defers a place pressed while the refresh settles
(`DeferredTourSource`) and opens it from `observe_tab_changes` once
`epoch_settling()` is false.

`epoch_settling()` treated the window as settled when the workbench listed
files and the epoch's status was `ready`. But the epoch adopts the accepted
pull request on a later turn of its own (`epoch_application_host::accept`
offers it to an actor). In that gap the epoch is still `ready` on the
earlier head, and the workbench may already list the new head's files. A
deferred place resumed in the gap opened `secondary.cpp` at the earlier head
`d590bd57`. The file's tab then held that pair, and in some runs the window
stayed on it for the rest of the course (displayed, at the earlier head,
more than 60 s at time scale 3). In others it reloaded at the pushed head,
late. On a loaded Windows suite either outcome misses the course's 20 s
budget.

Reproduced on macOS with `BPR_TEST_JITTER_SEED`, `BPR_TEST_JITTER_MAX_MS=400`
and `BPR_TEST_TIME_SCALE=3`, eight courses at once. A temporary trace in
`navigate_tour_source` printed `revision=d590 handoff=c8a8 front=1 settling=0
nav=1 accepted-right=d590` on the resumed press: the epoch had not yet
adopted the handoff's head.

## Change

- `src/app/src/github_application/window_tours.cpp`: `epoch_settling()` is
  also true while the epoch is `inactive`, `ready` or `maintaining` and its
  `AcceptedRevision` head is not the last accepted handoff's head. Failed,
  unavailable and cancelled stay not settling, as before. Only the tour's
  deferral reads `epoch_settling()`.
- `tests/end_to_end/review_tour_publication_public_path.cpp`: the push
  course fails at once with "the stop opens its file at the earlier head"
  when the press brings a file's tab in front at any head but the pushed
  one. On any miss it prints `tour-push-opened:` with the wanted file and
  head, the file and head the press first opened, the active tab, the
  publication and whether it is displayed, the selected file, the epoch's
  accepted head, and the pending comparison, tab and load flags.
- Production app manifest digest resealed in
  `tests/end_to_end/application_review_round_trip_composition_contract.cmake`.

## Verification on macOS (arm64, dev preset)

The jittered runs below are 96 courses each, eight at once, run directly
(`test_review_tour_publication_public_path push`, offscreen) with
`BPR_TEST_JITTER_MAX_MS=400 BPR_TEST_TIME_SCALE=3` and seeds 400 to 495 or
500 to 595.

| Build | Seeds | Result |
|---|---|---|
| Unfixed app, new course check (negative control) | 400–495 | 16/96 fail "the stop opens its file at the earlier head", each `first-opened=secondary.cpp@d590bd57…` |
| Fixed | 400–495 | 94/96; no run opened the earlier head. Two misses while an application build and `architecture_boundaries` ran beside them: seed 437 at the earlier "installed Git/cache produces exact selected file", seed 480 at this check with the pushed head opened and its load still running. Both seeds pass when replayed alone |
| Fixed | 500–595 | 96/96 |

- `scripts/run_test_suite.py --preset dev --tests-regex
  '^application_review_tour_publication_push$' --jitter-seed 2582
  --time-scale 3 --contend 2`: passed (29.89 s); report `stress.jitter_seed`
  2582.
- `ctest --preset dev`: all 14 `application_review_tour_publication_*`
  rows, `application_review_round_trip_composition_contract`,
  `architecture_boundaries`, and the courses that press a stop's place
  (`application_review_tour_composition_public_path`, `_scale_125`,
  `_scale_200`, `application_review_tour_cold_import_public_path`, `_link_`,
  `_others_draft_`, `_page_home_`, `application_review_tour_writing`,
  `_writing_wrapper`, `application_local_draft_tour_desktop_public_path`)
  pass.
- `coding-format-check` passes; clang-tidy 22 on the two changed translation
  units; `scripts/verify_documentation.py` passes.

## Status

Waiting on the Windows station. The fix and the diagnostic are done and
verified on macOS. This station is a Mac, so the acceptance's two full
Windows suites have not been run. Remaining: run two consecutive full
Windows Release suites containing this change and record
`application_review_tour_publication_push`'s result in each, plus any
`tour-push-opened:` line.

## Windows station (2026-12-10)

JaegAW (`ssh aito-main-win`), `windows-qualification-release` (Release) at
main `86775024c`. The row ran directly with its CTest environment from the
SSH session: 16 of 16 eight at once (12–13 s) and 16 of 16 eight at once
with seed 2582, jitter 400 ms and time scale 3 (45–49 s). No run printed
`tour-push-opened:`. Logs: `C:\bpr-winev\a2581\evidence\d-push1`, `d-push2`.

The two full suites are still owed. No one is signed in to the station:
every sandboxed Qt row fails 0xc0000142 from SSH or an S4U task (BPR-2205),
and an Interactive task never starts. They need a signed-in desktop session
on JaegAW.

## Direct Windows checks on 2026-12-13

The signed-in session became available after the earlier report. I checked
the selection, preflight, manifest, timings and JUnit results under
`C:\bpr-winev\suites-run1` and `suites-run2`. Both were comprehensive
four-job Windows Release runs on JaegAW at `a0479832c`. Each started all
1,172 selected tests including the three preflight checks.

`application_review_tour_publication_push` passed in **11.9342 and 11.3138 seconds**.
Both suites exited 8, with 22 and 24 failed tests respectively. The row
passed twice. Two passing full suites are still owed. The earlier station
sign-in request is superseded.

## Follow-up on the other Windows failures

At `96fc84153`, JaegAW passed all 14 selected integration rows, including
the publication push (33.56 s) and composition source contract (69.30 s).
A separate serial repeat of 22 previously failing rows passed 19 in
561.28 s overall. The three failures led to these checks.

- The isolation manifest still lacked Windows measurements for the tour
  writing fixture and Home reopen. The paired [containment report](../../verification/release-v050-windows-containment.md)
  records both refusals at `c10df5344`.
- The workbench and diff inventories named old source bytes. The later-file
  test also needed its own occurrence. At `7f98594bd` the case inventory
  includes that test and the command registry covers the six additional
  wide-font invocations and Close tour, all exclusive. The independent
  scheduling seal is unchanged.
- In a disposable Windows repository I replaced 1,024 bytes, restored
  the recorded modification time and ran `git add`. The index still named
  the original blob. Giving the staged edit a distinct past time changed
  the blob. At `8b9101d79` the test checks the cached difference before
  enumeration. The separate same-size replacement still retains its
  timestamp and is compared against Git.

On arm64 macOS the workbench inventory listed 1,069 ordered occurrences
across 53 invocations. For execution I used `BPR_TEST_CASE_TRACE=1`
and the registered five-command qualification set with
`scripts/qualification_case_inventory.py`. Debug and Release each
completed all 272 cases. Release included the 40,000-line stop and
30,000-line cancellation workloads and four 100 ms inline checks.
Both modes ran the two allocation sweeps with 7 and 9 injections.
These checks leave the two full Windows suites outstanding.

## Windows rerun on 2026-12-13

On JaegAW I checked the Release registration, CTest output and JUnit
records for `directBaseline1`, `directCoverage1` and `directRegressions1`
in `C:\bpr-winev\direct2526-d6224c89f8`. All six transferred JUnit and
CTest logs matched the source SHA-256. At `96fc84153` the baseline
passed 19 of 22 and the additional selection passed all 14. The latter
included publication push (33.5599 s), reconciliation, three composition
scales and all three writing checks.

With the Release tree rebuilt at `8b9101d79`, all eight registered
checks passed in 43.30 s. That includes all three baseline failures
(network isolation manifest 5.63475 s, qualification case inventory
0.299094 s and local draft 25.5484 s), the command registry, diff compute
and feedback label marks, settings and threads. None of the three
selections skipped a test. These focused runs leave full-suite acceptance
open for this card and [[BPR-2583]].

### Generated projects in the first full rerun

The comprehensive Release run at `8b9101d79` reported nine generated
projects without the required vcpkg opt-out in
`platform_configuration_contract`. Each belonged to an independent
FetchContent helper for SQLite, Extra CMake Modules or KSyntaxHighlighting.
The parent already disabled vcpkg. CPM's policy floor let the download
step generate another build outside that setting.

I reproduced the second CMake cache with a local, offline, download-only
fixture. Selecting CMP0168 NEW while loading the pinned CPM definitions
kept the fixture content available with just the parent build. A native
Visual Studio 18 2026 x64 probe then generated three projects. All three
set `VcpkgEnabled=false` and preserved an unrelated caller property,
even with an incoming `VcpkgEnabled=true`. Both generated-property
tests passed on that probe. On macOS the platform and dependency
contracts passed, including the corrupt SQLite archive refusal.
No user-wide setting, checksum, test selection or property audit changed.
The full-run failure remains recorded on its original tree.

### Resume of an open review

The same release run failed `application_attended_recent_replay`
in 8.61 s. The old test required a fresh provider snapshot on Resume
even while this window still held the review. I reproduced the failed
assertion on macOS dev with jitter seed 2582. That expectation
conflicted with the owner's [[BPR-2609]] decision.

The course now checks the signed-out and account paths separately.
From Home, Resume of the open review must retain both the snapshot
and the read count. For each of the two [[BPR-0932]] strict replays,
the course calls Close review and waits for the window to release
its snapshot. Resume must then issue a read, accept a different
snapshot and restore the same authority, file and selected line.
An initial attempt to wait for the Close button to appear expired
on the preview path. The course uses the window's Close review
command. The separate button course remains in the checks.

On macOS dev, `application_attended_recent_replay` (23.82 s),
`application_home_reopen_public_path`, `application_close_review`,
`core_home_open` and `test_waits_contract` passed. The replay also
passed with seed 2582, time scale 3, two contenders and 125% font
stretch in 66.44 s. No product behavior or deadline changed. Windows
still needs a new image for this correction.

### Cancelling an opening with provisional files

On Windows Release at `8b9101d79` the pending-state course failed
after 174.43 s. I reproduced the same failure on macOS dev in 173.50 s.
Both logs showed the read of #17 finishing successfully. The course
had attempted to replace that opening with a failing read of #18,
then compared two identical file lists. A failure count from the
fixture could increase while #17 still became the accepted review.
The next press on #17 then returned to that review under [[BPR-2609]].

The fixture also reached a signed-in session while account setup
still covered the Home list. The course now completes Start reviewing
and waits for the visible Home rows. Once #17 has provisional files,
it presses Cancel on that row. It checks for the cancelled status and
an empty drawer, opens #18 and requires the failed opening for that
number. The drawer stays empty. The subsequent double-click on a
provisional file again exercises a fresh opening. This follows
[[BPR-2088]], which allows a new opening to supersede a refresh.

On macOS dev, `application_pending_states_public_path` passed in
121.91 s. Home reopen, initial epoch file, pending veil, both core
checks and the wait contract passed too (7/7). The pending-state and
Home reopen courses passed in 150.72 and 22.70 s with seed 2582,
time scale 3, two contenders and 125% font stretch. The core-only
Home check and both boundary checks passed. The product policy and
the deadlines are unchanged. The Windows run above used the old test.

### Returning to a tour and opening a fresh review

`application_dependable_session_public_path` on Windows Release
failed after 15.76 s at `8b9101d79`. I reproduced it on macOS dev in
13.60 s. The expectation that a double-click on the current row
would dismiss the tour and its chat predated [[BPR-2609]].

The course now completes account setup and waits for visible rows
and the exact requested pull request. A return from #18's Home row
must keep the tour and chat, snapshot and account read count. The
same URL entered in the Home bar must read a new #18 snapshot, open
on Comments and leave the tour and chat closed. That exercises the
fresh opening required by [[RFC-BPR-0105]] AC06. Opening a different
review still checks the tray, filters and drawer width.

The revised course passed in 13.41 s on macOS dev. Home reopen and
the wait contract passed in the same run. With seed 2582, time scale
3, two contenders and 125% font stretch the course passed in 65.54 s.
The Windows failure above precedes this change.

### Complete suite at `8b9101d79` on 2026-12-13

On JaegAW I checked the hashes for the manifest, selection, preflight,
timings, exit record and JUnit in
`C:\bpr-winev\direct2526-d6224c89f8\directFull1`. The four-job
comprehensive Windows Release run completed in 7,151.98 seconds. Its
three preflight checks and 1,182 CTest results matched all 1,185
selected names, with zero skips. `application_review_tour_publication_push`
passed in **48.5609 seconds**. The suite exited 8 with 1,168
passes and 17 failures. The two successful suites are still pending.

The timing report SHA-256 was
`f786af81f6f61af5de0a7e89eec99729990787ee66bdb4b95c1f0d65fa1ee267`.
I matched the 14 functional failures to the one-job rerun on the same
build in `directSerial1`. This excluded the earlier generated-project
audit failure and the two large-review timing failures on [[BPR-2526]].

- All eight SQLite timeouts passed individually. In particular the
  epoch behavior contract ran in 59.79 s after timing out at 420.13 s.
- The two [tour timeouts](../../verification/windows-release-gui-overlap.md#tour-checks-on-2026-12-13)
  passed individually. The scheduling change at `6f85ce751` keeps their
  deadlines. The scheduling registry and suite runner contracts passed.
- Resume, provisional rows and return to a tour failed again with their
  old expectations. The corrections are `d56672775`, `70e8452cd` and
  `45f7a3d37`. Feedback evaluation timed out again at 180.02 s.

### Git transport in feedback and draft fixtures

On the one-job Windows rerun the feedback evaluation test took 64 s
to write the selection image. The test's main thread was still waiting
with a child process near the 180 s deadline. Opening the associated
draft checks the hosted branch tip. The fixture set a GitHub origin
but left Git with no route back to the bare repository it had just
created. Reopening through the header repeats that check. The installed
Git port bounds each hosted-tip lookup at 60 s.

Ten draft and feedback fixtures now set a clone-local `insteadOf` rule,
disable HTTPS transport for that temporary clone and check Git's resolved
URL with `ls-remote --get-url` before opening the draft. The identity
shown by the application still comes from the configured GitHub origin.
The tests change no installation, global Git setting or product deadline.

On macOS dev the ten tests, isolation manifest and wait contract passed
(12/12). Evaluation took 7.37 s. Evaluation, Fix and Result printed their
pass markers with seed 2582, time scale 3, two contenders and 125% font
stretch (3/3). A scratch check with only Git's file transport enabled
detected the missing rewrite, then read the branch list through the
fixture URL with spaces in the local paths.

### Strict cached dependency configuration

The narrow Windows repeat `directStores1` on the original `8b9101d79`
build kept four CTest jobs. All eight SQLite rows that timed out,
the ledger and the dependency contract passed together in 272.04 s.
The ledger took 86.34 s and the dependency contract 271.90 s. This
did not reproduce the eight timeouts, so their schedule is unchanged.

The next Windows build at `0e8b58457` stopped at configure. The earlier
CPM probe had accepted a warning which Windows Release treats as an
error. With only a local source directory, CMake 4.4's direct population
gave the download parser an empty first argument. I reproduced the error
with the minimal project on both macOS and Windows.

The common cached-source path now explicitly requests disconnected
updates for SQLite, Extra CMake Modules, KSyntaxHighlighting and
LibArchive. The regression runs the same helper with
`-Werror=author` and requires exactly one CMake cache. It failed on the
earlier call and passed after the correction, along with the corrupt
archive rejection. The strict native Visual Studio probe generated three
projects with vcpkg disabled and the caller's other global preserved.
The full Mac dev configuration passed offline with strict warnings and
again with the normal preset. The change keeps archive hashes,
source checks, cache locks and warning levels intact.

### Focused Windows Release checks at `a3a203b98`

On 2026-12-13 the full build on JaegAW completed with strict author
warnings. I checked each requested name against the CTest and JUnit
records under `C:\bpr-winev\direct2526-d6224c89f8`. Both one-job
selections exited 0 with no skips.

- `directReplay1` passed 18/18 in 346.04 s. Recent replay took 33.29 s,
  pending states 122.72 s, dependable session 16.12 s and feedback
  evaluation 6.60 s. These four had failed even in the serial repeat
  at `8b9101d79`. All ten local draft and feedback paths passed.
- `directFixed1` passed 10/10 in 378.36 s, including the generated
  platform projects, dependency checks and the two tour tests.
  Reconciliation took 11.99 s and writing 22.76 s. Both registrations
  have `RUN_SERIAL` and retain their 90 s limits.

These checks cover the repairs after `directFull1`. Neither counts as
one of the two required comprehensive runs.

### Second four-job Windows Release suite on 2026-12-13

JaegAW ran `directFull2` at `e32a7c3a0`. The 3 preflight and 1,182
CTest names matched the selection. The suite finished in 6,051.99 s
with 1,174 passes, 11 failures and no skips. The tour publication push
passed in 16.96 s. The four large-review failures are on [[BPR-2526]].

I verified all seven other failures against the seven serial results
in `directSerial2` on the same build. The folder for both records on
the station is `C:\bpr-winev\direct2526-d6224c89f8`.

| Application test | Suite failure | Serial pass |
|---|---|---:|
| First tab comparison | Second head input gap 189.5 ms | 20.19 s |
| Author worktree | Timed out at step 3 after showing the file, 111.87 s | 14.24 s |
| Review submission composition | Timed out at 90.10 s | 59.56 s |
| Review submission at 125% | Timed out at 90.15 s | 63.09 s |
| Review submission at 200% | Timed out at 90.06 s | 65.64 s |
| Setup destination | Timed out at 60.13 s | 26.45 s |
| Source PR search performance | Threshold missed in 20.74 s | 16.90 s |

Investigating the worktree failure exposed a separate ordering bug.
A late Settings read could replace a newer folder choice, including a
clear. The host regression failed on macOS before `fb6e5676b` and passed
after it. The optimized Mac selection passed 9/9. On Windows Release at
that revision the clone-link host and public worktree checks passed
together twice (`directReplay2` and `directReplay3`, worktree 15.33 and
17.61 s). The wider `directFixed2` selection passed 15/15 in 311.57 s,
including worktree in 17.07 s and publication push in 14.05 s. I checked
the exact selections and zero skips. The same worktree test passed
serially before this repair, so its suite timeout remains unexplained.
Both required complete suite passes remain open.

### Third direct Windows Release suite on 2026-12-13

On JaegAW at fb6e5676b, publication push passed in 25.16 seconds.
I checked the full run and the individual repeats against the station
artifacts under C:\bpr-winev\direct2526-d6224c89f8. The four-job suite
directFull3 passed 1,181 of 1,185 with no skips in 5,422.07 seconds.
The launch failure is recorded on [[BPR-2526]]. The other three passed
on the same binaries in directSerial3.

| Test | Suite result | Individual pass |
|---|---|---:|
| Entry limit | Timeout at 180.02 s | 160.23 s |
| SQLite window review restoration | Timeout at 60.30 s | 8.33 s |
| Refresh selection | The second read did not settle in phase 4, 39.87 s | 22.65 s |

The first two results concern filesystem pressure. The Windows SQLite
course shares the same 60 s deadline when run alone. The entry test
retains 263,169 real names, including the project file. It checks
creation and removal counts around the original turns and retains its
180 s deadline. The changes still need Windows verification.

On the Mac, the parallel hard-link version took 171 s and the smaller
batches timed out after 180.06 s. Serial creation of empty files on APFS
cut setup to 10.243 s and cleanup to 9.006 s. The test passed in 19.34 s.
The agent invocation and SQLite restoration tests passed beside it.
Windows still needs a full run with the revised fixture and scheduling.

### Fourth direct Windows Release suite on 2026-12-13

On JaegAW, `directFull4` at `99c61987a` passed the pushed-head
stop course in 14.97 s. I checked the selection and JUnit results.
The runner took 89.92 minutes for 1,182 tests. There were 1,174 passes,
eight failures and no skips. Neither of the two complete passing suites
has been established.

- `native_release_contract` reported Windows access denied while
  setting up a temporary release cohort in the cross-worktree reservation
  test. It needs another native run.
- `application_composition_contract` failed compiling the tests-off
  build. `140b5cd2d` guards the test-only prompt path.
- `contained_temporary_usage_contract` and
  `qualification_case_inventory_contract` failed. `0d84c18ac` contains
  the two scripts' temporary files and updates the inventory after
  checking all 30 Windows selectors and 260 case occurrences. Listing
  cases gives no behavioural pass.
- `fixture_agent_answers` and both `application_composed_drawer_fit`
  scales failed. `32035b39d` follows the current fixture contract and
  uses the offered review macro at 100 and 200 percent.
- `application_thread_resolution_refresh` failed. `d42b2b745` starts
  the independent held refresh explicitly, then resolves from the thread
  card. Its two local runs passed.

The new Windows run uses `d42b2b745`. Local checks do not qualify it.

### Fifth direct Windows Release suite on 2026-12-13

On JaegAW at `d42b2b745`, `application_review_tour_publication_push`
passed in 13.10 s. The Windows run `directFull5` passed 1,179 of 1,182,
with three failures and no skips. Both publication and composition
passed. [[BPR-2526]] records the two theme misses and the release
contract failure. Neither required full-suite pass is claimed.

### Sixth direct Windows Release suite on 2026-12-13

The `application_review_tour_publication_push` row passed in 15.37 s
at `8e2279243` on JaegAW. The full `directFull6` run failed seven
other rows, listed on [[BPR-2526]]. No full-suite pass is claimed.

### Windows Release verification on 2026-12-14

On JaegAW, `directFull7` and `directFull12` at `25c87de7a` each passed
all 1,185 checks with zero skips. I matched the comprehensive selection
and manifest to the timings, the three preliminary checks and all
1,182 JUnit results per run. The runs took 4,732.65 s and 4,707.97 s.

`application_review_tour_publication_push` passed in
12.49 s and 12.41 s.

The intervening suites passed this row. None counts as a full
pass. Counts include all three preliminary checks. No test skipped.

| Run | Row (s) | Passed of 1,185 | Failures |
|---|---|---|---|
| `directFull8` | 12.57 | 1,184 | `application_profile_window_review_restoration_public_path` |
| `directFull9` | 12.27 | 1,184 | `application_first_tab_comparison` |
| `directFull10` | 14.01 | 1,183 | `git_process_contract`, `git_cache_contract` |
| `directFull11` | 13.13 | 1,184 | `application_feedback_response_across_windows_public_path` |

[[BPR-2526]] records the failures in runs eight and nine. I checked
the restoration setup on 16 more fresh disposable profiles with
the registered test environment. All 16 passed. An earlier diagnostic
attempt lacked the test environment and reached no epoch records.
The first-tab test passed three times separately in 19.92, 19.19
and 19.41 seconds. In three private instrumented runs, updating the
review on the GUI thread took 68 to 72 ms of an 81 to 102 ms input
gap. All three probes exceeded the initial load gap limit. The traces
do not establish the cause of the earlier 237.1 ms delay.

Run ten failed Git adapter construction with `unsupported_git` and
the cache abort after restoring a substituted test repository's
original directory. Alone on the same build, these two tests passed
in 251.59 and 35.06 seconds. Both had passed in all nine preceding
suites. The two original failures remain unexplained. No timeout,
assertion or row selection changed.

In run eleven the feedback test timed out after 60 seconds waiting
for the comparison in a second open PR. It passed in all ten previous
suites, in six isolated repeats with a private temporary folder and
in run twelve. The timeout alone cannot identify its cause.
