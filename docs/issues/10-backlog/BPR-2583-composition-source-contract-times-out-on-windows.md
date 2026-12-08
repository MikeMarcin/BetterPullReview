---
schema: "implement-rfc.card.v1"
id: "BPR-2583"
title: "Composition source contract times out on Windows"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2583: Composition source contract times out on Windows

## Finding

`application_composition_source_contract` timed out at 180 s in one full Windows Release suite.

## Acceptance

- Measured solo and in the suite on Windows; the time limit is raised with the measurement recorded, or the work is reduced, and two full Windows suites pass.
