---
schema: "implement-rfc.card.v1"
id: "BPR-2529"
title: "Update from target's Status action is not after the conflict row in Windows Debug"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
acceptance: [{"criterion":"Course passes in Windows Debug and Release and on macOS","outcome":"pass","revision":"001daaa52","evidence":{"kind":"command","command":"ctest --preset windows-dev / windows-qualification-release -R '^(application_update_from_target_public_path|qt_pull_request_overview_page)$' -j 1 on JaegAW","detail":"Debug 66.55 s and 56.96 s, Release 32.28 s and 5.05 s, update-from-target:pass; no split condition failed. macOS passed earlier on the lane. C:\\bpr-winev\\evidence\\dbgrows\\ctest-1.log, relrows\\ctest-1.log"}}]
---

# BPR-2529: Update from target's Status action is not after the conflict row in Windows Debug

## Finding

`application_update_from_target_public_path` fails consistently in Windows
Debug (Release passes this build) in about 6 s at "the Status action follows
the conflict in the drawer and in keyboard order"
(`tests/end_to_end/update_from_target_public_path.cpp`, line 116). It also
failed on build 145 (Release) and build 148 (Debug).

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Investigation so far (2026-12-07, from source only)

The check is a single `expect`, not a `wait`: the conflict row must be
visible, share the press's parent, lie above it and have
`nextInFocusChain() == press`. The preceding wait only waits for the press
to fit the visible drawer. If the Status drawer builds the conflict row after
the press, or rebuilds it while the workspace check runs, the focus chain can
put another widget between them. Three builds, both configurations, make a
real keyboard-order defect plausible rather than a slow-host race.

## Diagnosis and fix (2026-12-07, macOS)

`pull_request_overview_page::present_attention` deleted and made every
Needs attention row again on each call, and the overview calls it for every
projection it presents (`present` and `present_review_requests` through
`present_status`) as well as for replies to me and the Checks header. While
the held workspace check runs, projections keep arriving, so the conflict
row was replaced under the course. A row made again is hidden until the
layout's queued show runs and keeps a default geometry until the layout
activates, so the course's single `expect` could read a new row that was
not yet visible or placed, after the wait on the press (which is never made
again) had already passed. The slower the host, the likelier a rebuild
lands in that gap, which fits Windows Debug failing every time and Release
only sometimes. The focus chain itself is set by `setTabOrder` on every
rebuild and holds on macOS before and after one. A person met the same
defect: the keyboard on the conflict row was lost at each projection.

The fix keeps what the rows say (`attention_row`: kind, resting and hovered
text, status text, accessible name) and makes them again only when that
changes. A rebuild shows each new row at once rather than at the layout's
queued show, and keeps the keyboard on the conflict row as it already meant
to on the replies row (`setFocus` on a row not yet shown gave it nothing;
the Qt course caught that). The course now waits for the drawer to settle (the
press fits, the conflict row is shown, the press lies under it) and splits
the remaining checks so a Windows failure names its condition: same list,
and `nextInFocusChain() == press`. `qt_pull_request_overview_page` checks
the order, that an unchanged projection leaves the row (shown, focused,
before the press), and that a rebuild from a changed replies tally keeps
the keyboard and the order before and after the layout runs.

macOS evidence (dev preset, arm64 Debug): `ctest --preset dev -R
"^(qt_pull_request_overview_page|application_update_from_target_public_path|application_status_attention_public_path|application_setup_destination_public_path|application_replies_to_me_public_path|application_overview_summary_1|architecture_boundaries)$"`
passed; the new Qt checks failed before the immediate show was added.
clang-format 22 and clang-tidy 22 (`--warnings-as-errors`) pass on the
touched files.

Remaining: no Windows run of the changed course yet. Which of the four
conditions failed on build 151 is inferred from source, not observed; the
split messages record it on the next Windows Debug and Release run.

## Acceptance

- Record which of the four conditions fails on Windows (split the
  `expect` or log each).
- If keyboard order is wrong, fix the drawer so the conflict row precedes the
  action in the focus chain whenever both are shown (`setTabOrder` after
  every rebuild), with a check that holds after a rebuild.
- If it is a settle race only, wait for the settled projection before the
  check.
- The course passes in Windows Debug and Release and on macOS.

## Windows evidence (2026-12-07)

Windows station JaegAW, `windows-dev` tree (Visual Studio 18 2026, MSVC
14.51) built from `001daaa52` (`main` `0604cdd84` plus test-only logging in
two unrelated courses), run in the owner's interactive session through a
scheduled task, one row at a time
(`ctest --preset <preset> -R "^(…|application_update_from_target_public_path|qt_pull_request_overview_page|…)$" -j 1`):

| Row | Debug | Release |
|---|---|---|
| `application_update_from_target_public_path` | Passed, `update-from-target:pass`, 66.55 s | Passed, 32.28 s |
| `qt_pull_request_overview_page` | Passed, 56.96 s | Passed, 5.05 s |

No condition of the split check failed in either configuration, so none is
recorded as failing: with the rows no longer made again for an unchanged
projection, the course's wait on the settled drawer and its focus-chain
check both hold on Windows. Logs:
`C:\bpr-winev\evidence\dbgrows\ctest-1.log` and
`C:\bpr-winev\evidence\dbgrows\lasttest-1.log` (Debug),
`C:\bpr-winev\evidence\relrows\ctest-1.log` and
`C:\bpr-winev\evidence\lasttest-before-dbgrows.log` (Release, the Release
run's full output). macOS passed earlier (above). Acceptance is met.
