---
schema: "implement-rfc.card.v1"
id: "BPR-2701"
title: "Windows Release build 190: twenty-four qualification failures from a Git cache-lock race, three limits set too tight and a stalling host"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["win"]
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 190 Windows qualification-release (a422ed86f): 24 failures; each of those rows passed in build 188 (99aaa0d3d, no difference under src/) on the same PC","related_cards":["BPR-0974","BPR-1040","BPR-1104","BPR-2699"],"release_tree_action":"None for source. Run qualification again on an idle PC; see 'What still blocks a clean run'"}
acceptance: [{"criterion":"AC1: each of build 190's 24 Windows Release failures is classified from a measurement on Windows","outcome":"pass","revision":"a422ed86f","evidence":{"kind":"command","detail":"Windows PC (i9-10900KF, MSVC 19.51, Qt 6.12.1), D:/bpr-fix-win190 at a422ed86f, Release, run_test_suite.py --preset windows-qualification-release --jobs 1 over the 24 rows, three rounds: every row except the two agent-canary rows passed in all three rounds except one restoration failure (round 2). After Defender quarantined the canary at 19:32, the canary rows could not run again. Contended completions came from builds 183, 188 and 190's qualification logs. Windows event logs for 2026-12-20 09:20-09:35: Windows Update Store installs, System Restore points and VSS snapshots of C: at 09:26, LiveKernelEvent 1cc at 09:26:26."}},{"criterion":"AC2: the restoration course's epoch failure is traced to its cause and fixed","outcome":"pass","revision":"3613cdb4a","evidence":{"kind":"command","detail":"Diagnostic relay (8aa2b6597) under a parallel Debug build: epoch.failed epoch_stage=cache_open failure_domain=cache failure=lock_unavailable. Lock open instrumented on the PC only: 7 of 180 seed-phase runs saw ERROR_SHARING_VIOLATION with no Restart Manager holder, and the open succeeded 5 ms later; 180/180 runs passed. git_cache_contract with the new scanner-handle check failed on the unchanged adapter ('the cache opens once the scanner's read handle closes') and passed with the fix (34.8 s and 31.7 s). application_profile_window_review_restoration_public_path passed 4 of 4 with the fix (257, 308, 333, 256 s)."}},{"criterion":"AC3: the three limits that were set below the platform's own runs are rebased by the run-budget rule and pass","outcome":"pass","revision":"1ea55e949","evidence":{"kind":"command","detail":"Windows, D:/bpr-fix-win190 with the branch's sources (CR-stripped SHA-256 identical): ctest --show-only=json-v1 gives TIMEOUT 120 for sqlite_review_submission_recovery_storage and 240 for application_agent_invocation_native_pinned_contract; the loop's other courses keep 90. sqlite_review_submission_recovery_storage passed 3/3 (5.3, 5.5, 5.3 s) and native_pinned 1/1 (25.3 s). Before the change, application_large_review_active_work ran 33 times alone, giving active_close_quiescence 107.8-179.8 ms with 3 runs over 150. With the 270 ms limit it passed 3/3 (117.3, 124.3, 125.9 ms)."}},{"criterion":"AC4: the changes keep the tree's gates","outcome":"pass","revision":"1ea55e949","evidence":{"kind":"command","detail":"clang-format 22.1.8 (_coding-standard/scripts/format.py) left all four changed C++ files unchanged. python3 scripts/verify_documentation.py --root . printed DOCUMENTATION_OK, and tests/scripts/command_correctness_registry_tests.py passed. The cache-lock and limit changes are Windows-only code. The restoration relay is portable C++ and was compiled with MSVC only; no macOS build was run."}}]
---

# BPR-2701: Windows Release build 190 qualification failures

## What is wrong

Windows Release qualification of release 0.6.0 build 190 (a422ed86f) failed
24 rows. Each of them passed in build 188 (99aaa0d3d) on the same PC, and
macOS and Ubuntu 190 passed. Between 188 and 190 nothing under `src/`
changed; BPR-2699 and BPR-2700 changed only tests and documentation.

The qualification runs first the 14 rows that failed in earlier
qualifications, four at a time. Ten of them failed between 09:22 and 09:32
local time. The other 14 failures came in the full pass that followed,
which finished at 11:32.

## How each failure was classified

Each of the 24 rows ran alone three times in a separate clone at the same
commit (`D:/bpr-fix-win190`, Release, `run_test_suite.py --jobs 1`).

