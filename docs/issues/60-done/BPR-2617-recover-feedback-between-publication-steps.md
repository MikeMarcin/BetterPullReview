---
schema: "implement-rfc.card.v1"
id: "BPR-2617"
title: "Recover Feedback between publication steps"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A8"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dfb5f2c4997132f36d2497f4e218f45125e9007d","evidence":{"kind":"command","detail":"macOS dev CTest passed core_feedback_response and application_feedback_response_desktop_public_path. The desktop course passed again with jitter seed 2614 and 125% font stretch. Every incomplete prefix reopens stopped and resumes from the next step. A held save delays the first effect and a refused save starts nothing. A held observation has its running step saved alongside the completed push."}}]
---

# Recover Feedback between publication steps

Review A8 at `75e0879dd`.

**Reproduced by round-tripping real response records.** I encoded and decoded three snapshots with zero, one and three completed steps, respectively, and all remaining steps waiting. Each reopened as `running` with zero active steps. Core refused Resume for all three. This exercises saved states directly. I did not force-kill the application during a database write.

## Acceptance

- **AC01** A partial saved response reopens in a resumable state, without automatically sending anything.
