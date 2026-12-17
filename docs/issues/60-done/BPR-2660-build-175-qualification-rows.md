---
schema: "implement-rfc.card.v1"
id: "BPR-2660"
title: "0.6.0 build 175 qualification: six rows on Windows and Ubuntu, one Check wait, two silent timeouts and a coalesced load turn"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2660--BPR-2660--58cedeb47d62.json","found_by":"0.6.0 release build 175 (f54a64f11), windows-x64 MSVC Release and Ubuntu 26.04 (WSL2) GCC 15.2 -O3 qualification, comprehensive profile","related_cards":["BPR-2659","BPR-2532","BPR-2651","BPR-2317","BPR-2526","BPR-1264"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"Every build 175 failure has a recorded cause with reruns on the build 175 images (Windows interactive session, WSL2)."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"The ten courses that pressed Check once use e2e::finish_agent_setup; application_logging's waits name themselves under its row timeout."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"The first epoch handoff of a large review runs after input instead of in the publication's event-loop turn; WSL2 A/B of the unavailable-diff course below."}},{"criterion":"AC4","outcome":"pending","revision":"next 0.6.0 qualification","evidence":{"kind":"command","detail":"Full Windows and Ubuntu Release suites containing this branch."}}]
---

# BPR-2660: 0.6.0 build 175 qualification rows

## Finding

0.6.0 build 175 (`f54a64f11`, main as of [[BPR-2659]]) failed four
Windows rows and two Ubuntu rows. No `src/` file changed between build
174 and build 175, so every row ran the same product that passed in
build 174.

