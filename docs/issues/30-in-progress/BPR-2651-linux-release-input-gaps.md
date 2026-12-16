---
schema: "implement-rfc.card.v1"
id: "BPR-2651"
title: "Linux Release misses the 100 ms input target in first_tab_second_head and unavailable_file_selection on a quiet machine"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2, i9-10900KF) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen), source f79cfcad1; reproduced on the idle machine (load 0.2-2)","related_cards":["BPR-2526","BPR-1264","BPR-1598"],"related_rfcs":[]}
acceptance: []
---

# BPR-2651: two Linux Release input gaps miss on a quiet machine

## What is wrong

Build 168's Ubuntu run failed `application_unavailable_diff_public_path`,
`application_large_review_pathological` (`unavailable_file_selection`,
107-109 ms) and `application_first_tab_comparison`
(`first_tab_second_head`, 111.5 ms) against the 100 ms input target. The
Windows MSVC build was compiling on the same PC at the time. On the idle
machine, alone (load 0.2-2), the unchanged build 168 binary still misses:

| Course, phase | Runs | Misses | Gaps (ms) |
|---|---|---|---|
| unavailable diff, `unavailable_file_selection` | 6 | 2 | 112.3, 119.0 (GUI CPU 88-92) |
| pathological, `unavailable_file_selection` | 6 | 1 | 111.9 |
| first tab, `first_tab_second_head` | 6 | 4 | 113.2, 125.3, 130.0, 230.2 (GUI CPU 34-64) |

The 2026-11-18 Linux basis (Qt 6.11.2) measured these phases at 23-37 ms.
This box now runs Qt 6.12.1 on Ubuntu 26.04.

### `unavailable_file_selection`

