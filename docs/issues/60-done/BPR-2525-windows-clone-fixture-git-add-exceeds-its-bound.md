---
schema: "implement-rfc.card.v1"
id: "BPR-2525"
title: "The 20,000-file clone fixture's git add exceeds its 120 s bound on Windows"
status: "Done"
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

## Suite and Ubuntu evidence (2026-12-08): closed

Station JaegAW over `ssh aito-main-win`, checkout `C:\bpr-winev\source` at
`428692134` (main `6aed7acd3` plus one test-only commit that lets the
Insights agents test compile under MSVC), fresh `windows-dev` tree.

| Run | Result | Elapsed | `LINKED_CLONE_FIXTURE` | Log |
|---|---|---|---|---|
| Windows Release, comprehensive suite 1 (`--jobs 4`) | Passed | 205.85 s | `files=20002:ms=48577` | `C:\bpr-winev\evidence\suite1-9\suite\junit.xml` |
| Windows Release, comprehensive suite 2, run next | Passed | 205.68 s | `files=20002:ms=47161` | `C:\bpr-winev\evidence\lasttest-before-dbgflaky2.log` |
| Windows Debug, solo (`ctest --preset windows-dev -R "^git_process_contract$" -j 1`) | Passed | 221.54 s | `files=20002:ms=49060` | `C:\bpr-winev\evidence\dbgrows9\lasttest-1.log` |
| WSL Ubuntu 26.04 on the same PC, `dev` (Debug, GCC 15.2), `ctest --preset dev -R "^git_process_contract$"` | Passed | 52.74 s | `files=20002:ms=4746` | `C:\bpr-winev\evidence\wsl2525\` |

Release checkout lines in the suites:
`LINKED_CLONE_CHECKOUT:files=20003:seeded_ms=10769:...:full_ms=10466` and
`seeded_ms=10124:...:full_ms=10420`. The fixture uses about 48 s of its
120 s bound in the suite, as it did solo (51 s). The Ubuntu row ran at
`2e772e84f` (the same test source) while the Windows tree compiled beside
it. With the earlier solo Release (213.70 s) and Debug (247.42 s) rows and
the macOS row, every acceptance row has passed.

### Other rows that failed in these suites (not this card's)

Reported to the coordinator for carding; recorded here so the round's
suite results are complete. Suite 1 failed 11 of 1121 rows, suite 2 failed
13 (the comprehensive suite admitted 1133/1133 both times):

- Both suites: `contained_temporary_usage_contract`
  (`tests/scripts/verify_test_waits_tests.py:24` and
  `tests/support/contention_worker.py:31` call `tempfile.mkdtemp`; also fails
  on macOS), `test_waits_contract` (the same `mkdtemp` lands in the
  AppContainer temp and is refused, WinError 5), `python_floor_contract`
  (`No module named 'board_model'`; also fails in a macOS worktree),
  `qualification_case_inventory_contract` ("Workbench case inventory source
  identity is stale"; also fails on macOS), `test_network_isolation_manifest`
  (`application_review_tour_cli_ordinary_reconnect` is pinned "unmeasured
  (registered on macOS)"), `qt_agent_setup_view` ("folder: commit did not
  send the typed text: C:\clones"), `qt_profiles_settings_panel` ("Pull
  Request carries the window menu's own commands, on their keys, in the
  window menu's own order"), `application_agent_invocation_composition_contract`
  (agent invocation seed failed), `application_large_review_responsiveness`
  (`composition_startup_render` 1022.6 > 1000.0 ms in suite 2),
  `application_insights_public_path` ("and one for the scratch folders,
  measured whole").
- Suite 1 only: `application_composition_source_contract` (timeout, 180 s).
- Suite 2 only: `application_agent_finding_dif_context_contract`
  (`dif-showed-comparison`), `application_review_tour_publication_push`
  ("the stop opens its file at the pushed head"),
  `application_large_review_launch` (startup render 1150.5 > 1000.0 ms; also
  failed in build 151).

### Rerun of the fixed rows (2026-12-08)

The rows fixed in `d61d84d2d..0e7dfd3d3` after these suites, rerun on the same
station (JaegAW, `ssh aito-main-win`) in a fresh `windows-dev` tree built as
`windows-qualification-release` (Release), from an Interactive Limited
scheduled task, at main `41a34fe0b` plus test-only commits for
[[BPR-1448]] and [[BPR-1462]] (which the source-scanning contracts read too):
`ctest --preset windows-qualification-release -R "^(contained_temporary_usage_contract|test_waits_contract|python_floor_contract|qualification_case_inventory_contract|qt_profiles_settings_panel|qt_agent_setup_view|application_agent_invocation_composition_contract|application_insights_public_path)$" -j 1`.

| Row | Result |
|---|---|
| `contained_temporary_usage_contract` | Passed, 10.01 s |
| `test_waits_contract` | Passed, 7.38 s |
| `python_floor_contract` | Passed, 2.56 s |
| `qualification_case_inventory_contract` | Passed, 0.24 s |
| `qt_agent_setup_view` | Passed, 2.34 s |
| `qt_profiles_settings_panel` | Passed, 1.00 s |
| `application_agent_invocation_composition_contract` | Passed, 18.42 s |
| `application_insights_public_path` | Passed, 2.73 s |

8 of 8 pass (`C:\bpr-winev\a49\evidence\rows2525\ctest-1.log`).
`test_network_isolation_manifest` is [[BPR-2580]]'s and is recorded there. The
timing rows (`application_large_review_responsiveness`,
`application_large_review_launch`) and the suite-only failures
(`application_composition_source_contract`,
`application_agent_finding_dif_context_contract`,
`application_review_tour_publication_push`) were not in this rerun.
