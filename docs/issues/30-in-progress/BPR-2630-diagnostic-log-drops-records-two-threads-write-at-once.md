---
schema: "implement-rfc.card.v1"
id: "BPR-2630"
title: "The diagnostic log drops a record whenever another thread is writing one at that moment, so a restarted app's tour reconciliation can lose its admission, recovery and factory lines and application_review_tour_publication_stop fails about once in 25 runs"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2630--BPR-2630--007f81c78edd.json","found_by":"landing BPR-2629 (1a963fec8): application_review_tour_publication_stop failed 1 in 50 before and after that work, at 'real diagnostic export retains Stop restart reconciliation explicit Resume and success'","related_cards":["BPR-0602","BPR-1216","BPR-2628"],"related_rfcs":[]}
acceptance: []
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

## Acceptance

- AC1. Producers recording at the same moment, far below the queue budgets,
  lose nothing: `quill_logging` `concurrent_producers_lose_nothing` fails on
  the try-lock and passes with the fix.
- AC2. Contention with configure, clear, export and close still drops with
  its counter, and the existing loss and backpressure checks pass.
- AC3. `application_review_tour_publication_stop` passes 200 consecutive
  runs.
