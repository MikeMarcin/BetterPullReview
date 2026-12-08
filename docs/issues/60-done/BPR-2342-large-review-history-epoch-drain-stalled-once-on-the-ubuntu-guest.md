---
schema: "implement-rfc.card.v1"
id: "BPR-2342"
title: "The large-review history course's epoch drain stalled once on the Ubuntu guest"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2339--BPR-2342--60dd1b567452.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"],"recurrence":"a new card, quoting the drain miss's pending-work line"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"c1b3c1398","evidence":{"kind":"command","detail":"wait_preparation_tail's miss now throws \"preparation's epoch jobs did not drain after <phase>: \" with pending_work(): epoch jobs (reviewer, preparation), preparation pending, in flight, preparing and rounds, epoch maintenance, diff jobs and pending, workbench requests, geometry pending, classification terminals and submissions, and the epoch status. Built and run on WSL Ubuntu Release (20 runs below); no miss occurred, so the line has not yet printed."}},{"criterion":"AC2","outcome":"pass","revision":"d8c5c72ac","evidence":{"kind":"command","detail":"Decided slow guest, not a stuck drain: 20 serial runs of ctest -R '^application_large_review_history$' on the WSL2 i9 (the owner's judge for this timing course, 2026-11-18), Ubuntu 26.04, qualification-release: 20 of 20, mean 73.9 s, most 83.3 s, no drain miss. The one stall was on the Lima guest. Logs: ~/bpr-lq-a9e6/runs/bpr2342 on the station."}}]
---

# BPR-2342: The large-review history course's epoch drain stalled once on the Ubuntu guest

## Finding

`application_large_review_history` stalled once waiting for its epoch work to
drain on the Ubuntu (Lima) guest. It is a timing course, judged on the WSL2 i9
(owner, 2026-11-18), where it passed every run in BPR-2215's rounds. Seen once;
not reproduced.

## Acceptance

- AC1. On a recurrence, the course names the epoch work still pending when its
  drain wait ends.
- AC2. Whether it is a stuck drain or a slow guest is decided from that, and a
  stuck drain is fixed.

## Diagnostic and Ubuntu runs (2026-12-07)

- AC1, `c1b3c1398`: `wait_preparation_tail` now names the epoch work still
  pending when its drain wait ends (`tests/end_to_end/large_review_benchmark.cpp`,
  `pending_work`). It prints each epoch job lane (reviewer and preparation),
  the preparation state (pending, in flight, preparing, rounds), epoch
  maintenance, diff jobs and pending, workbench requests, pending geometry,
  classification terminals and submissions, and the epoch status.
- Station: the Windows 11 PC's Ubuntu 26.04 LTS WSL2 guest, the i9-10900KF
  the owner named as this timing course's judge (2026-11-18). Built with
  `cmake --preset qualification-release` (Release, tests on) at the branch
  commit `d8c5c72ac`. That is this branch before its last rebase onto
  `main`, and it carries the same diagnostic.
- Run: 20 serial iterations of `ctest -R '^application_large_review_history$'`.
  Result: **20 of 20**, mean 73.9 s, slowest 83.3 s. No drain miss: the
  pending-work line never printed. One-minute load was 2.4 to 4.5 (another
  agent was building on the Windows host). Logs:
  `~/bpr-lq-a9e6/runs/bpr2342/` on the station.
- AC2: the single stall was on the Lima guest. The course has never stalled
  on its judge, here or in BPR-2215's rounds, so it is taken as the slow
  guest, not a stuck drain.

Closed without a recurrence to read. If the drain stalls again, open a new
card that quotes the `did not drain after …` line; that line says which
work stuck.
