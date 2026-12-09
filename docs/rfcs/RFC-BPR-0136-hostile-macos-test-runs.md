---
id: "RFC-BPR-0136"
title: "macOS test runs are deliberately hostile, so cross-platform defects fail on the Mac first"
status: "Auto-Verified"
area: "BPR"
depends_on: ["RFC-BPR-0001"]
metadata: {"origin":"owner, 2026-12-06: \"Yes make the RFC\"","inspected_revision":"9e0f8c58d","open_questions":0,"decided":"owner, 2026-12-07: \"Accept all four\" (each open question as recommended)","baseline":"436a66cd931e6a47d74ffd540931e056ac7113b9","mandate":"owner, 2026-12-07: \"Accept all four\"; implement under the coordinator","adopted":"2026-12-07; cards BPR-2535 to BPR-2542"}
---

# macOS test runs are deliberately hostile, so cross-platform defects fail on the Mac first

The owner, 2026-12-06, approved drafting this RFC ("Yes make the RFC") after
the 0.5.5 release (builds 145–148) surfaced defects that macOS development
runs had passed and only Windows or Ubuntu release qualification caught.

Adopted 2026-12-07 after the owner decided every open question ("Accept all
four", [Decisions](#decisions)). Cards [[BPR-2535]] to [[BPR-2542]].

Observations below were read at `9e0f8c58d` unless a line says otherwise.

## Problem and grounded current behavior

### The 0.5.5 failures that macOS passed

- **A test raced a background save (Ubuntu).**
  `application_personal_discovery_cli_public_path`
  (`tests/end_to_end/personal_discovery_public_path_tests.cpp`) pressed the
  Home Reviewer and Any filters, each of which queues a preference store into
  `review-queue.sqlite3` on the effect worker. It then at once ran
  `BEGIN IMMEDIATE` on its own connection with no busy handler. macOS's commit
  always finished first; Ubuntu's FULL-synchronous commit did not, and the
  fixture got `SQLITE_BUSY`. Delaying the store 150 ms reproduced it on macOS.
  `9e0f8c58d` made the course wait for `QueueQuiescent` and
  `discovery().Quiescent` and gave the blocker a 5 s busy timeout. The product
  was right: its connections wait 2 s (`src/adapters/sqlite/src/sqlite_connection.cpp:314`).
- **A product defect hid behind timing (Ubuntu Debug).**
  `application_agent_queue_windows_public_path`: `agent_pending_list::present()`
  (`src/adapters/qt/src/agent_pending_list.cpp`) rebuilt cards from stored
  text, so another window's publication arriving while a message was edited
  discarded the typed text, and Save sent the old message. Fixed in
  `9e0f8c58d`; `qt_agent_pending_list_edit`
  (`tests/adapters_qt/agent_pending_list_edit_tests.cpp`) fails without it.
- **Layout budgets fit macOS text (Windows).** Six
  `qt_workbench_title_row_scale_*` / window-scale rows
  (`tests/adapters_qt/CMakeLists.txt`, the `bpr_title_row_scale` loop near
  line 1588; `tests/adapters_qt/workbench_window_tests.cpp`) fail at every
  scale on "at 1600 every mode keeps its name and key beside the long title".
  The likely cause is widths tuned to macOS font metrics; classification is
  still pending.
- **Fixed-time waits on a slow host (Windows Release).** On an HDD 80 rows
  failed, mostly app start-up timeouts; on NVMe, 12.

### What the tree has today

- Effects run on `bpr::app::worker_executor` (`src/app/src/worker_executor.cpp`)
  behind `application::effect_executor` (`src/application/include/bpr/application/port.hpp`);
  tests may substitute `manual_executor`
  (`src/application/include/bpr/application/manual_executor.hpp`). Nothing can
  delay a completion or a store on purpose.
- Fixture access and quiescence evidence (`QueueQuiescent`, `Quiescent`) live
  in `src/app/src/github_application_fixture_access.hpp` and
  `src/app/src/github_application/fixture_start_and_evidence.cpp`, under
  `BPR_BUILD_TESTING`.
- There is no shared wait helper. 94 test files mention `wait_for`; each
  end-to-end course defines its own with its own ceiling (15 s in
  `profile_multi_window_public_path_tests.cpp:73`, 60 s in
  `progressive_open_public_path_tests.cpp:84`, none in
  `local_comments_composition_public_path.cpp:59`). 317 test lines call
  `sleep_for`, `msleep` or `QThread::sleep`.
- Fixtures open their own SQLite connection and take a write lock in
  `tests/end_to_end/personal_discovery_public_path_tests.cpp`,
  `profile_multi_window_public_path_tests.cpp`,
  `profile_window_restart_public_path_tests.cpp` and
  `remembered_connection_restart_tests.cpp`.
- `scripts/run_test_suite.py` knows profiles `normal`, `debug-residual`,
  `heavy`, `comprehensive` and `risk-preflight` from
  `tests/release_test_profiles.json`; none changes timing or fonts.
- `src/adapters/qt/AGENTS.md` asks for incremental projection by stable
  identity and preserved expansion and selection, but says nothing of text a
  user is typing, a cursor or a scroll position across a rebuild.
- The app bundles a code font (`src/adapters/qt/src/bundled_code_font.cpp`);
  `tests/adapters_qt/windows_fonts_startup.cpp` exercises Windows fonts. No
  course lays out with a wider proportional font than the platform's.

## Proposed behavior and boundaries

The core is untouched. Every mechanism below is test-only: it compiles only
under `BPR_BUILD_TESTING`, lives in the host composition (`src/app/`) or
`tests/support/`, and a tests-off build carries none of it.

### Timing jitter

- A seeded jitter setting, read once at start-up from the environment
  (`BPR_TEST_JITTER_SEED`, `BPR_TEST_JITTER_MAX_MS`, default ceiling 200 ms),
  wraps the effect executor the composition hands the application hosts. It
  delays three points by a bounded pseudo-random amount: an effect's start on
  the worker, an effect's completion before it is posted back to the
  serialized completion lane, and each SQLite write transaction the SQLite
  adapter commits for the app (inserted at the host's store port, not inside
  `src/adapters/sqlite/`'s policy).
- Delays come from one seeded generator per lane, so the same seed and the
  same sequence of effects give the same delays. Interleavings with real
  threads can still differ; the seed narrows a failure, it does not promise a
  replay.
- The process prints `bpr-test-jitter: seed=<n> max_ms=<m>` at start; the
  suite runner copies it into the row's log and its failure summary, so a
  failing row reruns with the same seed.
- Jitter changes only when things happen, never what the core decides:
  completion order on the serialized lane is whatever the host already
  permits. A course that fails under jitter is either a test race or a real
  ordering defect; both are bugs.

### Wait on state, not time

- `tests/support/wait_for_state.hpp` becomes the one wait helper:
  `wait_for_state(condition, what, diagnose, ceiling)`. It spins the Qt event
  loop until the condition holds, fails naming `what` and running `diagnose`
  at the ceiling, and scales the ceiling by the slow-host factor below. The
  per-file `wait_for` copies in `tests/end_to_end/` move to it.
- Named conditions built on the existing fixture evidence go beside it:
  application hosts idle (no effect queued or running, completion lane
  empty), a named request completed, and a window presented. The first
  generalises `QueueQuiescent` / `Quiescent` to every host the composition
  owns.
- The rule, added to `tests/AGENTS.md`: after a UI action a test asserts or
  touches shared state (a store file, a lock, another window) only behind a
  state wait. A fixture that takes a SQLite lock waits for hosts idle first
  and sets a bounded busy timeout.
- A mechanical check in the Python test checks (beside
  `scripts/verify_test_network_isolation.py`) refuses, in `tests/`:
  `BEGIN IMMEDIATE` or `BEGIN EXCLUSIVE` in a file that never calls
  `sqlite3_busy_timeout`; a new `sleep_for` / `msleep` / `qWait` used as a
  wait; and a local `wait_for` definition. Existing hits are listed in a
  ratchet file that may only shrink.

### Presentation preserves what the user is holding

- `src/adapters/qt/AGENTS.md` gains a rule: a view that rebuilds widgets for
  a new presentation carries the user-owned transient state of the same
  stable identity into the rebuilt widget — editor text, cursor and
  selection, scroll position, and open/closed editing mode. Stored state
  replaces it only when the identity changed or the user committed or
  cancelled.
- A standard "present while editing" test pattern lives in
  `tests/support/` (modelled on `agent_pending_list_edit_tests.cpp`): open an
  editor, type, move the cursor and scroll, deliver an unrelated
  presentation, and assert all of it survived and that commit sends the typed
  text. Every Qt view that both rebuilds on `present()` and hosts an editor
  gets one such case.

### Wide-font layout

- Layout and scale courses (the title-row, settings and window-scale rows in
  `tests/adapters_qt/CMakeLists.txt`) also run with a test font wider than
  any platform default, loaded from `tests/fixtures/` through
  `QFontDatabase::addApplicationFont` and set as the application font. Rows
  are added as `_wide` variants of the existing scale loops; the macOS rows
  stay.
- A budget that passes on macOS but not with the wide font is a layout
  defect, not a font to tune around. The six Windows title-row failures are
  the first expected catch; their classification finishes under this RFC.

### Slow host

- `BPR_TEST_TIME_SCALE` (default 1) multiplies every `wait_for_state`
  ceiling and the start-up waits fixtures use. It never shortens a wait.
- A contention option, `run_test_suite.py --contend N`, starts N CPU- and
  fsync-heavy background workers (from `tests/support/`, stopped by their own
  process IDs) for the run's duration.
- Fixed sleeps used as waits are replaced by state waits with generous
  ceilings (default 60 s, scaled). The ceiling bounds a hang; it is not a
  speed requirement.

### Hostile gate profile and merge policy

- `tests/release_test_profiles.json` gains a profile `hostile` that selects
  the public-path and Qt layout rows and runs them with jitter on (a seed
  from the run, or `--jitter-seed`), the wide font for layout rows,
  `BPR_TEST_TIME_SCALE=3` and `--contend 2`. `run_test_suite.py --profile
  hostile` runs it on macOS; it needs no Windows or Ubuntu host.
- Policy, added to `tests/AGENTS.md` and `CONTRIBUTING.md`: before a feature
  merges, its own public-path course runs once under jitter, and once with
  the wide font if it lays anything out. The card's evidence names the seed.
- Debug timings stay nongating (`AGENTS.md`, owner 2026-10-26); a hostile
  run's failures are functional, not timing.

### Out of scope

- A small-stack gate for the architecture checker: RFC-BPR-0135 replaced the
  CMake checker that needed it.
- A pre-merge Windows/Ubuntu smoke lane: a separate decision.
- Where a release host keeps its build tree (HDD versus NVMe): to be recorded
  in `packaging/` guidance if wanted, not here.

## Acceptance criteria

- **AC01:** With the course's state wait from `9e0f8c58d` reverted, `application_personal_discovery_cli_public_path`
  fails under the `hostile` profile on macOS within ten seeds, and passes
  with the fix; the failing log names the seed and a rerun with it fails
  again.
- **AC02:** With `agent_pending_list.cpp`'s fix reverted, the present-while-editing
  pattern fails on macOS; with it, the pattern passes for every Qt view that
  rebuilds on `present()` and hosts an editor.
- **AC03:** A tests-off build contains no jitter, contention or test-font
  code (a symbol or string check on the binary), and `core_dependency_boundary`
  and `architecture_boundaries` pass unchanged.
- **AC04:** The test check refuses a staged test that takes a SQLite write
  lock without a busy timeout, a new fixed-sleep wait and a new local
  `wait_for`, and accepts the tree with its ratchet file.
- **AC05:** The `_wide` layout rows run on macOS and either pass or fail with
  a classified layout defect for each failing row; the six Windows title-row
  failures are classified.
- **AC06:** `run_test_suite.py --profile hostile` runs on macOS and passes on
  the tree after this RFC, with a record of its seed, time scale and
  contention.
- **AC07:** `src/adapters/qt/AGENTS.md`, `tests/AGENTS.md` and
  `CONTRIBUTING.md` carry the rules above, and the documentation gate passes.

## Decisions

The owner, 2026-12-07, verbatim: "Accept all four". Each question that was
open is decided as its recommendation said:

1. **Hostile profile cost.** Every feature with a public-path course runs it
   under the `hostile` profile before it merges.
2. **Wide font source.** The platform font is stretched
   (`QFont::setStretch`); no font binary is committed.
3. **Ratchet or rewrite.** The 317 sleep lines and the local `wait_for`
   copies are ratcheted (the ratchet file may only shrink), and the
   end-to-end courses migrate to `wait_for_state` under this RFC.
4. **Jitter in plain dev runs.** Not on by default in `ctest --preset dev`;
   revisit after a release with the profile.

The wide-font paragraph above ("loaded from `tests/fixtures/` through
`QFontDatabase::addApplicationFont`") is read with decision 2: the `_wide`
rows stretch the platform's application font instead.

## Cards

| Card | Slice | Criteria |
|---|---|---|
| [[BPR-2535]] | `wait_for_state`, named conditions, end-to-end migration | AC01, AC06 |
| [[BPR-2536]] | Mechanical test check and ratchet | AC04 |
| [[BPR-2537]] | Seeded jitter in the test composition | AC01, AC03 |
| [[BPR-2538]] | Slow-host time scale and contention | AC03, AC06 |
| [[BPR-2539]] | Present-while-editing pattern and Qt rule | AC02, AC07 |
| [[BPR-2540]] | Wide-font `_wide` rows; the six Windows title-row failures | AC05 |
| [[BPR-2541]] | `hostile` profile and merge policy | AC06, AC07 |
| [[BPR-2542]] | Closeout | AC01 to AC07 |
