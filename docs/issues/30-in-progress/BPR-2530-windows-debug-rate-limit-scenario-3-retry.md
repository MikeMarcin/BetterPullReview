---
schema: "implement-rfc.card.v1"
id: "BPR-2530"
title: "Windows Debug rate-limit render recovery sees a retry after deadline or window cancellation"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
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
