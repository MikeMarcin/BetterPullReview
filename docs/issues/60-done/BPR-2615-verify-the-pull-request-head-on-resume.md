---
schema: "implement-rfc.card.v1"
id: "BPR-2615"
title: "Verify the pull request head on Resume"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A6"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dfb5f2c4997132f36d2497f4e218f45125e9007d","evidence":{"kind":"command","detail":"macOS dev CTest passed core_feedback_response and application_feedback_response_desktop_public_path. The desktop course passed again with jitter seed 2614 and 125% font stretch. Two refused PR observations with the remote already at the approved commit produced no replies. The confirmed head unblocked the remaining work."}}]
---

# Verify the pull request head on Resume

Review A6 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow.** In a separate run the local commit stayed unchanged. The Git push succeeded, but the fixture rejected every PR-head observation. The first failure correctly stopped publication. After Resume the recorded call sequence was `observe → reply:T2 → reply:T4`. There was no second observation. The fixture accepted T2 even though zero PR-head checks had succeeded.

## Acceptance

- **AC01** A matching remote branch alone cannot authorize posting. Require the approved head on the pull request.
