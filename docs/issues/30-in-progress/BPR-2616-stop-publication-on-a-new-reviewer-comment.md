---
schema: "implement-rfc.card.v1"
id: "BPR-2616"
title: "Stop publication on a new reviewer comment"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A7"}
---

# Stop publication on a new reviewer comment

Review A7 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow.** Hold the successful head observation while the app is publishing. Append a reviewer comment to T2 and update both the feedback source and reply context. The app’s displayed T2 item now named `new-reviewer-post` as its latest comment. Release the observation. The fixture received the original T2 reply once, without a new press.

## Acceptance

- **AC01** Recheck the conversation at dispatch. Preserve unsent work for a new decision if the reviewer has commented.
