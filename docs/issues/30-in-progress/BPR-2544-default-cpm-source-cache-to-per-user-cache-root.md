---
schema: "implement-rfc.card.v1"
id: "BPR-2544"
title: "Default BetterPullReview CPM_SOURCE_CACHE to per-user cache root"
status: "In Progress"
rfcs: ["RFC-BPR-0137"]
depends_on: []
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2544--BPR-2545--377178b1565a.json","origin":"imported 2026-12-07 from AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0007-bpr-shared-cpm-source-cache.md","provenance":"AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md","criteria":["AC01","AC02","AC03","AC04"]}
---

# BPR-2544: Default BetterPullReview `CPM_SOURCE_CACHE` to per-user cache root

Part of [RFC-BPR-0137](../../rfcs/RFC-BPR-0137-shared-per-user-cpm-source-cache.md).
Provenance: `AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0007-bpr-shared-cpm-source-cache.md`.

## Scope and acceptance

Implement [RFC-BPR-0137](../../rfcs/RFC-BPR-0137-shared-per-user-cpm-source-cache.md) AC01–AC04:

- Remove hardcoded `"CPM_SOURCE_CACHE": "${sourceDir}/build/.cpm-cache"` from
  `CMakePresets.json`.
- Resolve `CPM_SOURCE_CACHE` in `cmake/AitoCpm.cmake` using CLI cache variable >
  `ENV{CPM_SOURCE_CACHE}` > platform per-user `bpr-cpm-cache` root (matching
  `cmake/BprCompilerCache.cmake`) > `${CMAKE_BINARY_DIR}/_cpm-cache` fallback.
- Audit all `cmake/Bpr*Provider.cmake` files for lock-guarded downloads/cache
  access and build-dir-only extraction/staging, and fix any provider gaps found
  during the audit.
- Add/extend focused tests for cache resolution precedence and provider audit
  invariants, verify offline mode, concurrent worktree configures, and
  per-worktree build/test isolation, and update build/contributor/sandbox
  documentation.
