---
schema: "implement-rfc.card.v1"
id: "BPR-2346"
title: "The pending-states course's clicked file did not arrive within 90 s under suite load on the Ubuntu guest"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2346--BPR-2347--8f9f14ff6fa8.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"]}
acceptance: [{"criterion": "AC1 the course is run repeatedly on the Intel Mac's Ubuntu 26.04 Lima guest under load", "outcome": "pass", "revision": "0604cdd84303a06fef10b9cdbc7782defd9eebe9", "evidence": {"kind": "command", "command": "ctest --preset qualification-release -R '^application_pending_states_public_path$' --repeat until-fail:20", "detail": "Guest ubuntu26 (vz, 6 vCPU, 16 GiB) on intel-mbp. 20 of 20 passed with 8 busy-loop spinners (load average about 10) while the host compiled a native tree, 133-143 s each; application_initial_epoch_file_path 10 of 10 under the same load (21-22 s); 5 of 5 alone (131-134 s)."}}, {"criterion": "AC2 the failure is diagnosed and fixed if it reproduces, else recorded and closed", "outcome": "pass", "revision": "0604cdd84303a06fef10b9cdbc7782defd9eebe9", "evidence": {"kind": "observation", "detail": "Did not reproduce: 35 loaded and alone runs here, and 11 guest suite runs since build 73 (0.5.1 to 0.5.5 qualification and stable-r3) passed at about 129 s. The kept log of the one failure shows the first epoch cancelled at revision_prepare then repair_required (59.8-60.0 s) and again at catalog_prepare/catalog_recovery (76.6-93.2 s) while the pull request was re-read every 16-17 s; recorded on the card for a recurrence card."}}]
---

# BPR-2346: The pending-states course's clicked file did not arrive within 90 s under suite load on the Ubuntu guest

## Finding

In the comprehensive Release suite at build 73 (`3b68c7dec`) on the Intel
Mac's Ubuntu 26.04 Lima guest, `application_pending_states_public_path`
failed after 171 s: "comparison after 90 s: waiting 'review.cpp' held
'review.cpp' context 0 result 0 look 3", then "FAILED: the clicked file
arrives". Run alone three times on the same build it passed each time
(129 s). Not seen on macOS or Windows.

## Next step

Find what holds the clicked file's comparison under load: the course's logs
are kept under the guest's `course-logs/pending-states-20261121T151726905-*`.

## Recurrence check, 2026-12-07: did not reproduce, closed

Run on the same guest the failure came from: the Intel Mac's Ubuntu 26.04
Lima guest `ubuntu26` (vz, x86_64, 6 vCPU, 16 GiB) on `ssh intel-mbp`, not
natively. The source was `0604cdd84` (main), in a task checkout
`~/src/bpr-2346`. Its `qualification-release` tree built
`test_pending_states_public_path` and `better_pull_review_network_sandbox`
only. The guest's AppArmor profile `bpr-network-sandbox` grants user
namespaces only to `~/src/BetterPullReview/build/*`. A temporary twin profile,
`bpr-2346-network-sandbox`, gave the same grant to the task tree and was
removed with it.

| Series | Load | Result |
|---|---|---|
| `application_pending_states_public_path`, `--repeat until-fail:20` | 8 busy-loop spinners on 6 vCPUs (guest load about 10) while the host compiled a native tree | 20 of 20 passed, 133–143 s |
| `application_initial_epoch_file_path`, `--repeat until-fail:10` | the same | 10 of 10 passed, 21–22 s |
| `application_pending_states_public_path`, `--repeat until-fail:5` | spinners stopped | 5 of 5 passed, 131–134 s |

The guest's own suite history agrees. Since build 73 the course passed in
every retained comprehensive or focused run there: four 0.5.1 runs, three 0.5.2
runs, one each for 0.5.3, 0.5.4 and 0.5.5, and stable-r3. Each took about 129 s.

**What the one failure's log shows.** The run kept
`course-logs/pending-states-20261121T151726905-3414731` with one session
log. In it the window re-read the pull request every 16–17 s under that load
(8.3, 26.3, 43.1, 59.9 and 76.6 s). The first epoch failed twice:

- `revision_prepare` cancelled (cache) at 59.8 s, then `preparation_abort` and
  `revision_prepare` `repair_required` at 60.0 s;
- `catalog_prepare` cancelled at 76.6 s, then `catalog_recovery`
  `repair_required` (epoch) at 93.2 s.

The held click on `review.cpp` waited on that epoch. The course's 90 s wait
ended with the file held and no context or result. So the failing run's
epoch was cancelled by successive reads and landed in `repair_required`
instead of being prepared again. The course has changed since then: the
first-epoch yield (`e2fc7a32e`, `7685825ec`) and the first-file input
isolation (`9c0af2eec`) landed on 2026-11-22. Load as heavy as the suite's
did not bring that sequence back.

Per the board's rule, Done is terminal. If the clicked file misses again, open
a new card and start from this sequence: a cancelled first epoch that ends in
`repair_required` while a click is held.