| Row | In build 190 | Alone, three runs |
|---|---|---|
| `sqlite_review_submission_recovery_storage` | Timeout 30 s | 5.1, 5.1, 5.2 s |
| `application_agent_invocation_native_pinned_contract` | Timeout 90 s | 31.0, 24.1, 23.8 s |
| `application_agent_finding_codex_found_contract` | startup terminal not reached | see the Defender section |
| `application_agent_chat_anchored_continuation_contract` | startup terminal not reached | 9.2 s, then see the Defender section |
| `application_review_tour_publication_manual` | failed at 22.5 s | 14.9, 15.0, 15.1 s |
| `application_review_tour_publication_maintenance` | failed at 82.4 s | 12.6, 12.2, 12.3 s |
| `application_agent_queue_restart_public_path` | "the profile owner starts" | 19.4, 18.9 s, and pass |
| `application_prompt_facts_public_path` | startup terminal not reached | 5.0, 4.8 s, and pass |
| `application_queue_composition_contract` | queue seed failed | 30.3, 28.6, 29.5 s |
| `application_uiforetw_selected_diff_contract` | capture process timed out | 102.9, 97.0, 99.1 s |
| `application_large_review_benchmark` | `fixture_connect_input_gap` 2335 ms, row 326 s | 7.3, 6.4, 6.3 s |
| `application_large_review_active_work` | `active_close_quiescence` 158 > 150 ms | 9.6, 9.4, 9.8 s |
| `application_native_notification_attended_contract` | failed at 76 s | 41.8, 39.8, 44.3 s |
| `application_workbench_composition_contract` | failed at 111 s | 31.9, 31.0, 31.8 s |
| `application_review_ledger_composition_contract` (RUN_SERIAL) | failed at 129 s | 53.0, 53.0, 49.4 s |
| `application_review_round_trip_composition_contract` | failed at 72 s | 21.0, 21.1, 20.5 s |
| `application_defect_composition_contract` (RUN_SERIAL) | failed at 133 s | 53.9, 56.6, 57.8 s |
| `application_windows_title_row` (RUN_SERIAL) | Timeout 60 s | 3.4, 1.8, 1.8 s |
| `application_release_maintenance_public_path` (RUN_SERIAL) | Timeout 90 s | 13.0, 10.9, 10.8 s |
| `application_profile_window_review_restoration_public_path` | reading epoch failed | pass 255.6 s, **fail**, pass 257.8 s |
| `application_rate_limit_render_recovery` (RUN_SERIAL) | failed | 25.6, 24.7, 25.9 s |
| `application_active_changed_scaling` (RUN_SERIAL) | failed | 28.2, 25.4, 30.1 s |
| `application_update_from_target_public_path` (RUN_SERIAL) | Timeout 180 s | 3.0, 2.7, 2.8 s |
| `application_unattachable_comment_public_path` (RUN_SERIAL) | Timeout 240 s | 14.9, 14.2, 14.2 s |

The 21 other rows passed in all three runs alone. Of those:

- two were cut off by budgets that were too short;
- one missed a Windows timing limit that had been set from a single run;
- the other 18 failed because the host stalled.

The restoration course failed once alone, and that failure is a product
defect. The two agent-canary rows also failed from host stalls in build 190.
Once Defender quarantined their canary in the fix clone (below), they could
not run there again: `application_agent_chat_anchored_continuation_contract`
had passed once alone first, and `application_agent_finding_codex_found_contract`
never got a clean run.

## Causes

### A cache-lock race in the Git cache (restoration course)

`application_profile_window_review_restoration_public_path` failed in
build 190 with `reading-epoch-failure row=1 status=8 ... Review history could
not be updated`, and once in three runs alone. In both cases the failing
phase was a two-window seed phase (`auth-seed` or `auth-tab-gesture-seed`),
and the failure came in the second window, the one that opens pull request
18 after pull request 17. Those two phases were repeated in fresh private
roots with the course's new diagnostic relay (below). On an idle PC all 24
runs passed. Three loops ran side by side with a Debug build of the same
tree; 4 of their 180 runs failed:

- Two were this failure.
- The other two stood in `committing` (status 3) past the 60 s wait while
  the build started, a host stall.

The application's diagnostic log names the failure:

