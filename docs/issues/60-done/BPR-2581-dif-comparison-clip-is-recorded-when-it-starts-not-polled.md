---
schema: "implement-rfc.card.v1"
id: "BPR-2581"
title: "Dif comparison clip is recorded when it starts, not polled"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows","mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json","origin":"full Windows suites on 2026-12-08, recorded on BPR-2525","milestone_plan":{"id":"bpr-2581-dif-comparison","path":"docs/rfcs/plans/bpr-2581-dif-comparison/milestone-plan.json"}}
acceptance: [{"criterion":"The course records the clip when the Dif starts it and passes under the hostile conditions and in two full Windows suites","outcome":"pass","revision":"a0479832cb1cfa19e5e9b73b22f142bc2063bff7","evidence":{"kind":"artifact","detail":"The comparison course reads the recorded start from 7bd6d1e17. Full JaegAW Release suites-run1 and suites-run2 timings.json and junit.xml show this course passing in 13.645 and 13.6991 s. Both suite exits were 8 from other failures. Hostile macOS replay at seed 2581 with 125% font stretch passed both tests. See the table for JUnit digests."}}]
---

# BPR-2581: Dif comparison clip is recorded when it starts, not polled

## Finding

`application_agent_finding_dif_context_contract` failed `dif-showed-comparison` in one Windows suite: `agent_finding_composition_public_path.cpp:689` polls the frame for the one-shot `compare_glance` clip (about 1 s), so a loaded run can miss it (evidence `0:1:1:1:1:1:0`).

## Acceptance

- The course records the clip when the Dif starts it, and passes under `--profile hostile` and in two full Windows suites.

## Fix

The Dif now records each clip when it starts it.
`dif_widget_statistics::StartedClips` holds one bit per clip index, set in
`dif_widget::play` and in Home's automatic start, and `dif_widget::started`
reads it. The `dif-context` course no longer samples `current_frame()` for
the glance: choosing the AI tools cues `compare_glance` synchronously, and
after the corner placement settles the course reads
`dif->started(compare_glance)`. A station that spends the glance's second
settling the corner still sees it. The record outlives the clip and is not
cleared by a context reset; a refused cue records nothing.

`qt_dif_runtime` covers it: a refused cue records no start, a started
`compare_glance` is recorded and `consider` is not, the record survives
`reset_contextual`, and Home records its greeting.

## Verification (macOS, dev preset)

- `ctest --preset dev -R '^(qt_dif_runtime|application_agent_finding_dif_context_contract)$'`:
  both pass.
- `scripts/run_test_suite.py --preset dev --tests-regex
  '^(application_agent_finding_dif_context_contract|qt_dif_runtime)$'
  --jitter-seed {2581,2582,2583} --time-scale 3 --contend 2` (the hostile
  profile's conditions; its own regex, `public_path|^qt_.*_scale_`, does not
  select this `_contract` row): all three seeds pass (dif-context 27.2 s,
  24.0 s, 23.5 s).
- `ctest --preset dev -R '^application_agent_finding'`: the 14 courses of
  `agent_finding_composition_public_path` pass.
  (`application_agent_finding_protocol` is a separate binary not built in
  this tree.)
- `coding-format-check`, clang-tidy 22 on the three changed translation
  units, `scripts/verify_test_waits.py` and `scripts/verify_documentation.py`
  pass.

## Initial status before station verification

Waiting on the Windows station. The fix is done and verified on macOS. This
station is a Mac, so the acceptance's two full Windows suites have not been
run. Remaining: run two full Windows suites containing this change and record
`application_agent_finding_dif_context_contract`'s result in each.

## Windows station (2026-12-10)

JaegAW (`ssh aito-main-win`), `windows-qualification-release` (Release) at
main `86775024c`. The row ran directly with its CTest environment from the
SSH session: 8 of 8 four at once (13–14 s) and 8 of 8 four at once with
seed 2581, jitter 400 ms and time scale 3 (37–41 s), each
`agent-finding-dif-context:pass`; `qt_dif_runtime` passes. Logs:
`C:\bpr-winev\a2581\evidence\d-dif1`, `d-dif2`.

At that point both suites were outstanding. No one was signed in to the station.
every sandboxed Qt row fails 0xc0000142 from SSH or an S4U task (BPR-2205),
and an Interactive task never starts. They need a signed-in desktop session
on JaegAW.

## Verification and execution record

On 2026-12-12 I checked both subsequent JaegAW runs in
`C:\bpr-winev\suites-run1` and `C:\bpr-winev\suites-run2`.
The suites checkout at `a0479832cb1cfa19e5e9b73b22f142bc2063bff7` includes
`7bd6d1e17`. Both Release runs selected and started the full graph, four
jobs each, with a complete preflight. Each manifest has one
`application_agent_finding_dif_context_contract` with a 120 s timeout.
The timings and JUnit records agree.

| Run | Comparison course | Complete suite including preflight | JUnit SHA-256 |
|---|---|---|---|
| 1 | Passed in 13.645 s | 1,150 passed, 22 failed | `4cde27990246f669e948aa4dd44c75f6c3ec0ebab3d2382c53cd45b124cff161` |
| 2 | Passed in 13.6991 s | 1,148 passed, 24 failed | `b0fa71996e66d41260a127306257bc0f48a0d69bab9d0e12db823ffe6e94b7c6` |

Both suites returned 8. This card requires this course to pass in both runs.
The other failures remain open for Windows qualification. The four files
changed by the fix remain unchanged on main. On macOS dev I repeated
`qt_dif_runtime` and the comparison course using jitter seed 2581, time
scale 3, two contention workers and 125% font stretch. Both passed.
