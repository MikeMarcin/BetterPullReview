---
schema: "implement-rfc.card.v1"
id: "BPR-2670"
title: "A signal that interrupts opening Downloads makes diagnostic export treat Downloads as unavailable"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 181 (source a88e9282b), macOS Release qualification","related_cards":["BPR-1722","BPR-1725"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"A diagnostic build (not committed) traced the course's own folder check step by step, with no retry. Under concurrent runs it caught open(~/Downloads) failing with errno 4 (EINTR), while the canonical path, lstat, mode and access checks around it all passed. That is the reported failure: the course's own check chose Documents or home while the chooser was in Downloads."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"Before the fix, about 250 concurrent runs (8 or 12 copies side by side) failed 4 times with the reported assertion, and refused Downloads 4 more times in runs whose next check passed. With the fix, 60 of 60 concurrent diagnostic runs passed, including one in which the unretried trace hit EINTR in the same check. The final build passed 24 of 24 concurrent runs (two rounds of 12) and 3 of 3 runs through ctest."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"coding-format-check (clang-format 22.1.8), sqlite_release_maintenance_files, test_waits_contract, application_composition_source_contract and application_review_round_trip_composition_contract pass."}}]
---

# BPR-2670: Interrupted opens of Downloads made diagnostic export skip it

## Finding

`application_release_maintenance_public_path` failed once in the 0.6.0
build 181 macOS Release qualification with:

`FAILED: composed chooser explicitly starts in admitted OS folder despite
cwd/history`

It passed 3 of 3 times when rerun alone.

The course opens the save chooser and then runs the product's folder
choice (`resolve_diagnostic_export_directory`) again to see where the
chooser should be. Running 8 or 12 copies side by side reproduced the
failure 4 times in about 250 runs. Every time, the chooser was in `~/Downloads`
(correct), but the course's own second check returned `~/Documents` or
home. Checked again straight afterwards, all three folders passed.

A step-by-step trace of the check caught it. Opening `~/Downloads`
(`open(O_DIRECTORY | O_NOFOLLOW)` in `admit_output_directory`) failed with
`EINTR`, while every other step passed. Only Downloads and Documents ever
failed, never home. On macOS those two folders are privacy-protected, so
opening them can wait on the system's privacy check, and a signal that
arrives during that wait interrupts the call. The course's desktop starts
child processes, so signals reach it all the time.

`admit_output_directory` read any failed `open` as a refusal. So the
course was not the only thing at risk. The product makes the same check
before it opens the chooser, and an interrupted open there would start the
chooser in Documents or home instead of Downloads. If all three opens were
interrupted, it would report that no user folder is available. The
export's write, which creates its temporary file in the chosen folder,
also failed on `EINTR`.

## Change

`src/adapters/sqlite/src/release_maintenance_files.cpp` now repeats a call
that fails with `EINTR` (`uninterrupted`) in three places that touch the
user's chosen folder:

- the folder `open` in `admit_output_directory`;
- its `faccessat` write check;
- the `openat` that creates the export's temporary file.

An interrupted call did nothing, so repeating it changes no outcome. Every
other failure is still a refusal, exactly as before. Opens inside the
application data root are unchanged.

The course is unchanged. Its assertion is sound: the product's choice and
the course's own check now agree.

## Evidence

macOS (Apple silicon), dev preset (Debug), this branch, load average
around 20 to 26 from other agents' builds:

- Before the fix: about 250 concurrent runs failed 4 times with the
  reported assertion, and refused Downloads 4 more times in runs whose
  next check passed. The step trace then printed
  `PREFAIL /Users/jaeger/Downloads[open:4]`.
- With the fix and the trace (not committed): 60 of 60 concurrent runs
  passed. One run's unretried trace still hit `open:4` in the same check,
  and the product's retried check chose Downloads.
- Final build: 24 of 24 concurrent runs and 3 of 3 runs through `ctest`
  passed.
- `coding-format-check`, `sqlite_release_maintenance_files`,
  `test_waits_contract`, `application_composition_source_contract` and
  `application_review_round_trip_composition_contract` pass.

`src/app` is unchanged, so the composition contract's app digest needs no
reseal.
