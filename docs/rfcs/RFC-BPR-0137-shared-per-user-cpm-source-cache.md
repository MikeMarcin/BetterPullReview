---
id: "RFC-BPR-0137"
title: "Shared per-user CPM_SOURCE_CACHE across BetterPullReview worktrees"
status: "Auto-Verified"
depends_on: ["RFC-BPR-0001"]
metadata: {"origin":"owner, 2026-12-07: settled D5 in AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/DECISIONS.md (\"Implement both but 0003 needs to become a proper BetterPullReview RFC through its issue tracker.\")","provenance":"AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md","inspected_revision":"cefcdf1bf","baseline":"249f1dc04a33d15453f876e6d06773749b0ba60f","open_questions":0,"imported":"2026-12-07; cards BPR-2544 and BPR-2545"}
---

# Shared per-user `CPM_SOURCE_CACHE` across `BetterPullReview` worktrees

Imported 2026-12-07 from `AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md`
(cross-repository companion to the `AgentSkills` `disk-hygiene` pack, settled decision D5 in `AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/DECISIONS.md`).
Cards: [[BPR-2544]], closeout [[BPR-2545]].

Observations below were read at `cefcdf1bf` unless a line says otherwise.

## Problem and grounded current behavior

During the 2026-12-07 disk audit, every `BetterPullReview` Git worktree held its own
**1.88 GiB** `build/.cpm-cache/` directory (primarily `bprqt/6.12.1` at ~1.72 GiB
plus pinned source archives). Across 10+ concurrent or recent worktrees and release
checkouts, this duplicates ~20+ GiB of identical immutable downloads and adds a
multi-gigabyte Qt download penalty to every new worktree configure.

Inspecting `BetterPullReview`'s CMake providers shows the cache is already engineered
for safe cross-worktree sharing without weakening build or test isolation:

- **Version-keyed and hash-verified:** providers such as
  `cmake/BprGlazeProvider.cmake` (lines 11–25) and `cmake/BprQtProvider.cmake`
  (lines 270–299) key archives and prefixes by pinned version/revision and verify
  exact SHA-256 digests and sizes (or prefix layout).
- **Concurrent-safe locking:** `cmake/AitoCpm.cmake` (lines 43–48),
  `cmake/BprQtProvider.cmake` (lines 275–280), `cmake/BprGlazeProvider.cmake`
  (line 13), `cmake/BprSQLiteProvider.cmake` (line 131), and
  `cmake/BprSyntaxHighlightingProvider.cmake` (line 230) guard acquisition with
  `file(LOCK ...)`. All `cmake/Bpr*Provider.cmake` providers are audited during
  implementation so any remaining unlocked or unstaged cache consumer (such as
  `cmake/BprReleaseArchiveProvider.cmake`) is brought up to the same guarantee.
- **Immutable inputs only:** archive providers explicitly re-extract verified
  archives into each worktree's own `${CMAKE_BINARY_DIR}/_bpr/...`
  (`cmake/BprGlazeProvider.cmake`, lines 26–30), keeping all editable/extracted
  sources and build/test outputs isolated per worktree.

The only reason every worktree duplicates `.cpm-cache` is `CMakePresets.json`
line 17 hardcoding:

```json
"CPM_SOURCE_CACHE": "${sourceDir}/build/.cpm-cache"
```

Meanwhile, `cmake/BprCompilerCache.cmake` (lines 91–105) already implements the
exact cross-platform per-user cache root pattern for `bpr-compiler-cache`
(`~/Library/Caches/bpr-compiler-cache` on macOS, `%LOCALAPPDATA%/bpr-compiler-cache`
on Windows, `$XDG_CACHE_HOME/bpr-compiler-cache` or `~/.cache/bpr-compiler-cache`
on Linux).

## Proposed behavior and boundaries

### Default per-user `CPM_SOURCE_CACHE` location

Align `CPM_SOURCE_CACHE` with `BprCompilerCache.cmake`'s per-user cache root
convention:

- Remove the hardcoded `"CPM_SOURCE_CACHE": "${sourceDir}/build/.cpm-cache"` entry
  from `_common` in `CMakePresets.json`.
- In `cmake/AitoCpm.cmake`, resolve `CPM_SOURCE_CACHE` in precedence order:
  1. Explicit CMake cache variable `-DCPM_SOURCE_CACHE=...` (preserves CI,
     offline fixtures, and user overrides),
  2. Non-empty environment variable `$ENV{CPM_SOURCE_CACHE}`,
  3. Platform per-user cache root (matching `bpr_compiler_cache_default_directory`):
     - macOS: `$ENV{HOME}/Library/Caches/bpr-cpm-cache`
     - Windows: `%LOCALAPPDATA%/bpr-cpm-cache`
     - Linux/other: `$ENV{XDG_CACHE_HOME}/bpr-cpm-cache` or `$ENV{HOME}/.cache/bpr-cpm-cache`
     - Last-resort fallback if no user cache env var is set: `${CMAKE_BINARY_DIR}/_cpm-cache`.

### Isolation and concurrency guarantees

- Every provider continues extracting archives into `${CMAKE_BINARY_DIR}/_bpr/...`
  and writing all compiled/test artifacts into each worktree's own `build/<preset>/`.
- Audit every `cmake/Bpr*Provider.cmake` file during implementation to confirm every
  archive/prefix download writes atomically or verifies digests under a `file(LOCK ...)`
  guard and never mutates shared extracted trees in place.
- `BPR_DEPENDENCY_OFFLINE=ON` continues to work unchanged against the resolved
  `CPM_SOURCE_CACHE` (whether shared per-user or explicitly overridden).
- Build/test directories (`build/dev/tests/`, etc.) remain strictly per-worktree and
  out of scope for sharing.

### Sandbox and developer guidance

Document in `BetterPullReview`'s build/contributor docs that sandboxed agent runs
hitting a cache miss need write access to the shared `bpr-cpm-cache` directory
(matching `bpr-compiler-cache`), or can read a pre-warmed shared cache with
`BPR_DEPENDENCY_OFFLINE=ON` or override `-DCPM_SOURCE_CACHE=...` per invocation.

### Settled design decisions

- **D5 (cross-repo adoption & sandbox policy — settled 2026-12-07):** Import and
  implement this RFC inside `BetterPullReview` through `BetterPullReview`'s own RFC
  and issue tracker, switching `CMakePresets.json` default to per-user
  `bpr-cpm-cache` with sandbox allowlist / `BPR_DEPENDENCY_OFFLINE=ON` guidance.

## Acceptance criteria

- **AC01:** Configuring two separate `BetterPullReview` worktrees using the standard
  preset resolves both to the same per-user `bpr-cpm-cache` directory, creates no
  `${sourceDir}/build/.cpm-cache` directory, and reuses the cached archives/Qt
  prefix on the second configure without re-downloading.
- **AC02:** Passing an explicit `-DCPM_SOURCE_CACHE=<custom>` or `CPM_SOURCE_CACHE`
  environment variable overrides the default per-user path, and
  `BPR_DEPENDENCY_OFFLINE=ON` succeeds against a pre-populated cache without network
  access.
- **AC03:** All `cmake/Bpr*Provider.cmake` providers lock shared cache writes and
  stage extracted/built files exclusively inside `${CMAKE_BINARY_DIR}`, verified by
  concurrent configure checks across two fixture/worktree build directories.
- **AC04:** All compiled targets and tests remain isolated inside each worktree's
  own `build/<preset>/` directory with zero shared mutable build state.
