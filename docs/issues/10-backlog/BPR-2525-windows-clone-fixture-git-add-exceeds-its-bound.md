---
schema: "implement-rfc.card.v1"
id: "BPR-2525"
title: "The 20,000-file clone fixture's git add exceeds its 120 s bound on Windows"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2525: The 20,000-file clone fixture's git add exceeds its 120 s bound on Windows

## Finding

`git_process_contract` fails on Windows in Release and Debug, consistently,
solo reruns included: `run_clone_git`'s 20,000-file `git add` does not finish
inside `waitForFinished(120000)`, so "the clone fixture's Git succeeds"
(`tests/git_contract/git_process_contract_tests.cpp`, about line 4625) fails.
In Debug the whole test then reaches its 430 s CTest timeout.

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Acceptance

- The clone fixture is built within a bound that holds on the Windows station
  (fewer files where the contract allows, a bulk index write such as
  `git update-index --index-info`, or a measured per-platform bound), without
  weakening what the contract checks.
- `git_process_contract` passes in Windows Release and Debug, solo and in the
  suite, and still passes on macOS and Ubuntu.
