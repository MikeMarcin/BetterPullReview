---
schema: "implement-rfc.card.v1"
id: "BPR-2527"
title: "Windows Debug watchdog timeouts cut off window-scale, line-draft and setup-destination courses"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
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
