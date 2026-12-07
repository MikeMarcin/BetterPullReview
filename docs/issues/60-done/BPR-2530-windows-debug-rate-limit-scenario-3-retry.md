---
schema: "implement-rfc.card.v1"
id: "BPR-2530"
title: "Windows Debug rate-limit render recovery sees a retry after deadline or window cancellation"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
acceptance: [{"criterion":"Course passes in Windows Debug and Release","outcome":"pass","revision":"001daaa52","evidence":{"kind":"command","command":"ctest --preset windows-dev / windows-qualification-release -R '^application_rate_limit_render_recovery$' -j 1 on JaegAW","detail":"Debug 52.93 s (scenario 3 gate 2137 ms after refusal, headroom 3259 ms; cancellation check responses=1 requests=1 account_reads=0), Release 26.20 s (headroom 4551 ms, auto_retries=0). C:\\bpr-winev\\evidence\\dbgrows\\lasttest-1.log"}}]
---

# BPR-2530: Windows Debug rate-limit render recovery sees a retry after deadline or window cancellation

## Finding

`application_rate_limit_render_recovery` fails consistently in Windows Debug
in scenario 3 at "zero automatic retries after deadline or window
cancellation" (`tests/end_to_end/rate_limit_public_path_tests.cpp`, about
line 229). Release passes.

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

Scenario 3 settles fixed wall times (1250 ms, then 4100 ms) around a primary
reset and a Retry-After. A slow Debug host could shift those against the
fixture's clock, but an automatic retry after a window's cancellation would be
a real lane defect: determine which.

## Acceptance

- Log the responses count, account reads and timing at the failing check.
- If a request survived cancellation or the deadline, fix the read lane.
- If it is the fixed settle times, drive the course from the fixture's reset
  and Retry-After events instead of wall time.
- The course passes in Windows Debug and Release.

## Diagnosis (2026-12-07)

The fixed settle times, not the read lane. No request survives a window's
cancellation; what reached the wire was the course's own explicit Refresh.

- The fixture served `X-RateLimit-Reset` as the whole current second plus 4,
  so the reset fell between 3 and 4 seconds after the refusal. The admission
  gate (`github_read_admission`) holds until that reset (under a second past
  it), measured from when the host observed the refusal.
- Scenario 3 pressed Refresh a fixed 1250 ms after the settings render, the
  account-details raster and the twenty blocked gestures. Release reaches it
  about 1.5 s after the refusal. A Debug host that spends about 2 s on those
  steps reaches it past an early reset, so the gate rightly admits it.
- The check beside that Refresh read `Requests` the instant the action fired,
  before the read lane dispatched anything, so it passed regardless. The
  admitted read then reached the wire during the 4100 ms cancellation wait,
  either as a second refusal (`Responses` + 1) or, once `Mode` was 0, as a
  recorded read (`AccountReadCount` + 1). Either fails "zero automatic retries
  after deadline or window cancellation". The surviving window issued it, not
  the closed sibling.

## Fix

The course now runs on the fixture's own events
(`tests/end_to_end/rate_limit_public_path_tests.cpp`):

- The fixture records the reset it served (`LastResetUnixSeconds`).
- Scenario 3 serves a 6 second reset, then presses Refresh once Retry-After
  has passed (counted from when the course saw the refusal), and requires a
  second's headroom before the served reset. It checks for no new request
  after 250 ms of events and checks that the reset is still ahead.
- Every scenario's cancellation wait runs until both Retry-After and the
  served reset plus one second have passed, instead of 2100 or 4100 ms.
- The course logs the responses, requests, account reads and timing at the
  cancellation check, and the headroom at the reset-gate check.
- The recovery interval check is the effective minimum,
  max(Retry-After, reset - 1 s), rather than a fixed 3 s.

## macOS evidence (dev preset, arm64)

- `ctest --test-dir build/dev -R '^application_rate_limit_render_recovery$'`
  passes. Scenario 3: gate check 1154 ms after the refusal with 4190 ms
  headroom; cancellation check 6542 ms after it with responses=1 requests=1
  account_reads=0.
- Reproduction: the original course with 1800 ms added before its fixed
  1250 ms settle (standing in for slow Debug rendering) fails exactly as
  Windows did, "zero automatic retries after deadline or window
  cancellation", with responses=2 requests=2 account_reads=0. Its diagnostic
  read "Try again in 3 seconds", the truncated reset. The fixed course with
  the same 1800 ms added passes, with 1989 ms headroom.
- clang-format 22 and clang-tidy 22 (`--warnings-as-errors`) on the touched
  files; `scripts/verify_documentation.py --root .` passes.

## Evidence still needed

Windows Debug and Release runs of `application_rate_limit_render_recovery`
on the qualification station. This Mac cannot run them. The card stays In
Progress until both pass there; their `scenario=3` log lines show the
headroom and the counts at the failing check.

## Windows evidence (2026-12-07)

Windows station JaegAW, `windows-dev` tree (Visual Studio 18 2026, MSVC
14.51) built from `001daaa52` (`main` `0604cdd84` plus test-only logging in
two unrelated courses), run in the owner's interactive session through a
scheduled task, one row at a time
(`ctest --preset <preset> -R "^(…|application_rate_limit_render_recovery|…)$" -j 1`):

- Debug (`windows-dev`): Passed, 52.93 s. Scenario 3:
  `gate_check_since_refusal_ms=2137 reset_headroom_ms=3259`;
  `cancellation_check_since_refusal_ms=6598 past_reset_ms=1202 responses=1 requests=1 account_reads=0`.
- Release (`windows-qualification-release`): Passed, 26.20 s. Scenario 3:
  `gate_check_since_refusal_ms=1126 reset_headroom_ms=4551`;
  `cancellation_check_since_refusal_ms=6878 past_reset_ms=1202 responses=1 requests=1 account_reads=0`;
  `auto_retries=0`.

The Debug gate check came about 2.1 s after the refusal, the slow-host case
the diagnosis named, and still had over 3 s before the served reset; no
request reached the wire after cancellation. Logs:
`C:\bpr-winev\evidence\dbgrows\lasttest-1.log` (Debug),
`C:\bpr-winev\evidence\lasttest-before-dbgrows.log` (Release), with the
summaries in `dbgrows\ctest-1.log` and `relrows\ctest-1.log` beside them.
Acceptance is met.
