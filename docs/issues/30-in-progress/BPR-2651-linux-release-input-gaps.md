---
schema: "implement-rfc.card.v1"
id: "BPR-2651"
title: "Linux Release misses the 100 ms input target in first_tab_second_head and unavailable_file_selection on a quiet machine"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2, i9-10900KF) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen), source f79cfcad1; reproduced on the idle machine (load 0.2-2)","related_cards":["BPR-2526","BPR-1264","BPR-1598"],"related_rfcs":[]}
acceptance: []
---

# BPR-2651: two Linux Release input gaps miss on a quiet machine

## What is wrong

Build 168's Ubuntu run failed `application_unavailable_diff_public_path`,
`application_large_review_pathological` (`unavailable_file_selection`,
107-109 ms) and `application_first_tab_comparison`
(`first_tab_second_head`, 111.5 ms) against the 100 ms input target. The
Windows MSVC build was compiling on the same PC at the time. On the idle
machine, alone (load 0.2-2), the unchanged build 168 binary still misses:

| Course, phase | Runs | Misses | Gaps (ms) |
|---|---|---|---|
| unavailable diff, `unavailable_file_selection` | 6 | 2 | 112.3, 119.0 (GUI CPU 88-92) |
| pathological, `unavailable_file_selection` | 6 | 1 | 111.9 |
| first tab, `first_tab_second_head` | 6 | 4 | 113.2, 125.3, 130.0, 230.2 (GUI CPU 34-64) |

The 2026-11-18 Linux basis (Qt 6.11.2) measured these phases at 23-37 ms.
This box now runs Qt 6.12.1 on Ubuntu 26.04.

### `unavailable_file_selection`

Its largest gap is the phase's final interval. The course's readiness check
called `window.grab()`, which draws the whole window (about 45-50 ms of GUI
CPU here). The check runs in the readiness timer and again in the recheck
after the loop ([[BPR-2526]]'s finding), so failing runs drew the window
twice in one gap. Commit `9c5384282` (branch SHA) captures the settled
window once, inside the timed interval, as BPR-2526 does for the
responsiveness course. In 8 runs each afterwards, the gaps are bimodal:

- unavailable: 45.9-48.3, but 88.3, 97.9, 100.8 and 102.6 in four runs;
- pathological: 47.8-50.8, but 92.8-99.2 in four runs, all passing.

In the high mode the product's own turn and the course's single capture
land in one gap. On macOS Release (build 168 reports) the phase is
78.8-94.1 of 100, so it is near the limit there too.

### `first_tab_second_head`

The gap falls mid-phase, not at the end. About 60-170 ms of it is the GUI
thread blocked (wall minus CPU, with no scheduler wait), not computing.
macOS Release measures 23.1. BPR-2526 recorded the same phase on Windows at
189.5 and 237.1 ms, each with a catalogue conflict
(`epoch.failed catalog_prepare operation_conflict`), and left both misses
standing. The Linux runs log the same conflict.

## Not yet known

What blocks the GUI thread in `first_tab_second_head`. A main-thread stack
sampler (an LD_PRELOAD that signals the main thread while it is out of
`poll` for 15 ms or more) could not be attached under ctest: the test
isolation unsets `LD_PRELOAD`. Run directly, the course fails "review load
timed out" with or without the sampler, so the direct invocation differs
from ctest's. The next step is to sample through a ctest-run course, or to
add GUI-thread stall tracing to the benchmark.

## Owner decision needed

Release timing gates on Linux. These phases miss intermittently on the
designated station, so the release needs one of:

- a product fix for the blocked turn after a catalogue conflict;
- a decision on whether the course's own settled-frame capture belongs in
  the input-gap figure or only in the phase's completion time;
- or a named known miss in `PlatformKnownInputMisses` with this card as its
  owner. The file's rule forbids raising a limit to absorb a miss.