```
"event":"epoch.failed","epoch_stage":"cache_open","failure_domain":"cache","failure":"lock_unavailable"
```

The cache lock is an exclusive open of
`locks/v1/<cache>.lock`: `flock(LOCK_EX | LOCK_NB)` on POSIX and
`CreateFileW` with share mode 0 on Windows. Both windows share one profile
epoch actor, so the process never opens the lock twice at once. On POSIX
nothing else can take that lock. On Windows any handle open on the file
makes the exclusive open fail, and a real-time scanner opens a file just
after its last holder closes it. BPR-1040 found the same thing for Git pack
spools, and `bpr::platform::retry_while_held` is the answer it gave.

For a measurement on the PC, the lock open was instrumented to retry and to
report each failure with its error and the Restart Manager's list of
holders. The instrumentation was not committed. Under the same load (three
loops beside the Debug build), all 180 seed-phase runs passed, and the first
open failed 7 times. Every time:

- the error was ERROR_SHARING_VIOLATION (32);
- the Restart Manager listed no process, so not this one either;
- the second attempt, 5 ms later, succeeded.

```
cache-lock-instrument: first-error=32 attempts=2 final=0 rm=0 needed=0
```

### Two budgets sized below the contended run (2 rows)

Both rows run in the failure-first batch beside three other courses. The
run-budget rule in `docs/development/build-and-test-reference.md` treats a
contended completion as the stronger evidence.

- `sqlite_review_submission_recovery_storage` takes 5.1 s alone. Contended,
  it completed in 19.0, 20.2 and 19.3 s (builds 183, 188 and 190's first
  tree), against a 30 s TIMEOUT. Build 190's release tree cut it at 30 s.
  The new budget is 120 s.
- `application_agent_invocation_native_pinned_contract` takes 24 to 31 s
  alone. Contended, it completed in 67.6, 64.5 and 64.0 s, against the
  90 s that its loop gives every course. Build 190 cut it at 90 s. The new
  budget, for that course only, is 240 s. The shorter courses of the loop
  take at most 38 s and keep 90 s.

### A Windows timing limit set from one run (active work)

`application_large_review_active_work` failed at `active_close_quiescence`
158.0 ms against Windows' 150 ms limit. That limit came from one run of
98.854 ms at 682ea1392 (Qt 6.11.2). At a422ed86f, 33 runs alone on the
same PC (Qt 6.12.1) measured 107.8 to 179.8 ms, median 121.4. Three of
those runs were over 150 ms, so the row fails alone too, about one run in
eleven. The row already runs RUN_SERIAL, so its isolation was right; the
limit was not. The benchmark's own rule for a platform limit is the highest
optimized observation plus half, and the new limit, 270 ms, follows it.

### A stalling host (18 rows, and the two canary rows)

Each of these rows passed in all three runs alone, mostly in a small
fraction of the time it was allowed. The failures in the suite were stalls,
not slow work:

- Nine of them are RUN_SERIAL, so CTest ran them with nothing else from the
  suite beside them. `application_unattachable_comment_public_path` (14 s
  alone) timed out at 240 s. `application_update_from_target_public_path`
  (3 s) timed out at 180 s. `application_windows_title_row` (2 to 3 s) timed
  out at 60 s.
- Courses failed with "startup terminal" not reached in 60 s, process
  timeouts with no output, and `QTemporaryDir: Unable to remove`.
- Per-row medians across 188 and 190 are the same. The failures are outliers
  that ran 45 to 80 s longer, for example `cpp_identifier_appearance`
  (10 s to 60 s), and `qt_quiet_buttons` (normally 0.7 s), which timed out
  at 120 s in build 190's first tree.

The failure-first batch (09:22 to 09:32) overlapped servicing on the PC. At
09:26 Windows Update downloaded and installed two Store packages (one failed,
0x80073D02). Each install took a System Restore point and a Volume Shadow
Copy snapshot of C:, where the courses' temporary directories are. At
09:26:26 the kernel wrote a `LiveKernelEvent 1cc` (a resource held past its
timeout) live dump. Build 188's release stage ran overnight with no
servicing and one such dump, at 03:44. The PC also carries steady load that
the suite does not account for:

- Two `sshd` processes, running since 2026-12-15, each keep a full core
  busy.
- Defender's `MsMpEng` uses 0.5 to 1.3 cores.
- The 1cc live dumps recur several times a day.
- The build tree is on D:, a 7,200 rpm disk, and the defragmenter there
  cancels itself every two hours.

