---
schema: "implement-rfc.card.v1"
id: "BPR-2478"
title: "Use the PR metadata already read for authored Home reviewers"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2477--BPR-2478--8aa23dcdd92d.json"}
---

# Use the PR metadata already read for authored Home reviewers

## Acceptance

- A new authored Home row with complete, matching PR metadata needs no dedicated reviewer request and keeps its reviewer count.
- Preserve direct-request discovery, bounds, unavailable summaries and the complete roster fallback when embedded data is unusable.
- Verify data equality and request counts through the Home discovery path.
