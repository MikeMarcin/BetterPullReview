---
schema: "implement-rfc.card.v1"
id: "BPR-2615"
title: "Verify the pull request head on Resume"
status: "In Progress"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A6"}
---

# Verify the pull request head on Resume

Review A6 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow.** In a separate run the local commit stayed unchanged. The Git push succeeded, but the fixture rejected every PR-head observation. The first failure correctly stopped publication. After Resume the recorded call sequence was `observe → reply:T2 → reply:T4`. There was no second observation. The fixture accepted T2 even though zero PR-head checks had succeeded.

## Acceptance

- **AC01** A matching remote branch alone cannot authorize posting. Require the approved head on the pull request.
