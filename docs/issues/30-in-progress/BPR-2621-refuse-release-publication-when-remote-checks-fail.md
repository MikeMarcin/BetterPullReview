---
schema: "implement-rfc.card.v1"
id: "BPR-2621"
title: "Refuse release publication when remote checks fail"
status: "In Progress"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T1"}
---

# Refuse release publication when remote checks fail

Review T1 at `75e0879dd`.

**Reproduced with shell stubs.** I ran the collision checks and dry-run branch in isolation after the repository identity guard. The Git stub returned 128 with no standard output for the remote tag lookup. The GitHub CLI stub returned 1 for the release lookup. The script printed `Release preflight passed` and exited successfully. This was a local test. It did not create a tag, push or create a release.

## Acceptance

- **AC01** A remote lookup error stops preflight before writes. A confirmed absent version passes and a collision is refused.
