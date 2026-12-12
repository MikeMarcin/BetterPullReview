---
schema: "implement-rfc.card.v1"
id: "BPR-2611"
title: "Reject stale Stage Change and Unstage Change actions"
status: "In Progress"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A2"}
---

# Reject stale Stage Change and Unstage Change actions

Review A2 at `75e0879dd`.

**Reproduced with the real Git adapter.** Keep the Stage Change action for a hunk adding `return value;`. Edit the file on disk to `return unseen;` at the same line, then invoke the original action. `git diff --cached -U0` showed `+return unseen;`.

## Acceptance

- **AC01** Changing bytes on either side of a displayed hunk invalidates that action even when all line offsets match.
