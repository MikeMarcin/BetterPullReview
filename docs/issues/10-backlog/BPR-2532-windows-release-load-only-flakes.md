---
schema: "implement-rfc.card.v1"
id: "BPR-2532"
title: "Three Windows Release courses fail only under suite load"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2532: Three Windows Release courses fail only under suite load

## Finding

In the build 151 Windows Release suite these failed once each and passed
3/3 in solo serial reruns:

- `application_private_review_native`
- `application_agent_suggestion_range_public_path`
- `application_drafted_tour_publication_github-com`

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Acceptance

- Read each failing message in the Release qualification log and record it
  here.
- For each, find the unchecked wait, fixed settle or shared resource that
  load exposes (compare [[BPR-2350]]'s unchecked lookup) and fix it.
- Each passes in two consecutive full Windows Release suites.
