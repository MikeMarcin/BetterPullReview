---
schema: "implement-rfc.card.v1"
id: "BPR-2525"
title: "The 20,000-file clone fixture's git add exceeds its 120 s bound on Windows"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2525: The 20,000-file clone fixture's git add exceeds its 120 s bound on Windows

## Finding

`git_process_contract` fails on Windows in Release and Debug, consistently,
solo reruns included: `run_clone_git`'s 20,000-file `git add` does not finish
inside `waitForFinished(120000)`, so "the clone fixture's Git succeeds"
(`tests/git_contract/git_process_contract_tests.cpp`, about line 4625) fails.
In Debug the whole test then reaches its 430 s CTest timeout.

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Acceptance

- The clone fixture is built within a bound that holds on the Windows station
  (fewer files where the contract allows, a bulk index write such as
  `git update-index --index-info`, or a measured per-platform bound), without
  weakening what the contract checks.
- `git_process_contract` passes in Windows Release and Debug, solo and in the
  suite, and still passes on macOS and Ubuntu.

## Progress

2026-12-07, on a lane off `main` b18714f69.

- Cause: the fixture made both commits with `git add -A` and `git commit`, so
  the first `add` wrote 20,002 loose objects, each a temporary file and a
  rename. On the Windows station that is what ran past the 120 s bound.
- Fix (test only, `run_linked_clone_checkout_contract` in
  `tests/git_contract/git_process_contract_tests.cpp`): the base's files are
  written to disk as before, and both commits are written by one
  `git fast-import` into one pack (the head changes `module7/source3.cpp` and
  adds `module9/added.cpp`, as before, on `refs/heads/pull-request`; the
  clone's branch stays at the base). `git read-tree` of the base and the
  existing `update-index -q --refresh` make the index current; a new check
  requires `status --porcelain --untracked-files=all` to be empty. No `add`,
  `commit`, `branch` or `reset --hard` remains, so the base is never
  rewritten. The contract's checks are unchanged. The fixture now prints
  `LINKED_CLONE_FIXTURE:files=20002:ms=…`.
- macOS (dev, Debug): `ctest --preset dev -R git_process_contract` passed,
  232 s; `LINKED_CLONE_FIXTURE:files=20002:ms=9919`, the other
  `LINKED_CLONE_*` lines and checks as before.

Remaining before Done, which needs the Windows station: `git_process_contract`
passing in Windows Release and Debug, solo and in the suite, with the
`LINKED_CLONE_FIXTURE` time recorded; Ubuntu passing. Not run: the per-file
refresh still hashes 20,002 files on Windows (it did before this change too),
and the Debug row's 430 s timeout also covers the workspace materializations,
which this change does not touch.

## Windows evidence (2026-12-07)

Windows station JaegAW, `windows-dev` tree (Visual Studio 18 2026, MSVC
14.51) built from `001daaa52` (`main` `0604cdd84` plus test-only logging in
two unrelated courses), run in the owner's interactive session through a
scheduled task, solo
(`ctest --preset <preset> -R "^(…|git_process_contract|…)$" -j 1`):

| Configuration | Result | Elapsed | `LINKED_CLONE_FIXTURE` |
|---|---|---|---|
| Release (`windows-qualification-release`) | Passed | 213.70 s | `files=20002:ms=51291` |
| Debug (`windows-dev`) | Passed | 247.42 s | `files=20002:ms=52085` |

The fixture now takes about 52 s of its 120 s bound on Windows, and the
Debug row ends at 247 s of its 430 s timeout. Release
`LINKED_CLONE_CHECKOUT:files=20003:seeded_ms=13601:seeded_written=20008:full_ms=11512:full_written=20008`.
Logs: `C:\bpr-winev\evidence\relrows\ctest-1.log` with its full output
`C:\bpr-winev\evidence\lasttest-before-dbgrows.log` (Release), and
`C:\bpr-winev\evidence\dbgrows\ctest-1.log` with
`dbgrows\lasttest-1.log` (Debug).

Still open:
- The row in a full Windows suite. The 2026-12-07 suites stopped at
  preflight (see [[BPR-2532]]), and the owner ended the round before a
  rerun.
- The row on Ubuntu.
