---
schema: "implement-rfc.card.v1"
id: "BPR-2531"
title: "Windows Debug splits the insights course's 250 ms main-thread block into two stalls"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
acceptance: [{"criterion":"Second stall is separate Debug work; Debug requires at least one >=240 ms stall","outcome":"pass","revision":"001daaa52","evidence":{"kind":"command","command":"ctest --preset windows-dev / windows-qualification-release -R '^application_insights_public_path$' -j 1 on JaegAW","detail":"Debug passed 7.83 s: insights-stall-timing:nongating-debug exact_one=0 stalls=2 longest=257038 under_330ms=1. Release passed 2.67 s on the exact check. C:\\bpr-winev\\evidence\\dbgrows\\lasttest-1.log"}}]
---

# BPR-2531: Windows Debug splits the insights course's 250 ms main-thread block into two stalls

## Finding

`application_insights_public_path` fails consistently in Windows Debug at
"real250ms main-thread block becomes exactly one stall"
(`tests/end_to_end/insights_public_path_tests.cpp`, about line 488):
observed stalls=2, longest 258 ms. Release passes.

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

This is a Debug timing result, nongating under the owner's 2026-10-26 policy;
it is carded on the release's condition. A second stall may be Debug's own
slowness near the block rather than the detector double-counting one block.

## Acceptance

- Determine whether the second stall is a separate real Debug stall or the
  detector splitting one block.
- If the detector splits it, fix the detector. If it is a separate Debug
  stall, record the course's exact-count check as timing and let Debug
  require at least the one stall of at least 250 ms.

## Diagnosis (2026-12-07, from source and the build 151 figures)

The second stall is a separate real Debug stall, not the detector splitting
the block.

- `qt::event_loop_metrics` (`src/adapters/qt/src/event_loop_metrics.cpp`)
  starts a turn on the first event delivered inside an event loop and ends it
  only on the dispatcher's `awake` or `aboutToBlock` signal. Qt's Windows
  dispatcher emits those between message dispatches, never while a handler
  runs, and the course's block is one `QThread::msleep(250)` inside one timer
  handler that calls no `processEvents`. So the block cannot become two
  samples.
- The figures agree: the longest stall is 258 ms, which already holds the
  whole 250 ms sleep. Two pieces of one block could not include one of 258 ms
  and another over 100 ms; the second stall is more than 100 ms of other work
  in another turn of the course's 400 ms loop (Windows Debug is far slower
  than Mac Debug at, for example, the startup work the loop delivers).
- Events processed by the course's own `until` (`processEvents` outside any
  `exec`) are never measured, so the only measured loop before the check is
  the course's 400 ms latency loop.

No detector change is needed.

## Change

`tests/end_to_end/insights_public_path_tests.cpp`: optimized builds keep the
exact check (one stall, 240 ms to 330 ms). Debug requires at least one stall
of at least 240 ms (the course's existing tolerance for the 250 ms sleep) and
that the public snapshot shows the stored count, and records the exact count
and the 330 ms upper bound as nongating timing on an
`insights-stall-timing:nongating-debug` line (owner's Debug timing policy,
2026-10-26).

## Remaining evidence

- Windows Debug: `application_insights_public_path` passing on the
  qualification station with the change, its `insights-stall-timing` line
  recorded (expected `stalls=2`, `exact_one=0`). Not run: this was done on a
  Mac.
- Windows Release: unchanged path; the next qualification run confirms it
  still passes.

## Mac evidence (c96fd9c43)

`ctest --test-dir build/dev -R '^application_insights_public_path$' -V`
(macOS Debug) passes through the Debug branch:
`insights-stall-timing:nongating-debug exact_one=1 stalls=1 longest=255803
under_330ms=1`. clang-format 22 and clang-tidy 22 (`--warnings-as-errors`)
pass on the test file; the documentation gate passes.

## Windows evidence (2026-12-07)

Windows station JaegAW, `windows-dev` tree (Visual Studio 18 2026, MSVC
14.51) built from `001daaa52` (`main` `0604cdd84` plus test-only logging in
two unrelated courses), run in the owner's interactive session through a
scheduled task, one row at a time
(`ctest --preset <preset> -R "^(…|application_insights_public_path|…)$" -j 1`):

- Debug (`windows-dev`): Passed, 7.83 s, through the Debug branch:
  `insights-stall-timing:nongating-debug exact_one=0 stalls=2 longest=257038 under_330ms=1`.
  As predicted: two stalls, the longest (257 ms) holding the whole 250 ms
  block, so the second is separate Debug work, not a split block.
- Release (`windows-qualification-release`): Passed, 2.67 s, on the
  unchanged exact check.

Logs: `C:\bpr-winev\evidence\dbgrows\lasttest-1.log` (Debug),
`C:\bpr-winev\evidence\lasttest-before-dbgrows.log` (Release), summaries in
`dbgrows\ctest-1.log` and `relrows\ctest-1.log`. Acceptance is met.
