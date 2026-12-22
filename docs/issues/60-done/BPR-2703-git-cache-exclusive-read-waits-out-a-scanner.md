---
schema: "implement-rfc.card.v1"
id: "BPR-2703"
title: "Windows: git_cache_contract's tombstoned delete retry fails when a scanner holds a just-written cache file"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 builds 190 and 192, Windows Debug risk stage: git_cache_contract failed 'same tombstoned delete intent retries after exact child restoration' beside sqlite_epoch_catalog_behavior_contract, core_diff_compute and application_diff_host; it passed 3 of 3 alone","related_cards":["BPR-2701","BPR-2702","BPR-1040","BPR-1104"],"release_tree_action":"Product change, Windows only: the Git cache's exclusive private-file read retries a sharing or lock violation (about 1.3 s at most). The test hook is compiled only under BPR_INSTALLED_GIT_CACHE_FAULT_INJECTION"}
acceptance: [{"criterion":"AC1: the failure's cause is measured on Windows","outcome":"pass","revision":"fix/git-cache-tombstone-flake","evidence":{"kind":"command","detail":"Windows PC, C:/bpr-winev/tombstone-flake at e732bd16e plus uncommitted diagnostics (not committed), windows-dev Debug. Eight copies of better_pull_review_git_cache_contract_tests.exe side by side, five runs each: 9 of 40 failed, at five different checks (same delete intent is idempotent after terminal cleanup; tombstone retry refuses and preserves a substituted quarantine; cache publication never adopts or deletes a final-path canary; create delete-destination race fixture; restored exact repository root remains recoverable). Each failing run printed exactly one refused exclusive open in read_private_file, with error 32 (ERROR_SHARING_VIOLATION), on a file the cache had just written: the deletion tombstone, the cache manifest, config or HEAD. No passing run printed one."}},{"criterion":"AC2: the exclusive read waits out a brief holder, and a check fails without that","outcome":"pass","revision":"fix/git-cache-tombstone-flake","evidence":{"kind":"command","detail":"The reported retry step now holds a scanner-like read handle on the tombstone; the hook closes it on the cache's first refused read. With the read's retry removed (one attempt, same hook), ctest -C Debug -R ^git_cache_contract$ failed 'same tombstoned delete intent retries after exact child restoration', the release failure's message. With the fix it passed 3 of 3 alone (32.6, 35.8, 36.9 s); git_sparse_cache_contract passed (7.9 s)."}},{"criterion":"AC3: git_cache_contract passes on Windows Debug under parallel load","outcome":"pass","revision":"fix/git-cache-tombstone-flake","evidence":{"kind":"command","detail":"With the fix, the same eight-copy, five-run load passed 40 of 40 (55 to 65 s each). At the same time four ctest -C Debug -j 4 rounds ran git_cache_contract with sqlite_epoch_catalog_behavior_contract, core_diff_compute and application_diff_host: 4 of 4 rounds passed (git_cache_contract 37.1 to 64.7 s)."}},{"criterion":"AC4: the changes keep the tree's gates","outcome":"pass","revision":"fix/git-cache-tombstone-flake","evidence":{"kind":"command","detail":"clang-format 22 (repository .clang-format) left both C++ files unchanged. python scripts/verify_test_waits.py --root . printed TEST_WAITS_OK (Python 3.14, Windows); no fixed sleep was added. python scripts/verify_documentation.py --root . printed DOCUMENTATION_OK with this card's placeholder replaced by a stand-in ID (BPR-2703, NEXT_ID BPR-2704, both reverted); with the literal placeholder it refuses the id format until the ID is allocated. Neither file is in tests/workbench_case_inventory.json. The product change and the new check are Windows-only; the only portable change names the retry's result (childSubstitutionRetry) before its require. No macOS or Linux build was run."}}]
---

# BPR-2703: the Git cache's exclusive read fails while a scanner holds a just-written file

## What is wrong

Windows Debug qualification of release 0.6.0 builds 190 and 192 failed
`git_cache_contract` with `same tombstoned delete intent retries after exact
child restoration` in the risk stage, which runs it beside other heavy
courses. Alone it passed 3 of 3, and macOS and Ubuntu passed.

`read_private_file` opens a file with `GENERIC_READ` and share mode 0, so any
other open handle refuses it with `ERROR_SHARING_VIOLATION`. A real-time
scanner opens a file just after it is written; BPR-1040 (pack spools),
BPR-1104 (spool removal) and BPR-2701 (the cache lock) found the same holder.
The read had no retry. The cache reads the deletion tombstone, the cache
manifest and Git's `config` and `HEAD` through it, all of them files it or
the test wrote a moment earlier.

In the reported step, the first deletion attempt writes the tombstone and
stops (the test substitutes a child). The retry reads that tombstone a few
milliseconds later. When the scanner still has it open, the read fails and
`delete_cache` answers `authorization_mismatch`, so the retry fails.

## Measurement

On the Windows PC (`C:/bpr-winev/tombstone-flake`, Debug), uncommitted
diagnostics printed every refused open in `read_private_file`. Eight copies
of the course ran side by side, five runs each. 9 of 40 runs failed, at five
different checks, and every failing run had exactly one refused open, error
32, on a just-written cache file:

| Failing check | File refused |
|---|---|
| same delete intent is idempotent after terminal cleanup | `quarantine/v1/<cache>.deleted` |
| tombstone retry refuses and preserves a substituted quarantine | `quarantine/v1/<cache>.deleted` |
| cache publication never adopts or deletes a final-path canary (2) | `betterpullreview-cache-manifest-v1` |
| create delete-destination race fixture | `betterpullreview-cache-manifest-v1` |
| restored exact repository root remains recoverable (3) | the manifest, `config`, `HEAD` |

The reported check is the same failure at the tombstone read.

## Fix

- `src/adapters/git/src/installed_git_cache.cpp`: on Windows,
  `read_private_file`'s exclusive open goes through
  `bpr::platform::retry_while_held` with `sharing_and_lock` (at most about
  1.3 s). The read stays exclusive. A file another holder keeps open still
  fails the read, about 1.3 s later than before. Each refused attempt is
  reported to `detail::test_cache_private_read_refused`, declared only under
  `BPR_INSTALLED_GIT_CACHE_FAULT_INJECTION` as BPR-2702's lock hook is.
- `tests/git_contract/git_cache_contract_tests.cpp` (Windows): before the
  tombstoned retry, a scanner-like read handle is opened on the tombstone.
  The test's hook closes it on the cache's first refused read and counts the
  refusal if it was a sharing violation. The check requires exactly one such
  refusal and then a successful retry. Without the retry the course fails
  with the release failure's message. No thread, no sleep.
