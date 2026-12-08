---
schema: "implement-rfc.card.v1"
id: "BPR-2545"
title: "Verify and close RFC-BPR-0137"
status: "In Progress"
rfcs: ["RFC-BPR-0137"]
depends_on: ["BPR-2544"]
closeout_for: ["RFC-BPR-0137"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2544--BPR-2545--377178b1565a.json","origin":"imported 2026-12-07 from AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0008-closeout-bpr-shared-cpm-source-cache.md","provenance":"AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md","criteria":["AC01","AC02","AC03","AC04"]}
---

# BPR-2545: Verify and close RFC-BPR-0137

Part of [RFC-BPR-0137](../../rfcs/RFC-BPR-0137-shared-per-user-cpm-source-cache.md).
Provenance: `AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0008-closeout-bpr-shared-cpm-source-cache.md`.

RFC base: `249f1dc04a33d15453f876e6d06773749b0ba60f`.

Records direct evidence for every criterion against the closing revision, runs
the documentation gate, and moves the RFC to `Auto-Verified`.

## Closeout checklist

| Criterion | Result |
|---|---|
| **AC01:** Configuring two separate `BetterPullReview` worktrees using the standard preset resolves both to the same per-user `bpr-cpm-cache` directory, creates no `${sourceDir}/build/.cpm-cache` directory, and reuses the cached archives/Qt prefix on the second configure without re-downloading. | Pending |
| **AC02:** Passing an explicit `-DCPM_SOURCE_CACHE=<custom>` or `CPM_SOURCE_CACHE` environment variable overrides the default per-user path, and `BPR_DEPENDENCY_OFFLINE=ON` succeeds against a pre-populated cache without network access. | Pending |
| **AC03:** All `cmake/Bpr*Provider.cmake` providers lock shared cache writes and stage extracted/built files exclusively inside `${CMAKE_BINARY_DIR}`, verified by concurrent configure checks across two fixture/worktree build directories. | Pending |
| **AC04:** All compiled targets and tests remain isolated inside each worktree's own `build/<preset>/` directory with zero shared mutable build state. | Pending |
