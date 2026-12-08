---
schema: "implement-rfc.card.v1"
id: "BPR-2545"
title: "Verify and close RFC-BPR-0137"
status: "Done"
rfcs: ["RFC-BPR-0137"]
depends_on: ["BPR-2544"]
closeout_for: ["RFC-BPR-0137"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2544--BPR-2545--377178b1565a.json","origin":"imported 2026-12-07 from AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0008-closeout-bpr-shared-cpm-source-cache.md","provenance":"AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md","criteria":["AC01","AC02","AC03","AC04"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"CMakePresets.json omits CPM_SOURCE_CACHE; concurrent two-worktree core-only and app-release configures resolved to shared temp HOME/Library/Caches/bpr-cpm-cache, created no build/.cpm-cache, and reused cached archives and Qt 6.12.1 offline."}},{"criterion":"AC02","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"cpm_cache_contract (script mode + CTest) and live worktree configures verified CLI -DCPM_SOURCE_CACHE > ENV{CPM_SOURCE_CACHE} > platform per-user default > CMAKE_BINARY_DIR/_cpm-cache, BPR_DEPENDENCY_OFFLINE=ON pass, and empty offline fail-closed."}},{"criterion":"AC03","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"All 20 cmake/Bpr*Provider.cmake files + AitoCpm.cmake audited; fixed BprReleaseArchiveProvider.cmake to add fail-closed file(LOCK) and stage into CMAKE_BINARY_DIR/_bpr/libarchive-source; dependency_modernization_contract and live concurrent worktree configures passed."}},{"criterion":"AC04","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"Isolated BetterPullReview_BINARY_DIR and build.ninja across two worktrees with zero non-lock mutations across 22,820 shared cache entries; architecture_boundaries (0), core_dependency_boundary (0), package_runtime_tests (36 OK), release_build_tests (20 OK), test_network_isolation_manifest, and DOCUMENTATION_OK passed."}}]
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
| **AC01:** Configuring two separate `BetterPullReview` worktrees using the standard preset resolves both to the same per-user `bpr-cpm-cache` directory, creates no `${sourceDir}/build/.cpm-cache` directory, and reuses the cached archives/Qt prefix on the second configure without re-downloading. | Met at `2df063acf`: `CMakePresets.json` no longer sets `CPM_SOURCE_CACHE` (`test_presets_do_not_hardcode_repo_local_cpm_cache`), and live concurrent two-worktree `core-only` and `app-release` configures with `BPR_DEPENDENCY_OFFLINE=ON` against a temp `HOME/Library/Caches/bpr-cpm-cache` both resolved to that shared directory, created no `build/.cpm-cache`, and reused all cached archives and Qt 6.12.1 offline without network access. |
| **AC02:** Passing an explicit `-DCPM_SOURCE_CACHE=<custom>` or `CPM_SOURCE_CACHE` environment variable overrides the default per-user path, and `BPR_DEPENDENCY_OFFLINE=ON` succeeds against a pre-populated cache without network access. | Met at `2df063acf`: `cpm_cache_contract` (`tests/cmake/cpm_cache_tests.cmake`, script mode and sandboxed CTest) verified `-DCPM_SOURCE_CACHE` > `$ENV{CPM_SOURCE_CACHE}` > macOS/Windows/Linux per-user default > `${CMAKE_BINARY_DIR}/_cpm-cache`; live worktree configures verified `-DCPM_SOURCE_CACHE` beat `ENV{CPM_SOURCE_CACHE}`, `ENV` beat default, `BPR_DEPENDENCY_OFFLINE=ON` passed against pre-populated caches, and an empty offline cache failed closed. |
| **AC03:** All `cmake/Bpr*Provider.cmake` providers lock shared cache writes and stage extracted/built files exclusively inside `${CMAKE_BINARY_DIR}`, verified by concurrent configure checks across two fixture/worktree build directories. | Met at `2df063acf`: all 20 `cmake/Bpr*Provider.cmake` files plus `cmake/AitoCpm.cmake` audited; fixed the single gap in `cmake/BprReleaseArchiveProvider.cmake` (added fail-closed `file(LOCK "${libarchive_lock}" ...)` and staged into `${CMAKE_BINARY_DIR}/_bpr/libarchive-source`); enforced by `test_every_provider_locks_shared_cache_and_stages_in_binary_dir` in `dependency_modernization_contract` (passed under macOS `sandbox-exec`) and verified by live concurrent two-worktree `core-only` and `app-release` configures creating `bprlibarchive-3.8.9.lock` and per-worktree `_bpr/libarchive-source`. |
| **AC04:** All compiled targets and tests remain isolated inside each worktree's own `build/<preset>/` directory with zero shared mutable build state. | Met at `2df063acf`: live two-worktree check verified distinct `BetterPullReview_BINARY_DIR` and `build.ninja` files with zero cross-worktree paths and zero non-lock mutations across all 22,820 shared cache entries; `architecture_boundaries` (0 violations), `core_dependency_boundary` (0 violations), `package_runtime_tests.py` (36 OK, 2 platform-skipped), `release_build_tests.py` (20 OK), `compiler_cache_contract`, `cpm_cache_contract`, `dependency_modernization_contract`, and `test_network_isolation_manifest` passed. |

All four criteria are met at `2df063acf` (`BPR-2544`, Done at `fd5ae34be`). `docs/development/build-and-test.md` and `docs/development/build-and-test-reference.md` document the shared per-user `bpr-cpm-cache` default, override precedence, and sandbox allowlist / `BPR_DEPENDENCY_OFFLINE=ON` usage; `verify_documentation.py --root .` reports `DOCUMENTATION_OK`, and `RFC-BPR-0137` is `Auto-Verified`.
