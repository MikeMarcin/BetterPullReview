---
schema: "implement-rfc.card.v1"
id: "BPR-2611"
title: "Reject stale Stage Change and Unstage Change actions"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A2"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"7b114f023ab6880eec928a5477b8903e2349d575","evidence":{"kind":"command","detail":"macOS dev CTest passed core_local_changes and local_changes. A same-offset replacement refuses both directions. A real Git worktree edited after preview keeps unseen bytes out of the index, and restoring the reviewed material allows staging."}}]
---

# Reject stale Stage Change and Unstage Change actions

Review A2 at `75e0879dd`.

**Reproduced with the real Git adapter.** Keep the Stage Change action for a hunk adding `return value;`. Edit the file on disk to `return unseen;` at the same line, then invoke the original action. `git diff --cached -U0` showed `+return unseen;`.

## Acceptance

- **AC01** Changing bytes on either side of a displayed hunk invalidates that action even when all line offsets match.
