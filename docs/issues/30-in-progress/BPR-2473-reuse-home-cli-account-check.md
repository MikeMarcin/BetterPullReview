---
schema: "implement-rfc.card.v1"
id: "BPR-2473"
title: "Reuse the verified GitHub CLI account within a Home read"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2473--BPR-2474--48a5b05a99d7.json"}
---

# Reuse the verified GitHub CLI account within a Home read

Each Home discovery operation already verifies its named credential. Reuse
that result on its own read pages and count the account lookups alongside
the searches and other data requests.

## Acceptance

- Home reads using a fixed, verified credential avoid duplicate account requests.
- Account changes, cancellation and transports without an immutable verified credential keep their existing checks.
- Exercise stored rows, discovery searches and foreground PR opening during a refresh.
