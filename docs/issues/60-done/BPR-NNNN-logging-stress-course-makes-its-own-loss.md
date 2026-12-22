---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "The logging stress course assumes eight busy writers always outrun the log's backend"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 193, macOS Debug full parallel run: quill_logging failed once with FAILED: concurrent pressure produces observed loss","related_cards":["BPR-2630","BPR-2704"],"release_tree_action":"Tests only. The shipped logger is unchanged"}
acceptance: [{"criterion":"AC1: the missing loss is traced to its cause by measured drop counts with the old and the new lock","outcome":"pass","revision":"6174d48f2","evidence":{"kind":"command","detail":"macOS Debug, dev preset at 2f6fe075e plus uncommitted refusal counters, the stress step alone, alternating locks, load average 32 to 84 on 14 cores from other work. Old std::timed_mutex: 30098, 38488, 22677 records dropped. New turn_mutex: 62, 0, 7626; the 0 run failed with the release's message. An idle Mac was not available."}},{"criterion":"AC2: drops that do occur are counted and reported exactly","outcome":"pass","revision":"6174d48f2","evidence":{"kind":"command","detail":"The final record's count equalled the writers' own count in every run that dropped, with either lock. With State->drop() removed from the event-budget refusal (not committed), the changed step failed: every observed drop is reported exactly once after pressure subsides."}},{"criterion":"AC3: the course's loss no longer depends on scheduling, and it passes alone and under load on macOS Debug and once in Release","outcome":"pass","revision":"6174d48f2","evidence":{"kind":"command","detail":"quill_logging, quill_logging_content_policy and quill_logging_backpressure passed 3 of 3 through ctest -j 1. Four copies at once, three rounds, beside a Release configure and other work (load average 35 to 57): quill_logging and its content policy 12 of 12; backpressure 3 of 3 (one at a time). In 4 of the 15 quill_logging runs the running backend dropped nothing, which failed the old check. Release (qualification-release): all three passed once. Those Debug runs preceded a comment-only edit; all three rows passed once more after it. Windows and Linux were not run."}},{"criterion":"AC4: the change keeps the tree's gates","outcome":"pass","revision":"6174d48f2","evidence":{"kind":"command","detail":"clang-format 22 --dry-run -Werror exited 0; scripts/verify_test_waits.py printed TEST_WAITS_OK; scripts/verify_documentation.py printed DOCUMENTATION_OK with the placeholder replaced by a stand-in ID."}}]
---

# BPR-NNNN: the logging stress course makes its own loss

## What was wrong

`stress_loss_reporting` has eight threads record 10000 events each, then
expects at least one refusal so that it can check the reported count. Whether
a running backend falls behind is up to the scheduler. [[BPR-2704]] made
producers take turns in arrival order. That slows them as a group and spreads
the records evenly over their queues, and on a loaded Mac the backend can keep
up with all 80000. Nothing is lost then, which is what a log should do, and
the course failed. The product is not at fault.

## Measurement

macOS Debug, the stress step alone, the two locks alternating. The machine was
busy with other work throughout (load average 32 to 84, 14 cores), so there is
no idle figure here; [[BPR-2704]] recorded 10338 to 12688 drops with the new
lock on this platform.

| Lock | Dropped | Refused by the 50 ms turn | By the writer's own queue | By the shared event budget | Writers' time |
|---|---|---|---|---|---|
| `std::timed_mutex` | 30098 | 2288 | 27810 | 0 | 21.3 s |
| `std::timed_mutex` | 38488 | 1969 | 36519 | 0 | 20.0 s |
| `std::timed_mutex` | 22677 | 1771 | 20906 | 0 | 18.6 s |
| `turn_mutex` | 62 | 0 | 0 | 62 | 48.7 s |
| `turn_mutex` | 0 (course failed) | 0 | 0 | 0 | 32.4 s |
| `turn_mutex` | 7626 | 0 | 0 | 7626 | 22.1 s |

With the old lock one writer recorded in bursts and filled its own queue. With
turns no queue fills and no turn runs out; only the budget all writers share
can refuse a record. In every run with drops the final record reported exactly
the number the writers saw.

## Fix

`tests/logging/quill_logging_tests.cpp` only. Each writer still records 10000
events, most of them against the running backend. Its last records, one more
than its 64 KiB queue can hold, come after Quill's backend is stopped, so every
writer must be refused at least once, however threads are scheduled. The
backend then restarts and the old checks follow unchanged: some loss, an
admitted final record that survives close, a loss count equal to the refusals
seen, and the file ceiling. The course also checks that all eight writers were
refused, and prints how many drops the running backend caused.

Stopping the backend is what `physical_priority_reserve` and
`below_budget_tour_burst` already did; the three share one `held_backend`.
