---
schema: "implement-rfc.card.v1"
id: "BPR-2617"
title: "Recover Feedback between publication steps"
status: "In Progress"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A8"}
---

# Recover Feedback between publication steps

Review A8 at `75e0879dd`.

**Reproduced by round-tripping real response records.** I encoded and decoded three snapshots with zero, one and three completed steps, respectively, and all remaining steps waiting. Each reopened as `running` with zero active steps. Core refused Resume for all three. This exercises saved states directly. I did not force-kill the application during a database write.

## Acceptance

- **AC01** A partial saved response reopens in a resumable state, without automatically sending anything.
