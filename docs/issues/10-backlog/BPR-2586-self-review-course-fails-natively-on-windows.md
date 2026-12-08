---
schema: "implement-rfc.card.v1"
id: "BPR-2586"
title: "Self-review course fails natively on Windows"
status: "Backlog"
rfcs: ["RFC-BPR-0115"]
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2586--BPR-2586--e448eabf22c6.json", "origin": "BPR-2580 measurement on the Windows station, 2026-12-08"}
---

# BPR-2586: Self-review course fails natively on Windows

## Finding

`application_local_draft_self_review_desktop_public_path` (BPR-2069) fails
run directly on the Windows station (Release, exit 8) at "FAILED: AC01: a
change run, briefed with the Local comment"; run contained it stops earlier
at "FAILED: fixture git command". Evidence: `C:\bpr-winev\a49\evidence\`
on JaegAW.

## Acceptance

- The cause is found and fixed (product or course).
- The row passes directly and in a full Windows Release suite, and its
  contained observation is pinned in `scripts/verify_test_network_isolation.py`.
