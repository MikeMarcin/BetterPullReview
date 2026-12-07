---
schema: "implement-rfc.card.v1"
id: "BPR-2531"
title: "Windows Debug splits the insights course's 250 ms main-thread block into two stalls"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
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
