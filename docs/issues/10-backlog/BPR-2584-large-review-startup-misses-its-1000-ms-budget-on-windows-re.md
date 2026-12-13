---
schema: "implement-rfc.card.v1"
id: "BPR-2584"
title: "Large review startup misses its 1000 ms budget on Windows Release"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json","origin":"full Windows suites on 2026-12-08, recorded on BPR-2525","milestone_plan":{"id":"bpr-2526-windows-large-review-startup","path":"docs/rfcs/plans/bpr-2526-windows-large-review-startup/milestone-plan.json"}}
---

# BPR-2584: Large review startup misses its 1000 ms budget on Windows Release

## Finding

`application_large_review_launch` and `_responsiveness` measured `composition_startup_render` 1150.5 and 1022.6 ms (`main_to_home_render` 1165.8 and 1038.0 ms) against 1000 ms in a full Windows Release suite; it also failed in build 151. Related to the startup regression on BPR-2526.

## Acceptance

- Diagnosed together with BPR-2526's bisect; the startup render meets its budget on Windows Release, or the owner decides the budget.
