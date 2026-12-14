---
schema: "implement-rfc.card.v1"
id: "BPR-2228"
title: "The setup-destination course's code-font tab-width check fails intermittently under parallel load"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac"]
metadata: {"kind":"test-flake","found_by":"BPR-2216 regression run, 2026-11-16","reservation":"docs/issues/_reservations/BPR-2228--BPR-2228--7e08cabb0315.json","related_cards":["BPR-2216"]}
acceptance: [{"criterion": "BPR-2228:cause. The failure is reproduced under parallel load and its cause recorded", "outcome": "pass", "revision": "f022b34c7", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: tab width, cause recorded 2026-12-07 (appearance stores refused for want of a request slot, fixed in 0a7515ace); the course binary run four at a time under hostile conditions (jitter seed per run, BPR_TEST_TIME_SCALE=3, two contention workers, account_setup_public_path beside it, shared-Mac load 35-85) failed 4 of 36 runs on 8bf8b2ca8 at 'the setup's Continue adds the server durably', each with the setup back at choosing_server, Request 1 and SavedServerIntents 0: prepare_enterprise_server refused the add while the queue still restored."}}, {"criterion": "BPR-2228:fixed. The product applies what the check waits for before reporting it done; twenty loaded runs beside other GUI courses pass", "outcome": "pass", "revision": "f022b34c7", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: 24 of 24 loaded runs of setup_destination_public_path, four at a time beside account_setup_public_path under the same hostile conditions, pass (the tab width checks included, as in the 32 runs on 8bf8b2ca8 that reached them). The course holds the queue restore with the new BeforeQueueRestore gate and presses Continue during it: with the old refusal restored it fails at 'Continue while the queue restores is held as adding the server, not refused'; with f022b34c7 it passes. application_review_round_trip_composition_contract (passed whole over 25bf40bc7; production app manifest resealed to 986ff2c1 over 427003420) and architecture_boundaries pass; format.py clean on the 7 touched C++ files."}}]
---

# BPR-2228: The setup-destination course's code-font tab-width check fails intermittently under parallel load

## Observed

`application_setup_destination_public_path` failed once, Debug, on the lane
`claude/v0-5-0-prerelease-targets-52265d` at `648aa4f30`, while it ran in a
`ctest -j4` batch with eight other composed GUI courses on a loaded machine:

```
PROGRESSIVE_OVERVIEW first_useful_ms=23 terminal_ms=50 course=recorded_cli_first_file_page_gate
FAILED: composed source layout uses the selected code-font tab width, not Qt's default
```

## Not caused by BPR-2216

Run alone, the course passed on the same tree with BPR-2216's product
changes removed (`c41707298` and `648aa4f30` reversed in the working tree),
and passed four times out of four with them in place. Each run measured
13.5 px against 13.5 px expected (monospace 9 pt, width 4) on all three
source panes. The failure needs a reproduction under load.

## Change already made

The check's failure message now names the pane, width, measured and expected
tab stops and the font, so the next failure says what it saw
(`verify_composed_code_metrics`, BPR-2216's commit).

## Acceptance

- **BPR-2228:cause.** The failure is reproduced under parallel load and its
  cause recorded (a font or appearance gesture racing the check, or a product
  ordering problem).
- **BPR-2228:fixed.** The course waits for the condition it checks, or the
  product applies the tab width before it reports the gesture done; twenty
  runs under `ctest -j4` beside other GUI courses pass.

## Round 2026-11-17: reproduced, cause narrowed, not fixed

Left in Backlog: neither acceptance item is met.

- Lane HEAD failed every run, alone, before reaching the tab check: the
  course waited for "Provisional metadata", which [[BPR-2216]] round 4
  (`e5e50701f`) took out of the overview summary. Fixed in `7ffff2638`, as
  `qt_composed_github` was in [[BPR-2240]].
- Reproduced by running the course binary directly eight (or four) at a
  time beside `ctest -j4` loops of other composed GUI courses (load averages
  13 to 86). Across 256 untraced runs: the tab check failed 6 times and a
  second check, "accepted exact setup opens the recorded pull request",
  failed 12 times (once more in a serial `ctest` repeat of 20). `ctest -j4` of the course itself, 20 runs beside that
  load, passed 20 of 20, which is the original acceptance wording but not
  evidence of a fix.
- **Tab width.** Every miss is the third start in the course (the remounted
  recovery after the progressive-overview step), never the first two. All
  four panes stop at 6.75 px against 13.5 px expected (monospace 9 pt): a
  width of 2, the first width the course's gestures chose (2, 8, then 4).
  Settings in that window shows 2 as well, so the host's restored record is
  2; it is not a presentation lag (waiting 15 s changed nothing). Traced
  runs (a temporary print of every adopt, store and load in
  `appearance_preferences_application_host`) wrote 4 last every time, and
  the second start loaded 4; tracing also stopped the miss from appearing in
  156 runs, so the writer of the 2 is not yet seen. One loss path found and
  tested but not shown to be this one: `shutdown_now()` cancels a settings
  store still queued on `AppearanceEffects` (which also runs syntax
  classification), so a setting chosen just before the profile closes can
  be lost; letting the newest store run at shutdown (red/green in
  `application_appearance_host`) did not stop the miss (2 of 40), so it was
  not committed.
- **Accepted setup.** Every miss is the Enterprise half: after the final
  `connect_native`, the session stays "No GitHub host is connected." with
  the account setup visible at `choosing_server`, Connect enabled and no
  account made (`AccountFactoryCalls` 0). Waiting for Connect to be enabled
  and for no connection to be establishing before pressing it made it rarer
  but did not stop it, so that wait was not kept.
- The course now prints both states when it misses (`7ffff2638`).

Next: find who adopts a width of 2 on the third start without changing the
timing (for example, record adopts in memory and print them only on a
miss), and follow the Enterprise connect gesture after a replaced target.

## Round 2026-12-07: cause found and fixed in the host; load acceptance not run

Left in Backlog: `BPR-2228:fixed` still needs its twenty loaded runs, and the
owner stopped the round before they ran.

- **Cause (tab width).** `appearance_preferences_application_host` bounds
  outstanding requests at 8 (`appearance_host_limits::OutstandingRequests`),
  and a superseded store keeps its slot until its terminal comes back. The
  course's gestures (2, 8, 4, then four modes, each `apply_appearance_gesture`
  up to four adoptions) come faster than a loaded, jittered effect lane runs
  them, so the slots fill. `submit_settings_store` then retired the live store
  (stop requested) *before* `reserve` failed, published `host_failure`, and
  submitted nothing: every choice after the last store that ran was lost, and
  the next start read width 2. The in-memory settings stayed right, which is
  why the second start's checks passed and only the remount missed.
- **Reproduced.** The unfixed host with a temporary print on that refusal, run
  8 at a time with `BPR_TEST_JITTER_SEED` on the loaded shared Mac, printed
  `store refused: 8 outstanding, tab width 4` within the first batch
  (seed 1122336599). That run still passed its checks, so the print shows the
  refusal happening under load; a miss caused by it was not captured before
  the round stopped.
- **Fixed (`0a7515ace`).** A store with no slot waits (`StoreDeferred`) and
  is submitted when a terminal frees one, writing the record as it is then;
  the store it would supersede finishes meanwhile. Shutdown lets the newest
  live store write instead of cancelling it (the loss path the 2026-11-17
  round found), and a store failing while closing still clears `durable()`.
  `application_appearance_host`:
  `test_shutdown_keeps_the_newest_queued_store` (red on the old host:
  "the superseded store does not write; the newest does") and
  `test_a_store_without_a_slot_waits_and_writes_the_last_choice`; the suite
  passes.
- **Not done.** Twenty `ctest -j4` runs of
  `application_setup_destination_public_path` beside other composed GUI
  courses on the fixed build. The "accepted exact setup opens the recorded
  pull request" miss (Enterprise `connect_native`) was not looked at; it has
  a different cause.

## Round 2026-12-10: the load acceptance, and a second cause fixed

- **Load harness.** The course binary run four at a time under the
  RFC-BPR-0136 hostile conditions (a fresh `BPR_TEST_JITTER_SEED` per run,
  `BPR_TEST_TIME_SCALE=3`, two `tests/support/contention_worker.py`
  workers) beside `account_setup_public_path` (and, in the first batch,
  `profile_startup_public_path`) restarted in a loop, on the shared Mac
  while four other implementers built (load averages 35 to 85). The course
  is `bpr_serial_gui`, so `ctest -j4` alone never overlaps it with another
  GUI course; running the binary directly is what puts it beside them.
- **Tab width holds.** On 8bf8b2ca8 (which carries `0a7515ace`), 36 loaded
  runs: the 32 that reached the code-metrics checks passed every one; none
  missed. The
  appearance-store cause found on 2026-12-07 is the one this card was
  opened for, and its fix stands.
- **Second cause: the Enterprise server add.** The same loaded runs failed
  the other 4 times, earlier in the course (the Enterprise half runs before
  the CLI course that checks tab widths), at "the setup's Continue adds the
  server durably, without restart" (3 of 25 in one batch, 1 of 11 in the
  other). A
  temporary description on the miss showed the same state every time: the
  setup back at `choosing_server` with no problem, `Request` 1, and the
  queue host asked for no saved-server change (`SavedServerIntents` 0).
  `prepare_enterprise_server` answered at once, with no profile, whenever
  the profile's queue had not finished restoring (`SetupQueueReady` false):
  the setup said the server was unavailable, and the pasted link's own
  setup then began again over it, so the reviewer's Continue was lost. A
  loaded start leaves the queue restoring past the first gestures.
- **Fixed.** The account setup's add now waits for the queue as a pasted
  link's Add server and continue already did (`configure`): the request is
  kept (`AccountSetupServerRequest`) and submitted by
  `submit_account_setup_server`, at once when the queue is ready or from
  `synchronize_setup_servers` when it becomes ready. A queue that fails
  still answers it failed (`settle_account_setup_server(true)`). While it
  waits the setup shows "Adding …" (`preparing_server`), which a pasted
  link's begin leaves alone.
- **Deterministic regression.** A test-only gate before the queue restore
  reads its store (`github_public_path_fixture_options::BeforeQueueRestore`,
  run by the tests-on `refusable_queue_store`) holds the Enterprise course's
  queue until after Continue. The course asserts the queue is still
  restoring, that Continue leaves the setup at `preparing_server` with no
  problem, then releases the queue and waits for the second server card.
  With the old refusal restored the course fails at "Continue while the
  queue restores is held as adding the server, not refused"; with the fix
  it passes.
- **Load acceptance on the fix.** 24 runs, four at a time, beside
  `account_setup_public_path` under the same conditions: 24 passed, 0
  failed. Measured on the change as first committed (`c50dcd7cb`, over
  8bf8b2ca8); it lands rebased onto 427003420 as `f022b34c7`. Rebased
  onto 25bf40bc7 (the same change), the course passed alone, and
  `python3 scripts/run_test_suite.py --preset dev --tests-regex
  '^application_(setup_destination|refused_first_read|account_setup)_public_path$'
  --jitter-seed 2670017191 --time-scale 3 --contend 2 --jobs 4` passed all
  three rows, as did `application_review_round_trip_composition_contract`
  and `architecture_boundaries`. Over 427003420 only the manifest digest
  was recomputed; that tree was not rebuilt.
- Not looked at: the "accepted exact setup opens the recorded pull
  request" miss the 2026-11-17 round saw. It did not recur in these 60
  loaded runs.
