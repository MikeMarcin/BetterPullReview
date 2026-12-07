---
schema: "implement-rfc.card.v1"
id: "BPR-2526"
title: "Windows Release large-review launch and history courses miss their timing targets"
status: "Blocked"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
blocked_by: "native-station-evidence"
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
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
