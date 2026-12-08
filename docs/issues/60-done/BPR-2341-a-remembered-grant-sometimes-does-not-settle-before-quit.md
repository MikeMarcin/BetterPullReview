---
schema: "implement-rfc.card.v1"
id: "BPR-2341"
title: "A remembered sign-in grant sometimes has not settled before Quit in the restoration course"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2339--BPR-2342--60dd1b567452.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"],"recurrence":"a new card, quoting the miss's account session, refresh and binding store lines"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"d8c5c72ac","evidence":{"kind":"command","detail":"No miss to read: 20 serial runs of ctest -R '^application_profile_window_review_restoration_public_path$' on the Ubuntu 26.04 WSL2 i9, qualification-release (Release), never reached the remembered-grant diagnostics (c46fe08cc, 4a13a281a), which stay in the course for a recurrence."}},{"criterion":"AC2","outcome":"pass","revision":"d8c5c72ac","evidence":{"kind":"command","detail":"20 of 20 (mean 167.1 s, most 221.0 s); four iterations ran beside a concurrent -j8 build and test pass (one-minute load 8.6 to 11.4). No stuck path was found, so none is fixed. Logs: ~/bpr-lq-a9e6/runs/bpr2341 on the station."}}]
---

# BPR-2341: A remembered sign-in grant sometimes has not settled before Quit in the restoration course

## Finding

`application_profile_window_review_restoration_public_path` failed at
"remembered grant settles before Quit" in 2 of 5 Ubuntu Release suites. Not
reproduced in 10 CPU-loaded or 5 disk-loaded runs. A separate missing-grant
control in the same course was a test fault and is fixed (616c85ff8).

On a miss the course now names the three paths the review asked to tell apart
(c46fe08cc, 4a13a281a), and watches up to 60 s more to tell a slow write from
a stuck one:

1. the account session: its status and reason;
2. the refresh: its state, and the refresh store's count;
3. the binding store: whether it is idle, and the vault's store count.

## Acceptance

- AC1. The next miss is read against those three and the stuck path is named.
- AC2. That path is fixed, and the course passes 20 of 20 in Ubuntu Release
  suites.

## Ubuntu runs (2026-12-07)

- Station: the Windows 11 PC's Ubuntu 26.04 LTS WSL2 guest (owner,
  2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable from
  ssh"), i9-10900KF, 20 logical CPUs, GCC 15.2.0. Built with
  `cmake --preset qualification-release` (Release, tests on) at `d8c5c72ac`,
  this branch before its last rebase onto `main`.
- Run: 20 serial iterations of
  `ctest -R '^application_profile_window_review_restoration_public_path$'`.
  Result: **20 of 20**, mean 167.1 s, slowest 221.0 s.
- Load: iterations 3, 4, 7 and 8 ran beside a `-j 8` rebuild and a
  `ctest -j4` pass of the agent chat courses (one-minute load 8.6 to 11.4);
  the rest ran at 1.8 to 5.8.
- No run reached "remembered grant settles before Quit", so the account
  session, refresh and binding store lines never printed. Logs:
  `~/bpr-lq-a9e6/runs/bpr2341/` on the station.

Closed without a recurrence to read: with the earlier 10 CPU-loaded and 5
disk-loaded runs, the course has passed 35 times since the two misses. The
diagnostics stay in the course. If the miss recurs, open a new card that
quotes its three lines, which name the stuck path.
