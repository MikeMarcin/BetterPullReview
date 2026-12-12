---
schema: "implement-rfc.card.v1"
id: "BPR-2616"
title: "Stop publication on a new reviewer comment"
status: "Done"
rfcs: ["RFC-BPR-0145"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A7"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dfb5f2c4997132f36d2497f4e218f45125e9007d","evidence":{"kind":"command","detail":"macOS dev CTest passed core_feedback_response and application_feedback_response_desktop_public_path. The desktop course passed again with jitter seed 2614 and 125% font stretch. A new reviewer comment arrived while the PR observation was held. Dispatch stopped with all drafts unsent. application_feedback_response_across_windows_public_path verifies an unchanged conversation."}}]
---

# Stop publication on a new reviewer comment

Review A7 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow.** Hold the successful head observation while the app is publishing. Append a reviewer comment to T2 and update both the feedback source and reply context. The app’s displayed T2 item now named `new-reviewer-post` as its latest comment. Release the observation. The fixture received the original T2 reply once, without a new press.

## Acceptance

- **AC01** Recheck the conversation at dispatch. Preserve unsent work for a new decision if the reviewer has commented.
