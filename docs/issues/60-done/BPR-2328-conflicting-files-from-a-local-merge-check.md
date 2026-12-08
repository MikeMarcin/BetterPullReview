---
schema: "implement-rfc.card.v1"
id: "BPR-2328"
title: "List a conflicting pull request's files from a local merge check when the cache holds both sides"
status: "Done"
rfcs: []
depends_on: ["BPR-2327"]
priority: "P3"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","target":"0.5.0","origin":"BPR-2327's investigation, 2026-11-20","reservation":"docs/issues/_reservations/BPR-2327--BPR-2328--f3b2d54d1f10.json","related_cards":["BPR-2327","BPR-1873"],"acceptance":["AC1","AC2","AC3"]}
---

# BPR-2328: List a conflicting pull request's files from a local merge check when the cache holds both sides

## Why

[[BPR-2327]] gave the Overview a place for the conflicting files
(`overview_context::ConflictingPaths`), but nothing supplies it. GitHub's API
does not report which files conflict. The review's Git cache could: `git
merge-tree --write-tree --name-only --no-messages <base> <head>` names them
without a working tree. It needs the base tip's, the merge base's and the
head's trees and blobs. A complete-closure review may hold them; a sparse
review (`git_revision_residency::sparse_commit_trees`, [[BPR-1873]]) holds no
blobs and cannot answer without a fetch.

## Acceptance

- AC1: for a conflicting pull request whose cache holds both sides, the
  application host runs the merge check once per accepted head and base as a
  cancellable bounded effect, writing no object into the shared cache (a
  private object directory borrowing the cache's), and supplies the paths.
- AC2: a sparse review, missing objects, or a failed or cancelled check
  supplies nothing, and the Overview keeps BPR-2327's "not reported" line. No
  fetch is started for it.
- AC3: fixture courses cover a cache with both sides, a sparse cache and a
  cancelled check.

## Change

- Core: `core::parse_merge_check_output`
  (`src/core/include/bpr/core/merge_conflict_check.hpp`) reads `git
  merge-tree --write-tree --name-only --no-messages -z`: the merged tree's
  name in the repository's object format, then, only for a conflict (exit 1),
  each conflicting path once. Paths are sorted by byte; a repeated, empty,
  absolute or dot-component path, a conflict naming no file, a clean merge
  naming one, or more than 1000 paths (never a partial list) is refused.
- Git adapter: `git_process_port::check_merge` verifies both commits' whole
  history (`fsck --connectivity-only`; a sparse or incomplete cache answers
  `object_unavailable` without merging), then runs the merge with
  `GIT_OBJECT_DIRECTORY` a fresh owner-private directory under
  `<isolation>/merge-checks/` and the cache's `objects` as
  `GIT_ALTERNATE_OBJECT_DIRECTORIES`, and removes the directory whatever the
  outcome. Git before 2.38 is `unsupported_git`. Output is bounded by the
  core's limit; the process lane's timeout and cancellation apply.
  `git_cache_session::check_merge` runs it under the session's operation
  lock and maps missing objects to `object_mismatch`.
- Application: `epoch_application_host::resolve_merge_conflicts` is admitted
  like `resolve_changed_paths` (the accepted review, `Head` its accepted
  head), runs on the review's cache actor at preparation priority, and
  answers once on the decision lane: `conflicted` with the paths, `clean`,
  `unavailable` (no both sides' history), `stale`, `cancelled` or `failure`.
  It never fetches.
- Composition: `publish_overview` asks it once per (base tip
  `PullRequest.BaseOid`, accepted head) while GitHub's assessment is
  `conflicts`, keeps the answer until either moves, and supplies
  `overview_context::ConflictingPaths` only for `conflicted`; anything else
  leaves BPR-2327's not-reported line.
- Limitation: the review's import holds the comparison's merge base and the
  head, not the base tip, so the check answers only when the tip is resident
  too (most often through a linked clone the cache borrows, [[BPR-2290]]).
  Otherwise it is `unavailable` and the Overview says files are not
  reported, as before. Fetching the tip was left out: AC2 forbids a fetch.

## Evidence

Candidate: `9ae2568a3` on the lane, rebased on `main`
`81d744971` (tests run on the same code over `f561690aa`; main's later changes touch no core, host or Git adapter file); one task-owned `build/dev` tree (dev preset, jobserver),
Apple Git 2.50.1.

- AC1, AC3 (cache with both sides), adapter: `git_process_contract` pass
  (282.8 s), with the new `run_merge_check_contract` on SHA-1 and SHA-256
  owned bare repositories built from fixed blobs and trees: a clean merge
  names nothing; a content conflict names `f.txt`; a rename on one side and
  a delete on the other names `r2.txt`; a binary conflict names `b.bin`.
  Every file of the repository is byte-identical before and after the four
  merges, and again around the refused checks, and `<isolation>/merge-checks`
  is empty afterwards. Negative control: with `GIT_OBJECT_DIRECTORY`
  renamed away the course fails at "the repository is byte-identical after
  four merges".
- AC2 (sparse, missing objects, cancelled), adapter: the same course's head
  without its parent answers `object_unavailable` with no merge, a stopped
  token `cancelled`, a cross-format pair `invalid_request`.
  `git_cache_contract` pass (54.7 s): the cache session's `check_merge`
  merges a retained commit, maps a catalog-only commit to `object_mismatch`,
  honors cancellation and refuses a foreign object format.
- AC1-AC3, host: `application_epoch_host` binary pass, with the new
  `merge_conflicts_come_from_a_local_merge_check`: both sides name the paths
  through the one retained session on the base tip and head; a sparse cache
  (`object_mismatch`) is `unavailable`; a cancelled and a failed check
  supply nothing; no call fetches; another head, base equal to head and
  another snapshot are refused before admission; a check the host stops
  runs no merge and supplies nothing. Negative control: mapping
  `object_mismatch` to `failure` fails at "a sparse cache ... supplies
  nothing".
- Core: `core_merge_conflict_check` pass (clean, sorted conflict, newline in
  a name, every refusal, exactly 1000 paths and one past).
- Composition: `window_read_state.cpp` and `window_workbench.cpp` objects
  compile; the production app manifest pin is resealed and the composition
  contract's source checks pass up to launching the application (the app was
  not linked: disk). `application_review_round_trip_composition_contract`
  itself was not run.
- `architecture_boundaries`, `architecture_boundary_contract` pass;
  clang-format 22 clean on every touched C++ file; clang-tidy clean on the touched core, host, adapter, composition and
  test sources; `verify_test_waits.py`
  TEST_WAITS_OK; documentation gate DOCUMENTATION_OK.
- Not done: no live GitHub course (nothing here reads or writes GitHub), no
  attended look (no new presentation: BPR-2327's file rows show the paths).