Its largest gap is the phase's final interval. The course's readiness check
called `window.grab()`, which draws the whole window (about 45-50 ms of GUI
CPU here). The check runs in the readiness timer and again in the recheck
after the loop ([[BPR-2526]]'s finding), so failing runs drew the window
twice in one gap. Commit `9c5384282` (branch SHA) captures the settled
window once, inside the timed interval, as BPR-2526 does for the
responsiveness course. In 8 runs each afterwards, the gaps are bimodal:

- unavailable: 45.9-48.3, but 88.3, 97.9, 100.8 and 102.6 in four runs;
- pathological: 47.8-50.8, but 92.8-99.2 in four runs, all passing.

In the high mode the product's own turn and the course's single capture
land in one gap. On macOS Release (build 168 reports) the phase is
78.8-94.1 of 100, so it is near the limit there too.

### `first_tab_second_head`

The gap falls mid-phase, not at the end. About 60-170 ms of it is the GUI
thread blocked (wall minus CPU, with no scheduler wait), not computing.
macOS Release measures 23.1. BPR-2526 recorded the same phase on Windows at
189.5 and 237.1 ms, each with a catalogue conflict
(`epoch.failed catalog_prepare operation_conflict`), and left both misses
standing. The Linux runs log the same conflict.

## Owner decision

2026-12-16, "Fix plus measurement": fix the blocked turn in the product, and
count the course's own settled-frame capture in the phase's completion time,
not in the input-gap figure. No `PlatformKnownInputMisses` entry was added
and no limit moved.

## Measurement: the course's own capture

`measure_wait` runs every capture through `course_capture`, once, after
readiness and inside the phase. Its wall time, GUI-thread processor time and
wait are cut out of the gap it falls in before that gap is attributed, and
the phase reports it as `Captures`, `CaptureMs` and `WallCaptureMs`. It stays
in `ElapsedMs`, `ThreadElapsedMs` and `WallElapsedMs`, so the completion
budgets still bound it. Whatever else shares the gap counts in full.

The same pattern is converted everywhere it appeared in a measured phase:
`unavailable_file_selection` (three courses), the responsiveness course's
`large_file_selection` first-source frame and `appearance_settings_open`
(both grabbed inside their readiness check), and its provisional and
accepted metadata frames. The rule is written down in
`tests/fixtures/github/pull-requests/large-review-v1/README.md` ("The
course's own captures").

`application_large_review_timing_control` proves both sides with 150 ms
captures: one at the settled state and one between two pulses read as gaps
of 0.1 and 5.7 ms and as completions of 150 ms or more, and one beside a
120 ms GUI stall still reads a 120.1 ms gap and a 270 ms completion.

## Root cause of the blocked turn

The GUI thread opened the review recovery journal and committed a write to
it in the turn that published the pull request.

`publish_review_conversations` ended with `present_off_hunk_server_facts`
([[BPR-1739]]), which reads the profiles' learned off-hunk facts for the
server cards. It opened `review-mutation-recovery.sqlite3` on the GUI thread
the first time the journal existed, which in the first-tab course is the
refresh to the second head. That open:

- took the process-wide `opening` mutex, held by the review's stores, which
  reopen the same journal on their lanes for the new head;
- ran `establish`, which began with `BEGIN IMMEDIATE` (the journal's write
  lock, under the 2 s busy timeout) and restamped a version it had just read
  (`UPDATE recovery_meta`, `PRAGMA user_version = 9`), so every open of a
  current journal was a write transaction;
- committed it under `synchronous=FULL`: an fsync of the WAL, and of the
  directory when the WAL was new.

An fsync is nearly free on macOS and costs milliseconds to tens of
milliseconds on ext4 under WSL2 and on NTFS, which is the order the platforms
miss in: macOS 23 ms, Linux 113 to 230, Windows 189 and 237
([[BPR-2526]]). The open lands at the end of the publication turn, which is
the 34 to 64 ms of GUI CPU the failing Linux gaps carry.

The catalogue conflict is not the cause. It happens in every run of the
course on the Mac too (`catalog_prepare operation_conflict`, then
`revision_prepare catalog_conflict`, and the core restarts the epoch), about
0.8 s after the turn above in Debug, and still happens in passing runs after
the fix. In three runs with seeded commit jitter of up to 150 ms on every
effect lane (`BPR_TEST_JITTER_SEED`) the GUI thread was never blocked
outside `poll`, so it waits on no worker's catalogue commit.

How it was found, on the Mac: a main-thread `sample` of the course showed
one blocking SQLite path, `sqlite3OsSync` under `establish` under
`present_off_hunk_server_facts`; counting GUI-thread SQLite opens and write
commits per phase showed `first_tab_second_head` as the only measured phase
of any course with either (one each); and a simulated 80 ms commit made the
course fail as Linux does: `first_tab_second_head_input_gap=100.8>100.0
(wall=102.3,gui_cpu=19.1)`.

## Fix

- `application::off_hunk_server_fact_host` reads the server cards' facts on
  the review mutation lane and presents them on the decision lane. The turn
  that asks only queues the read; one runs at a time, the newest ask waits,
  and the store is opened once per data root and closed on its lane. The
  window holds this host in place of the store.
- A journal that already holds this build's schema is opened without
  writing: `established` checks the version and schema in a read
  transaction, and `establish` takes the write lock only to create or
  migrate. `scope_id` finds a kept scope before it inserts. This holds for
  every store of the journal, so the three opens a review makes per head no
  longer queue behind each other's fsync.

## Tests

- `application_off_hunk_server_fact_host`: asking touches no storage; the
  source and its store are used only on the storage lane; the answer is
  presented only on the decision lane; one read at a time; nothing after
  shutdown.
- `sqlite_review_mutation_recovery_storage`,
  `test_reopening_a_current_journal_writes_nothing`: four reopens leave
  `PRAGMA data_version` unchanged on a watching connection. With the
  read-only open disabled it fails ("none of the opens commits a change").
- Every course: `measure_wait` fails a measured phase in which the GUI
  thread opened a SQLite connection or committed a write
  (`GuiStoreOpens`, `GuiStoreWriteCommits`, through the SQLite adapter's
  test-only `set_connection_activity_observer`). It counts the cause, so it
  fails on a fast disk too. With the GUI-thread open put back, the first-tab
  course fails on the Mac: "the GUI thread used storage in the measured
  phase first_tab_second_head: 1 SQLite connection(s) opened".
- `BPR_LARGE_REVIEW_STALL_TRACE=N` (macOS and Linux, off by default) prints
  the GUI thread's stack in each measured turn longer than N ms as its
  blocked time grows, and the stack of each counted storage use. It reaches
  a course run under CTest.

## Evidence on this Mac (Apple silicon, 2026-12-16)

`qualification-release`, under CTest, six runs:

| Course, phase | Gap before (ms) | Gap now (ms) | Capture, now in completion only (ms) |
|---|---|---|---|
| unavailable diff and pathological, `unavailable_file_selection` | 78.8-94.1 (build 168) | 15.1-20.0 | 52.5-76.5 |
| first tab, `first_tab_second_head` | 23.1 (build 168) | 17.2-24.6 | none |

All sixteen Release courses that run the benchmark passed once with the
final code, the history, cache-entries and cache-bytes courses included; the
five named
above passed in all six runs (three before the scope lookup change, three
after). In `dev` (Debug)
`application_first_tab_comparison`, `application_unavailable_diff_public_path`
and `application_large_review_timing_control` pass;
`application_large_review_responsiveness` and
`application_large_review_pathological` miss Debug timing limits on
processor-bound phases (`paged_review_and_git_load` 144 to 169 ms, all GUI
CPU), which are nongating. `application_review_submission_composition_public_path`,
which waits for the server cards' lines, and
`application_review_round_trip_composition_contract` (resealed) pass.

Branch `worktree-agent-aac3e93de6f211c9a`: `3038d7160` is the measurement,
and the commit after it, which carries this text, is the fix. Neither is
merged.

## Still open: confirm on the Linux release station

The Mac cannot show the Linux gap: its fsync is too fast. The count is
platform-independent, the 60 to 170 ms is not. On the Ubuntu station, at
this card's fix commit, alone on the machine:

```sh
cmake --preset qualification-release
cmake --build --preset qualification-release --target bench_better_pull_review_large_review
for run in 1 2 3 4 5 6; do
  ctest --test-dir build/qualification-release --output-on-failure \
    -R '^application_(first_tab_comparison|unavailable_diff_public_path|large_review_(pathological|responsiveness|timing_control))$' \
    || break
done
```

Done when all six runs pass. Record `first_tab_second_head` and
`unavailable_file_selection` from each (`gap_ms`, `gap_cpu_ms`,
`capture_ms` on the `large-review phase:` lines of `ctest -V`). If
`first_tab_second_head` still misses, the remaining wait is not the journal;
this prints where the GUI thread is:

```sh
BPR_LARGE_REVIEW_STALL_TRACE=15 ctest --test-dir build/qualification-release -V \
  -R '^application_first_tab_comparison$'
```

Windows should see the same change in `first_tab_second_head`
([[BPR-2526]] left 189.5 and 237.1 ms standing); a
`windows-qualification-release` run of the same rows would show it.

## Not done here

- `off_hunk_facts()` still opens the journal on the GUI thread, once per
  run, the first time a pull request with a write connection asks for its
  scope's fact ([[BPR-1736]]), and `demote_off_hunk_fact` writes there after
  a refused review. No course reaches either (every other phase counts
  zero), and the open now writes nothing once the journal and scope exist.
  Moving them needs a cached reading of the scope's fact, since comment
  routing asks for it synchronously.
- Before the first measured phase the GUI thread opens nine stores and
  commits seven writes while the application starts. That is launch, not an
  input gap, and is not counted by the check above.
- The catalogue conflict on a refresh to a new head costs a restarted
  epoch. It is correct and off the GUI thread; whether the second prepare
  should be avoided is a separate question.
