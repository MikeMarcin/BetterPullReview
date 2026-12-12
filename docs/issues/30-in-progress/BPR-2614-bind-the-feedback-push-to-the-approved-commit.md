---
schema: "implement-rfc.card.v1"
id: "BPR-2614"
title: "Bind the Feedback push to the approved commit"
status: "In Progress"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A5"}
---

# Bind the Feedback push to the approved commit

Review A5 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow with real Git.** Let Push and post replies make its commit, then refuse the push by advancing the temporary bare remote. Put the remote back at its original tip. Make an unrelated commit adding `extra.txt` to the local branch from outside the app. Press Resume. The remote advanced to the extra commit, while the response record still identified the earlier approved commit. The change reached the bare remote before the PR observation ran.

## Acceptance

- **AC01** An extra commit made after approval cannot reach the remote through Resume. An unchanged attempt can still succeed.
