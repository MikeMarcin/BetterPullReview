---
schema: "implement-rfc.card.v1"
id: "BPR-2527"
title: "Windows Debug watchdog timeouts cut off window-scale, line-draft and setup-destination courses"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
acceptance: [{"criterion":"Bounded Debug watchdog, Release unchanged","outcome":"pass","revision":"001daaa52","evidence":{"kind":"command","command":"ctest --preset windows-dev / windows-qualification-release -R <the five rows> -j 1 on JaegAW (interactive session)","detail":"Debug rows ran under TIMEOUT 1200/600 s; Release rows passed under their unchanged 300/60 s. C:\\bpr-winev\\evidence\\dbgrows\\ctest-1.log, relrows\\ctest-1.log"}},{"criterion":"Functional checks pass in Windows Debug","outcome":"pass","revision":"001daaa52","evidence":{"kind":"command","command":"ctest --preset windows-dev -R <the five rows> -j 1 on JaegAW","detail":"window_scale_100/125/200 355.35/371.43/394.16 s (workbench-window-tests:pass), line_draft 84.81 s (workbench-line-draft:pass), setup_destination 73.51 s (setup-destination-public-path:pass). C:\\bpr-winev\\evidence\\dbgrows\\lasttest-1.log"}}]
---

# BPR-2527: Windows Debug watchdog timeouts cut off window-scale, line-draft and setup-destination courses

## Finding

In Windows Debug these courses consistently reach their watchdog, solo
included, before their semantic checks finish:

- `qt_workbench_window_scale_100`, `_125`, `_200` (300 s)
- `qt_workbench_line_draft` (60 s)
- `application_setup_destination_public_path` (60 s)

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

Debug timings are nongating (owner, 2026-10-26), but Debug functional checks
are kept: a larger bounded Debug watchdog may let them finish.

## Acceptance

- Each course gets a bounded Debug watchdog (or Debug-only budget) large
  enough to reach all its semantic checks on the Windows station; Release
  bounds are unchanged.
- Each course then passes its functional checks in Windows Debug, or the
  functional failure it reaches is carded with its actual message.

## Change

Each row's `TIMEOUT` is now `$<IF:$<CONFIG:Debug>,…>`, the form the
review-submission and source-find rows already use, with a comment at the row:

| Row | Debug | Every other configuration |
|---|---|---|
| `qt_workbench_window_scale_100`, `_125`, `_200` | 1200 s | 300 s (unchanged) |
| `qt_workbench_line_draft` | 600 s | 60 s (unchanged) |
| `application_setup_destination_public_path` | 600 s | 60 s (unchanged) |

Sizing: the window-scale rows took about 105 s in Windows Release
([[BPR-0653]]) and four times their Release bound covers a Debug-to-Release
ratio of about eleven; the two 60 s rows get ten times theirs. The build 151
cutoffs at 300 s and 60 s are lower bounds, not completions, so no Windows
Debug completion time is known yet. No course, assertion or inner budget
changed. `docs/development/build-and-test-reference.md` ("Run budgets and row
timeouts") records the rows beside [[BPR-1973]]'s.

## Verification frontier

Done on macOS (2026-12-07):

- A configured dev (Debug, single-config Ninja) graph gives the five rows
  1200, 1200, 1200, 600 and 600 s.
- A standalone CMake probe of the same expression gives 60 s for
  single-config Release and RelWithDebInfo, 600 s for Debug, and under Ninja
  Multi-Config 600 s for `-C Debug` and 60 s for `-C Release`.
- `python3 scripts/verify_documentation.py --root .` passes.

Not done: the macOS run of the five rows. The shared disk ran out (under 1 GiB
free) while the dev build was linking, so the tree was removed. No test source
changed, and the Release bounds are unchanged.

Remaining (Windows station): in a Windows Debug qualification graph, run the
five rows solo and check that each reaches its pass marker
(`workbench-window-tests:pass`, `workbench-line-draft:pass`,
`setup-destination-public-path:pass`) inside the new bound. Record the elapsed
times here. If a row then fails a functional check, card that failure with its
actual message. If a row still hits the new bound, treat it as a possible hang
and diagnose it rather than raising the bound again. This card stays in
progress until that Windows evidence is recorded.

## Windows evidence (2026-12-07)

Windows station JaegAW (Windows 11 x64, i9-10900KF), `windows-dev` tree
(Visual Studio 18 2026, MSVC 14.51), built from `001daaa52` (`main`
`0604cdd84` plus test-only logging in two unrelated courses), run in the
owner's interactive session (session 1) through a scheduled task, one row
at a time:
`ctest --preset windows-dev -R "^(qt_workbench_window_scale_(100|125|200)|qt_workbench_line_draft|application_setup_destination_public_path|…)$" -j 1 --output-on-failure`.
Logs: `C:\bpr-winev\evidence\dbgrows\ctest-1.log` and its full output
`C:\bpr-winev\evidence\dbgrows\lasttest-1.log`.

| Row | Debug result | Debug elapsed | Debug bound | Release elapsed (same commit) |
|---|---|---|---|---|
| `qt_workbench_window_scale_100` | Passed, `workbench-window-tests:pass` | 355.35 s | 1200 s | 44.79 s |
| `qt_workbench_window_scale_125` | Passed, `workbench-window-tests:pass` | 371.43 s | 1200 s | 48.84 s |
| `qt_workbench_window_scale_200` | Passed, `workbench-window-tests:pass` | 394.16 s | 1200 s | 57.99 s |
| `qt_workbench_line_draft` | Passed, `workbench-line-draft:pass` | 84.81 s | 600 s | 13.42 s |
| `application_setup_destination_public_path` | Passed, `setup-destination-public-path:pass` | 73.51 s | 600 s | 27.40 s |

Each row reached its pass marker with every functional check, at about a
third of its new Debug bound (the window-scale rows) or less; none hit it.
The Release rows (`windows-qualification-release`,
`C:\bpr-winev\evidence\relrows\ctest-1.log`) passed inside their unchanged
bounds. Both acceptance lines are met.
