---
schema: "implement-rfc.card.v1"
id: "BPR-2593"
title: "Opening a worktree reads and hashes every file, twice"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"BPR-2592 implementer report, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2592--BPR-2593--a8e8d313b6fc.json","related_cards":["BPR-2592"]}
acceptance: [{"criterion":"Opening a found worktree on a large repository does not read every unchanged file, and does not scan twice","outcome":"pass","revision":"b20825947","evidence":{"kind":"command","detail":"ctest --preset dev: core_review_cycle_manifest, local_draft (index-vouches:pass), author_worktree (adopted-draft-opens-once:pass), architecture_boundaries, architecture_boundary_contract, test_waits_contract pass; a mutation trusting every entry fails core_review_cycle_manifest and local_draft. bench_local_draft_open (Debug, macOS arm64, one file edited): 5,000 files of 8 KiB, before 2 scans reading 10,000 files (81.9 MB) in 2954 ms, after 1 scan reading 1 file (7 B) in 228 ms; 20,000 files of 16 KiB, before 40,000 files (655 MB) in 36.2 s, after 1 file in 0.56 s."}}]
---

# BPR-2593: Opening a worktree reads and hashes every file, twice

`scan_working_tree` in `src/application/src/local_draft_discovery.cpp` reads
and hashes every working-tree file, up to 2 GiB, once when the worktree is
first used and again when its draft opens. Skipping unchanged files means
trusting Git's index stat data, which needs a design decision.

## Owner decision, 2026-12-09

Accepted in attended session `e64a709fb9ded6f26b7834b09b1452bb`: trust Git's
index stat data to skip reading files it reports unchanged.

## Resolution

- b20825947: the index is still read as data through the read-only workspace
  port, never by running Git (a `git status` would run the repository's
  fsmonitor hook and clean filters and refresh its index, which the local
  draft reader never does). `parse_git_index` keeps each entry's stat, and
  the core's `git_index_vouches` decides: a merged, non-sparse,
  non-intent-to-add, non-submodule entry whose mode, times, inode, owner and
  size equal what the port observes (Git for Windows' creation time as
  `ctime`, no inode or owner), with a nonzero recorded size and modified
  before the second the index file was written. A tracked file whose entry is
  HEAD's blob and vouches is not read; a split index trusts nothing.
  Accepting a found worktree hands what it read to the draft's open, which
  takes it when it is of the draft's worktree and target, so it is scanned
  once.

## Evidence

- `local_draft` (`index-vouches:pass`): a clean 303-file worktree opens
  reading none of its files; an edit, a same-size replacement with its
  modification time put back, a racy entry and a staged edit are each read
  (exactly those four), and the listed edits equal those a source blind to
  Git's stat lists by reading every file.
- `author_worktree` (`adopted-draft-opens-once:pass`): the adopted draft
  opens with no workspace open, listing or read, and shows exactly what a
  fresh read shows; a plain resume and one handed a read for another target
  both read the worktree.
- `core_review_cycle_manifest`: the stat words in Git's order, and each
  refusal of `git_index_vouches`.
- Negative control: `git_index_vouches` patched to return true fails
  `core_review_cycle_manifest` and `local_draft`.
- `bench_local_draft_open` (Debug build, macOS arm64, offscreen; "before" is
  the same scan with Git's stat hidden, run twice as accept and open did):

  | Worktree | Before | After |
  |---|---|---|
  | 5,000 files of 8 KiB | 2 scans, 10,000 files, 81.9 MB, 2954 ms | 1 scan, 1 file, 7 B, 228 ms |
  | 20,000 files of 16 KiB | 2 scans, 40,000 files, 655 MB, 36.2 s | 1 scan, 1 file, 7 B, 0.56 s |

- Windows: the Git-for-Windows stat mapping was neither compiled nor run on
  this Mac; the Windows build and `local_draft` row check it. A mismatch
  there only means a file is read, as before.
