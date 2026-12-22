---
schema: "implement-rfc.card.v1"
id: "BPR-2704"
title: "The diagnostic log drops a record while another thread records in a loop, because its mutex has no order"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 192 (cfc72c70f), Windows Debug: failed in the full suite and 3 of 3 alone at --jobs 1; Windows Release, macOS and Ubuntu passed. quill_logging: no producer's record is refused because another producer was recording","related_cards":["BPR-2630","BPR-2705"],"release_tree_action":"Product change on every platform: the logger's frontend mutex is handed over first come, first served"}
acceptance: [{"criterion":"AC1: the refusal's cause is measured on Windows Debug","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Windows PC, C:/bpr-winev/tombstone-flake at cb43cfa2d plus uncommitted diagnostics (not committed), windows-dev. concurrent_producers_lose_nothing with each refusal and each producer's time printed: the six producers finished their 150 records one after another at 14, 31, 48, 64, 81 and 96 ms, and two records were refused by the mutex wait after 50.1 and 50.6 ms with no control operation running. No queue or budget refusal occurred in that step."}},{"criterion":"AC2: the course passes 3 of 3 alone on Windows Debug","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Windows PC, clone C:/bpr-winev/tombstone-flake at 5622cc505, windows-dev Debug, idle PC, ctest -C Debug -j 1, three rounds of the seven rows: quill_logging passed 3 of 3 (78.7, 82.4, 77.9 s). Three earlier rounds of the same source passed too. Before the change it failed 3 of 3 in the release tree and once in this clone."}},{"criterion":"AC3: the course passes on Windows Release and macOS","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Same clone and commit, Release: quill_logging passed 3 of 3 (34.8, 37.3, 37.6 s; 66.7 s in build 192). macOS Debug (dev preset, clang): quill_logging, quill_logging_content_policy and quill_logging_backpressure passed. Linux was not run."}},{"criterion":"AC4: the change keeps the tree's gates","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"clang-format 22 left the changed C++ files unchanged; scripts/verify_test_waits.py printed TEST_WAITS_OK; scripts/verify_architecture_boundaries.py reported 0 violations for both gates; scripts/verify_documentation.py printed DOCUMENTATION_OK with the placeholders replaced by stand-in IDs in a copy of the tree. No changed file is in tests/workbench_case_inventory.json."}}]
---

# BPR-2704: the diagnostic log's producers take turns in order

## What was wrong

[[BPR-2630]] made a producer wait up to 50 ms for another producer's record
instead of dropping its own. The wait was on a `std::timed_mutex`, which
promises no order. On Windows, a producer recording in a loop released the
mutex and took it again before a woken waiter could, so one producer kept it
for its whole burst while the others waited. When enough bursts lay ahead, the
50 ms ran out and a record was dropped, although every single record held the
mutex for about 0.1 ms.

This is a product fault, not a slow test: the promised turn never came. A
faster build only makes the bursts short enough to fit in 50 ms.

## Measurement

Windows Debug, `concurrent_producers_lose_nothing` (6 producers, 150 records
each), with the refusals and each producer's time printed:

| Event | Time from the start |
|---|---|
| producer 4 finished all 150 | 14 ms |
| producer 5 | 31 ms |
| producer 1 | 48 ms |
| two producers refused, after waiting 50.1 and 50.6 ms | about 50 ms |
| producers 2, 3, 0 | 64, 81, 96 ms |

The producers ran one after another, not interleaved. Both refusals were the
mutex wait. None came from a control operation, the queue's reserve or the
event budget.

## Fix

`src/adapters/logging/src/quill_log.cpp`: the frontend mutex is a small
`turn_mutex`. Waiters queue in arrival order, `unlock` hands the mutex to the
first of them, and nobody takes it past them. The 50 ms bound, the immediate
drop behind a control operation and the drop counter are unchanged.
The existing course is the check; it was not changed.

On macOS (Debug, `logging-stress`, 8 producers, 80000 records) the new mutex
dropped 10338 to 12688 records in 16.3 to 17.8 s; the old one dropped 20817 to
21911 in 13.7 to 15.1 s. The time per record kept is about the same.