Evidence:
`D:\BetterPullReview-release-v060\evidence\qualification175\release-qualification.log`
(UTF-16) and `D:\BetterPullReview-release-v060\evidence\wsl175\release.log`.
The measurement JSON each large-review row left in the build trees was
copied before any rerun to
`D:\BetterPullReview-release-v060\temp\claude-175\q175-json\` (Windows)
and `~/scratch-175/q175-json/` (WSL). Windows reruns ran in the
interactive session through scheduled tasks against the unchanged build
175 tree, one task at a time, with WSL idle. Linux reruns used the
unchanged `~/bpr-v060-release` tree and a scratch tree at
`~/scratch-175/src`.

| Platform | Row | Build 175 | Cause |
|---|---|---|---|
| Windows | `application_agent_queue_restart_public_path` | Failed at 61 s, "Check it works passes on the stub claude" | The one-press Check wait [[BPR-2659]] retired from one course; ten courses still had it |
| Windows | `application_logging` | `***Timeout` at 30.06 s, nothing printed | Not reproduced in 53 reruns; the course could not say where it stopped |
| Windows | `application_large_review_responsiveness` | `appearance_settings_open` 131.3 ms, gap 116.8 ms with 31.2 ms GUI CPU | One off-processor stall; passed 7 of 7 reruns |
| Windows | `application_large_review_launch` | Startup to Home 1024.7 ms and process to Home 1061.9 ms, limit 1000 | Startup late in a long suite; passed 7 of 7 reruns, startup 727-846 ms |
| Ubuntu | `sqlite_workbench_settings_storage` | `***Timeout` at 60.01 s | Durable writes beside three SQLite rows; 60 s was under 2x the isolated run |
| Ubuntu | `application_unavailable_diff_public_path` | `paged_review_and_git_load` gap 101.2 ms, GUI CPU 96.5 | Two decision-lane completions in one event-loop turn |

## Windows

### `application_agent_queue_restart_public_path`

It ran in the failures-first batch beside `git_process_contract` (213 s)
and the agent invocation contracts. The course pressed Check once and gave
Ready 45 s. The check's status and version runs are each allowed 15 s, so
one that times out under load fails the check, and the course stopped
without saying how. This is the wait [[BPR-2532]] and [[BPR-2659]] replaced
with `e2e::finish_agent_setup`.

Every course that still carried the copied wait now uses it (eleven
files):
`agent_queue_windows` (this row), `agent_keep_action`, `ask_menu`,
`composed_drawer_fit`, `explain_file`, `feature_block_surfaces`,
`returning_review`, `review_tour_composition`, `suggest_change`,
`tour_chat_queue` and `unattachable_comment`. The four on a Fixture agent
session use `agent_setup_first_check::session` and drop their fixed 15 s
wait for the session's own check. The review tour course keeps its footer
and both-checks assertions and returns to the Tour tab.
`agent_invocation_composition_public_path` tests the setup itself and
keeps its own presses.

### `application_logging`

The course has five waits. Each used `wait_for_state`'s 60 s default
ceiling under the row's 30 s timeout, and it printed nothing until it
passed, so build 175 left an empty `***Timeout`. Its suite neighbours ran
at their normal pace (`application_native_notification_attended_contract`
51.45 s, the others 7-21 s). It passed in every earlier 0.6.0 build
(10.6-11.0 s on Windows, 6.1-6.2 s on Linux).

Reruns on the build 175 image: 50 alone (7.17-8.66 s) and 3 beside the
eight rows it overlapped in the suite at `-j 4` (7.56-7.79 s). All passed.
The stop is not reproduced and is not load.

The course now prints `application-logging: <wait> elapsed_ms=<n>` to
unbuffered stderr after each wait, and each wait fails naming itself, with
the session or epoch status, after 20 s. The row timeout is unchanged.

### `application_large_review_responsiveness` and `application_large_review_launch`

Both are `RUN_SERIAL`; nothing else from the suite ran beside them. They
ran 1132nd and 1133rd of 1174, 78 minutes into the run. Thirty rows earlier
the same suite also ran the history (345 s) and cache-bytes (328 s)
courses.

- Responsiveness missed one phase. `appearance_settings_open` took
  131.3 ms; its largest gap was 116.8 ms of which the GUI thread spent
  31.2 ms on the processor. Windows does not measure a thread's wait, so
  the other ~85 ms was the thread blocked or not scheduled. Every other
  phase was in range, including its startup (782 ms).
- Launch missed only startup: `composition_startup_render` 1024.7 ms and
  `ProcessToHomeMarkerMs` 1061.9 ms against 1000. The GUI thread spent
  828 ms on the processor before Home (`LARGE_REVIEW_SCHEDULE:home`),
  against 594-703 ms in the solo reruns below, so the startup work itself ran
  slower, not a wait.

Reruns on the build 175 image:

| Run | Count | Startup (ms) | `appearance_settings_open` (ms, gap) | Result |
|---|---|---|---|---|
| Both rows alone | 5 each | 727-846 | 38-46, 24-33 | 10/10 pass |
| The suite's rows 1112-1145 at `-j 4` (34 rows) | 2 | 738-791 | 37-40, 23-24 | 2/2 pass, 68/68 rows |

After [[BPR-2526]]'s startup fix, quiet runs took 810-839 ms from
process start to Home; the reruns above put startup render at 727-846 ms,
so a quiet run keeps 15-27 % of the 1000 ms limit. Windows Release has now missed it in
0.5.5 builds 145 (1049 ms) and 148 (1164 ms) and in 0.6.0 build 175, each
time late in a long suite, and passed it in build 174. That is a release
risk, not a defect found here. No limit changed.

## Ubuntu

### `sqlite_workbench_settings_storage`

The row is a hang catcher with no timing assertion. On Ubuntu it timed
out at 60 s in 0.6.0 builds 168 and 175 and finished at 56.9 s (171) and
57.5 s (174). In build 175 it started 16th, beside
`sqlite_epoch_catalog_behavior_contract`, `sqlite_review_ledger_storage`
and `sqlite_agent_setup_storage`.

Linux isolated rows run with `TMPDIR=/var/tmp` ([[BPR-2215]]), an ext4
disk on WSL2. The course opens and migrates about fifty stores there.

| Run on the build 175 image | Result |
|---|---|
| `ctest -R` alone, 5 runs | 31.55-32.16 s, all pass |
| Directly, `TMPDIR=/tmp` (tmpfs) | 4.0 s |
| Directly, `TMPDIR=/var/tmp` | 31.7 s |
| `ctest -j 4` with the three SQLite rows, 2 runs | `***Timeout` 60.00 s both times; the others passed at 58.96-69.44 s |
| Directly under the network sandbox, beside those three rows, 2 runs | 60.29 and 61.34 s to completion, pass |

So the time is durable writes, and the four rows share the disk's
synchronous writes. The 60 s bound was 1.9x the isolated run and below the
contended completion. By the documented rule
(`docs/development/build-and-test-reference.md`, "Run budgets and row
timeouts"): 3 x 32.16 s = 96.5 s, rounded up to a minute, **TIMEOUT
60 -> 120 s**, about 2x the contended completions. The measurement is
recorded beside the bound in `tests/sqlite_contract/CMakeLists.txt`.
Windows Release keeps it serial (20-25 s).

### `application_unavailable_diff_public_path`: `paged_review_and_git_load`

`paged_review_and_git_load` opens the 515-file, 1,000-thread fixture.
Its largest event-loop gap is measured with a 5 ms pulse timer. Every
large-review row is `RUN_SERIAL`, so the suite's four jobs do not run
beside it; its concurrency is not the cause.

The gap is near the limit on Linux in every course, not only under load.
Build 175's rows, from the JSON each one left:

| Platform | `paged_review_and_git_load` largest gap (ms) |
|---|---|
| Ubuntu (WSL2 i9), build 175 suite, 15 courses | 39.7-70.5, then 101.2 (unavailable diff, gated) and 130.7 (loaded close, which does not gate) |
| Ubuntu, alone, build 175 binary with the sampler, 25 runs | 35.2-74.1 |
| Ubuntu, alone, build 175 binary, no sampler, 35 runs (A below) | 34.4-69.1 |
| Windows (same i9), build 175 suite, 14 courses | 50.4-81.4 |
| Windows, reruns (alone and tail of suite) | 38-52 |
| macOS, 0.6.0 release lane Release build, 15 courses | 22.5-56.6 |

Build 174's Ubuntu run missed the same phase at 100.8 ms, GUI CPU 94.8
(`application_first_tab_comparison`). [[BPR-2317]] measured 99.3 ms at
worst in 30 runs.

**Where the time goes.** [[BPR-2651]]'s stall trace was turned into a
1 kHz GUI-thread sampler in a scratch build (all samples in turns over
3 ms; not committed) and run 25 times. The longest gap is always the
same turn: the pull request read's completion
(`github_window_read_host::handle_pull_request_now` →
`github_application::publish_review_conversations` and `publish_overview`:
conversation panel adoption and card layout, overview presentation, the
author offer's layout) at about 35-45 ms. In runs at 60-74 ms the same gap
also holds `complete_initial_epoch_handoff` →
`github_application::accept` (commit filter, review ledger and mutation,
tour, clone links: about 13-15 ms) and overview row painting.

[[BPR-2317]] posts that first epoch handoff on the decision lane so the
reviewer gets a turn after the publication. It does not get one on Linux:
Qt runs every posted event queued before a turn in that turn, and the
glib dispatcher delivers posted events before timers in the next one, so
the handoff ran right after the publication, with no timer and no input between. The gap is the sum.

**Change.** `decision_executor::post_after_input` queues a task to run
after the input, timers and painting already due. The Qt lane runs it from
a 1 ms precise single-shot timer (a zero single shot is a posted event and
would not help); a lane without an event loop posts. The tests-on
observed lane counts it, and the window's read lane holds it as it holds a
post. The read host queues the first large handoff with it; nothing else
changed, and BPR-2317's ordering, retirement on close and refresh
behaviour are unchanged.

**A/B on the WSL2 i9**: three courses run alone, alternating the build
175 binary (A) and a scratch tree at `f54a64f11` with this change (B), the
sampler off:

| Course (`large_review_course.py`) | Runs each | A: build 175 (ms) | B: this change (ms) |
|---|---|---|---|
| `--unavailable` | 15 | 36.1-58.2, median 42.9 | 35.3-49.6, median 40.4 |
| `--first-tab` | 10 | 36.0-45.7, median 39.4 | 34.1-47.7, median 39.3 |
| `--responsiveness` | 10 | 34.4-69.1, median 38.6 | 34.5-57.4, median 39.1 |
| All | 35 | 34.4-69.1, median 41.9, 5 over 50 | 34.1-57.4, median 40.2, 2 over 50 |

All 70 runs passed. The median does not move; the change removes the
tail in which the handoff joined the publication. A sampled run of B
(47.1 ms gap) shows the longest turn holding the publication and overview
painting with no `complete_initial_epoch_handoff` sample in it.

With the handoff in its own turn, the longest gap is the publication
alone. That turn is still 35-50 ms on Linux and 40-80 ms in a Windows
suite: half the target. Cutting it further means splitting the first
publication (conversation adoption and the overview) over turns, which is
a design change, not a fix for this build.

## Verification

| Where | Check | Result |
|---|---|---|
| Ubuntu 26.04 WSL2, GCC 15.2 Release, scratch tree `f54a64f11` plus this branch's four commits | `ctest --preset qualification-release -j 4` over 35 rows: `application_worker_executor`, `application_github_window_read_host`, `application_agent_queue_host`/`_handoff`, `application_logging`, `sqlite_workbench_settings_storage`, the four large-review rows above, and every row of the eleven converted courses (`agent_queue_*`, `returning_review_*`, `review_tour_composition_*`, `explain_file`, `agent_keep_action`, `feature_block_surfaces`, `unattachable_comment`, `suggest_change_*`, `ask_menu`, `tour_chat_queue_*`, `composed_drawer_fit_scale_*`) | 35/35 pass; `application_logging` printed each wait's `elapsed_ms` (515-6082) |
| Ubuntu, same tree | A/B of three large-review courses, 35 runs each | Above |
| macOS | `_coding-standard/scripts/format_check.py` (the `coding-format-check` script, clang-format 22.1.8) | Pass, 2808 files |
| macOS | `scripts/verify_test_waits.py` | `TEST_WAITS_OK` |
| macOS | `scripts/verify_documentation.py --root .` and `tests/scripts/verify_documentation_tests.py`, with this card's placeholders filled in a throwaway copy | `DOCUMENTATION_OK`; 88 tests OK |
| macOS | Build and run of the changed tests | Not run: the Mac had 2 GB free and an earlier dev build stopped with ENOSPC |
| Windows | Build of this branch | Not run; the Windows rows were diagnosed on the unchanged build 175 image |

## Status

Done. AC4 waits on the next 0.6.0 qualification.