`application_large_review_benchmark`'s `fixture_connect_input_gap` of
2335 ms came from a row that took 326 s, against 7 s alone. It ran right
after `application_composition_contract`, which builds a nested
eight-job tree. That was a host stall, not a budget.

### Defender quarantined the agent-finding canary in the fix clone

On 2026-12-20 between 19:32:45 and 19:33:28, Defender detected
`Trojan:Win32/Bearfoos.A!ml` and quarantined
`better_pull_review_agent_finding_canary.exe` in the fix clone's build tree.
It also quarantined the copy `application_agent_finding_codex_found_contract`
makes at `<temp>/better_pull_review_agent_finding_composition_public_path-*/data/codex-search/codex.exe`.
From then on, the 11 registrations that launch that canary cannot run in
that tree (`agent-finding-composition-failure:codex-search-copy The system
cannot find the file specified`). The release tree's canary, built
2026-12-20 05:46, has no detection in the last six days.

The policy from BPR-0974 rules out restoring the sample, adding an
exclusion, or renaming around the detection, so nothing here works around
it. The detection is on a test image, and it can recur in any tree. The
owner has to decide what to do about it.

## Fix

- `src/adapters/git/src/installed_git_cache.cpp`: on Windows, the cache
  lock's exclusive open goes through `bpr::platform::retry_while_held`
  (sharing and lock violations, at most about 1.3 s). A lock that another
  holder keeps still answers `lock_unavailable`, about 1.3 s later than
  before.
- `tests/git_contract/git_cache_contract_tests.cpp` (Windows): a
  scanner-like read handle stays open on a released lock for 60 ms, and the
  next open must succeed. Without the fix it fails ("the cache opens once
  the scanner's read handle closes").
- `tests/end_to_end/profile_window_review_restoration_public_path_tests.cpp`:
  when the "reading epoch ready" wait expires, the course relays the last 40
  unusual or epoch-stage records from the application's sanitized diagnostic
  log. It prints only after the existing deadline. The course's
  command-correctness registry entry was already stale at HEAD, so its
  schedule (exclusive) does not change.
- `tests/sqlite_contract/CMakeLists.txt`:
  `sqlite_review_submission_recovery_storage` TIMEOUT 30 → 120.
- `tests/end_to_end/CMakeLists.txt`:
  `application_agent_invocation_native_pinned_contract` TIMEOUT 90 → 240.
- `tests/end_to_end/large_review_benchmark.cpp`: Windows
  `PlatformActiveCloseQuiescenceLimitMs` 150 → 270. macOS (100) and Linux
  (160) are unchanged.

## What still blocks a clean run

- Run Windows qualification on an idle PC: overnight, with Windows Update
  paused for the run and nobody using the desktop. The two `sshd` processes
  that have each held a core since 2026-12-15 are not this work's to stop.
  Stopping them is the owner's decision.
- The canary detection above needs the owner's decision under BPR-0974.
- The Debug stage of build 190 was interrupted at 18:01 local time, at test
  1166 of 1209. It needs a rerun. Before the interruption, 39 rows had
  failed:
  - `application_large_review_history_session_race` was the row running
    when the stage was interrupted.
  - 36 were timeouts or "startup terminal" misses of the same kind as
    Release, for example `qt_drawer_surfaces_fit_scale_{100,125,200}` at
    300 s and `application_logging` at 30 s. Debug on this PC has
    always been noisy: builds 183, 188 and 190's first tree had 26, 125 and
    88 failures. These rows were not rerun alone here: the fix clone's
    Debug build was stopped to keep the PC quiet for the Release
    measurements.
  - `quill_logging` failed `no producer's record is refused because another
    producer was recording` in Debug in builds 188, 190's first tree and
    190, and passed in every Release run. Six producers contend for a
    `std::timed_mutex` with a 50 ms turn (`producer_turn`, BPR-2630). The
    likely cause is that Debug formatting makes a turn run out, but that
    was not measured here. If so, it is a timing-sensitive assertion in a
    Debug course, which does not block the release; its failure is kept.
  - `rfc0016_production_course_security` failed once with `WinError 5`
    renaming its staging directory in the AppContainer temporary
    directory. It passed in the five other Debug and Release runs. The
    runner is digest-frozen ("must not be edited"), so it was left as it
    is.
