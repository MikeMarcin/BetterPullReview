---
schema: "implement-rfc.card.v1"
id: "BPR-2474"
title: "Read retained selected-file bytes before probing the Git cache"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2473--BPR-2474--48a5b05a99d7.json"}
---

# Read retained selected-file bytes before probing the Git cache

Reopening a selected file currently asks Git for both blobs before looking
at verified bytes retained for the same authority.

## Acceptance

- Reopening a two-sided sparse file served from retained bytes needs zero Git materialization calls and zero remote reads.
- Preserve byte limits, exact path and side grants, revocation and the disk fallback on a miss.
- Exercise the application host and file-opening public paths.
