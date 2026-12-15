---
schema: "implement-rfc.card.v1"
id: "BPR-2630"
title: "The diagnostic log drops a record whenever another thread is writing one at that moment, so a restarted app's tour reconciliation can lose its admission, recovery and factory lines and application_review_tour_publication_stop fails about once in 25 runs"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2630--BPR-2630--007f81c78edd.json","found_by":"landing BPR-2629 (1a963fec8): application_review_tour_publication_stop failed 1 in 50 before and after that work, at 'real diagnostic export retains Stop restart reconciliation explicit Resume and success'","related_cards":["BPR-0602","BPR-1216","BPR-2628"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"273963eeb","evidence":{"kind":"command","detail":"quill_logging concurrent_producers_lose_nothing: six producers record 150 lines each at once; none is refused, all 900 reach the file, no loss is reported. Against the unchanged adapter it fails 3 of 3 runs at 'no producer's record is refused because another producer was recording'; with the fix quill_logging passes 20 of 20."}},{"criterion":"AC2","outcome":"pass","revision":"273963eeb","evidence":{"kind":"command","detail":"configure, clear, flush_for_export and close mark Controlling while they hold the mutex, and a producer that finds it set drops at once with its counter. quill_logging (stress_loss_reporting still observes loss under 8x10000 pressure), quill_logging_content_policy, quill_logging_backpressure, diagnostic_controls, diagnostic_context_age, logging_session_retention, logging_crash_recovery, logging_session_concurrency, application_logging_* (4) and application_diagnostic_controls_public_path: 13 of 13 pass. clang-tidy on both changed files passes; clang-format 22 applied."}},{"criterion":"AC3","outcome":"pass","revision":"273963eeb","evidence":{"kind":"command","detail":"ctest --preset dev --repeat until-fail:200 -R '^application_review_tour_publication_stop$': 200 of 200 passed, 588 s. Before the fix the same course failed on run 22 with the log's dropped count going 0 to 5 across the reconciliation's start."}}]
---

# BPR-2630: The diagnostic log drops records two threads write at once

## What is wrong

`quill_log::record` takes its frontend mutex with `try_to_lock` and drops
the record when another thread holds it. A producer holds the mutex only
while it formats and enqueues one record, but when the scheduler preempts
it there, every record another thread writes meanwhile is lost. The loss is
counted, never written.

## Observed

`application_review_tour_publication_stop` failed in 1 of 22 repeats.
In the restarted session the log's `dropped` count went 0 → 2 → 5 between
sequences 65 and 67, inside 15 ms while storage opened on other threads.
Sequences 65 to 69 are contiguous, so the five records were refused before
they were numbered: the producer try-lock, not the queue budgets. Lost were
the discovery's terminal, the reconciliation's two admission lines, its
`tour_stage=recovery` line and its first `factory` line. The reconciliation
itself ran (its later `factory`, `journal_read` … `identity_check` and
`terminal tour_state=staged` lines are there). The `failure=unavailable`
publish that follows is the course's own injected factory refusal and
appears in passing runs too.

## Fix

A producer that finds the frontend mutex held now waits up to 50 ms
(`producer_turn`, a `std::timed_mutex`) for the holder's record instead of
dropping its own. Configure, clear, an export and close hold the mutex while
they wait for the backend (a flush, up to two seconds of delivery); they set
`Controlling`, and a producer that finds it set still drops at once with its
counter, so no producer waits behind them. The backend's context maintenance
and `discard_context` keep their try-lock. `src/app` is unchanged, so the
round-trip composition digest is not renewed.

## Acceptance

- AC1. Producers recording at the same moment, far below the queue budgets,
  lose nothing: `quill_logging` `concurrent_producers_lose_nothing` fails on
  the try-lock and passes with the fix.
- AC2. Contention with configure, clear, export and close still drops with
  its counter, and the existing loss and backpressure checks pass.
- AC3. `application_review_tour_publication_stop` passes 200 consecutive
  runs.
