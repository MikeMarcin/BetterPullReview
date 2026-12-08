---
schema: "implement-rfc.card.v1"
id: "BPR-2544"
title: "Default BetterPullReview CPM_SOURCE_CACHE to per-user cache root"
status: "Done"
rfcs: ["RFC-BPR-0137"]
depends_on: []
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2544--BPR-2545--377178b1565a.json","origin":"imported 2026-12-07 from AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/issues/DRAFT-0007-bpr-shared-cpm-source-cache.md","provenance":"AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md","criteria":["AC01","AC02","AC03","AC04"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"Removed CPM_SOURCE_CACHE from CMakePresets.json and implemented per-user bpr-cpm-cache default in cmake/AitoCpm.cmake; live concurrent two-worktree core-only and app-release configures both resolved to temp HOME/Library/Caches/bpr-cpm-cache, created no build/.cpm-cache, and reused cached archives and Qt 6.12.1 offline without network."}},{"criterion":"AC02","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"cpm_cache_contract (script mode + CTest) verified CLI > ENV > macOS/Windows/Linux default > CMAKE_BINARY_DIR/_cpm-cache precedence; live worktree configures verified -DCPM_SOURCE_CACHE beat ENV{CPM_SOURCE_CACHE}, ENV beat default, BPR_DEPENDENCY_OFFLINE=ON succeeded against pre-populated cache, and empty offline cache failed closed."}},{"criterion":"AC03","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"Audited all 20 cmake/Bpr*Provider.cmake files + AitoCpm.cmake; fixed BprReleaseArchiveProvider.cmake to add fail-closed file(LOCK) and stage into CMAKE_BINARY_DIR/_bpr/libarchive-source; dependency_modernization_contract (including new provider audit + preset tests) and concurrent two-worktree core-only & app-release configures passed."}},{"criterion":"AC04","outcome":"pass","revision":"2df063acf","evidence":{"kind":"command","detail":"Verified isolated BetterPullReview_BINARY_DIR and build.ninja across two worktrees with zero cross-worktree paths and zero non-lock mutations across 22,820 shared cache entries; architecture_boundaries (0 violations), core_dependency_boundary (0 violations), package_runtime_tests (36 OK), release_build_tests (20 OK), test_network_isolation_manifest passed."}}]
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

## Verification and provider audit

Implemented in commit `2df063acfa83796f19ae5e98ef20eb99be39408b` (`2df063acf`):

- Removed `"CPM_SOURCE_CACHE": "${sourceDir}/build/.cpm-cache"` from `_common` in `CMakePresets.json`.
- Added `bpr_cpm_cache_default_directory` and `bpr_resolve_cpm_source_cache` in `cmake/AitoCpm.cmake` implementing CLI `-DCPM_SOURCE_CACHE` > `$ENV{CPM_SOURCE_CACHE}` > platform per-user `bpr-cpm-cache` (`~/Library/Caches/bpr-cpm-cache` on macOS, `%LOCALAPPDATA%/bpr-cpm-cache` on Windows, `$XDG_CACHE_HOME/bpr-cpm-cache` or `~/.cache/bpr-cpm-cache` on Linux) > `${CMAKE_BINARY_DIR}/_cpm-cache` fallback, plus a fallback resolution guard in `cmake/BprQtProvider.cmake`.
- Audited all 20 `cmake/Bpr*Provider.cmake` files plus `cmake/AitoCpm.cmake`: 19 providers already guarded shared cache writes with `file(LOCK ...)` (or `bpr_fetch_verified_archive`) and staged extracted/built files under `${CMAKE_BINARY_DIR}`. Found and fixed one gap in `cmake/BprReleaseArchiveProvider.cmake`: added fail-closed `file(LOCK "${libarchive_lock}" GUARD FUNCTION TIMEOUT 300 RESULT_VARIABLE lock_result)` around LibArchive acquisition and staged a clean copy into `${CMAKE_BINARY_DIR}/_bpr/libarchive-source` so `add_subdirectory` never reads/mutates inside `CPM_SOURCE_CACHE`.
- Added `tests/cmake/cpm_cache_tests.cmake` (`cpm_cache_contract` CTest row in `tests/CMakeLists.txt`) and two tests in `tests/scripts/dependency_modernization_tests.py` (`test_presets_do_not_hardcode_repo_local_cpm_cache` and `test_every_provider_locks_shared_cache_and_stages_in_binary_dir`); updated `tests/scripts/release_build_tests.py` fallback and build/sandbox documentation in `docs/development/build-and-test.md` and `docs/development/build-and-test-reference.md`.
- Verified at `2df063acf`:
  - `cmake -DBPR_SOURCE_DIR="$PWD" -P tests/cmake/cpm_cache_tests.cmake` (`CPM_CACHE_CONTRACT_OK`) and `compiler_cache_tests.cmake` (`COMPILER_CACHE_CONTRACT_OK`).
  - `python3 scripts/verify_architecture_boundaries.py --root . --gate core` (0 violations) and `--gate architecture` (0 violations).
  - `python3 tests/scripts/package_runtime_tests.py` (36 tests, OK, 2 platform-skipped) and `python3 tests/scripts/release_build_tests.py` (20 tests, OK).
  - Live two-worktree verification in a disposable temp dir (seeded via APFS `cp -c -R` clone into a temp `HOME/Library/Caches/bpr-cpm-cache`, zero network, temp worktrees removed and pruned): concurrent `core-only` and `app-release` configures both resolved to the shared per-user `bpr-cpm-cache`, created no `build/.cpm-cache`, shared Qt 6.12.1, created `bprlibarchive-3.8.9.lock` and staged `_bpr/libarchive-source` under each build tree, passed `ctest` (`compiler_cache_contract`, `cpm_cache_contract`, `dependency_modernization_contract`, `test_network_isolation_manifest`: 4/4 passed under macOS `sandbox-exec`), verified CLI > ENV > default override precedence and fail-closed offline refusal, and confirmed isolated `BetterPullReview_BINARY_DIR` / `build.ninja` with zero non-lock mutations across 22,820 shared cache entries.
