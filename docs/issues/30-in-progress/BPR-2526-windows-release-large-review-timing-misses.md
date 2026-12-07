---
schema: "implement-rfc.card.v1"
id: "BPR-2526"
title: "Windows Release large-review launch and history courses miss their timing targets"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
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
