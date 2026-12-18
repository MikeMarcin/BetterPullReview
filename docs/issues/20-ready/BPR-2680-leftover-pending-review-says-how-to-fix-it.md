---
schema: "implement-rfc.card.v1"
id: "BPR-2680"
title: "A leftover pending review says how to fix it, and the app can discard or submit it"
status: "Ready"
rfcs: []
depends_on: ["BPR-2676"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json"}
---

# BPR-2680: A leftover pending review says how to fix it, and the app can discard or submit it

The BPR-2676 banner "You have an unsent review on this pull request" was rejected: it names the problem but not how to fix it. Tell the owner what to do, and let them discard or submit the leftover pending review from inside the app (with confirmation for discard), then continue the publish.
