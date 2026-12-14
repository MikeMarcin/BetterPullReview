---
schema: "implement-rfc.card.v1"
id: "BPR-2583"
title: "Composition source contract times out on Windows"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json","origin":"full Windows suites on 2026-12-08, recorded on BPR-2525","milestone_plan":{"id":"bpr-2582-windows-release-suites","path":"docs/rfcs/plans/bpr-2582-windows-release-suites/milestone-plan.json"}}
acceptance: [{"criterion":"AC1. Measured solo and under load on Windows; the work is reduced so the row fits its 180 s limit","outcome":"pass","revision":"eea2c4dd7","evidence":{"kind":"command","path":"tests/end_to_end/composition_contract_tests.py","detail":"Windows station JaegAW over SSH, MSVC 14.51 cl, the row's seven methods run by its own command (python composition_contract_tests.py --cmake --cxx cl.exe ...). Before (8bf8b2ca8): solo 101.4 s; four copies at once 99.2-99.9 s; twelve copies at once 134.0-139.1 s. After (eea2c4dd7): solo 35.5 s twice; four copies at once 47.2-48.6 s; twelve copies at once (48 compilers on 20 logical processors) 113.4-124.1 s. All passed. The 2026-12-08 suites measured the row at 158.9 s and at the 180 s timeout. macOS (dev, sandboxed command, load average about 60): passes in 53 s. The limit stays 180 s."}},{"criterion":"Two full Windows Release suites pass","outcome":"pass","revision":"25c87de7a1079bfe1574a3d427e985b3ece72130","evidence":{"kind":"command","detail":"JaegAW, directFull7 and directFull12 at 25c87de7a. Both comprehensive Release runs passed 1,185 of 1,185 with zero skips. application_composition_source_contract passed in 63.93 s and 62.95 s. The timeout remains 180 seconds."}}]
---

# BPR-2583: Composition source contract times out on Windows

## Finding

`application_composition_source_contract` timed out at 180 s in one full Windows Release suite.

## Acceptance

- AC1. Measured solo and in the suite on Windows; the time limit is raised with the measurement recorded, or the work is reduced.
- AC2. Two full Windows suites pass.

## Cause

The row is a Python `unittest` suite (`tests/end_to_end/composition_contract_tests.py`),
not a CMake script. Fifteen of its checks are language-seal snippets, each compiled
syntax-only against the application headers in its own compiler process, and they ran
one after another. MSVC spends 5.5 to 7.8 s on one such check on the station (an empty
translation unit takes 0.03 s and `<vector>`, `<string>` and `<chrono>` 1.2 s; the rest is
the application and core headers). The three compiling tests took 43.4, 21.2 and 15.3 s
of the 101 s solo run; the asynchronous mutation inventory's twelve `cmake -P` checks
took 10.1 s. A full suite stretched that to 158.9 s in one run and past 180 s in the other.

## Change

A test's snippets now compile four at a time (`compile_snippets`,
`SNIPPET_COMPILE_JOBS`), and the inventory's `cmake -P` checks run the same way. Every
result is collected before the first assertion, so the snippets, the assertions and
their order are unchanged, and no child outlives the temporary root. The per-child
bound for these children rose from 30 s to 120 s
(`SIDE_BY_SIDE_CHILD_TIMEOUT_SECONDS`): on a Mac at load average 65 one header parse among
four took more than 30 s. It still names a hung child; the row's 180 s bounds the work.

## Evidence

Station JaegAW (`ssh aito-main-win`), Windows 11 x64, MSVC 14.51.36231, Python 3.14.
The row's methods run by its own command without the network sandbox, from a plain clone
of the commit, with no build tree: none of these methods reads one.

| Run | Before (8bf8b2ca8) | After (eea2c4dd7) |
|---|---|---|
| Solo | 101.4 s | 35.5 s, 35.5 s |
| Four copies at once | 99.2-99.9 s | 47.2-48.6 s |
| Twelve copies at once | 134.0-139.1 s | 113.4-124.1 s |

Twelve copies of the new row run 48 compilers on 20 logical processors, so they gain least
there; every run passed. After the change the slowest method solo is 13.3 s.

macOS, the row's sandboxed command from the dev tree at a load average near 60: passes
in 53 s. `tests/scripts/test_suite_runner_tests.py`, which loads the module, passes.

Logs: `C:\bpr-winev\a2583\evidence\` (`solo1`, `after-solo1`, `after-solo2`,
`before-load4-*`, `after-load4-*`, `before-load12-*`, `after-load12-*`).

## Waiting on

AC2 needs two full Windows suites, and those need a signed-in desktop on the station:
nobody is signed in, so the sandboxed and Qt rows cannot start over SSH. Once the owner
signs in, an agent runs `scripts/run_test_suite.py --profile comprehensive` twice and
records this row's time from each `timings.json`.

## Direct Windows checks on 2026-12-13

The signed-in session became available after the earlier report. I checked
the selection, preflight, manifest, timings and JUnit results under
`C:\bpr-winev\suites-run1` and `suites-run2`. Both were comprehensive
four-job Windows Release runs on JaegAW at `a0479832c`. Each started all
1,172 selected tests including the three preflight checks.

`application_composition_source_contract` passed in **52.3325 and 55.4819 seconds**.
Both suites exited 8, with 22 and 24 failed tests respectively. The row
passed twice. Two passing full suites are still owed. The earlier station
sign-in request is superseded.

### Complete suite at `8b9101d79` on 2026-12-13

On JaegAW I checked the hashes for the manifest, selection, preflight,
timings, exit record and JUnit in
`C:\bpr-winev\direct2526-d6224c89f8\directFull1`. The four-job
comprehensive Windows Release run completed in 7,151.98 seconds. Its
three preflight checks and 1,182 CTest results matched all 1,185
selected names, with zero skips. `application_composition_source_contract`
passed in **73.4375 seconds**. The suite exited 8 with 1,168
passes and 17 failures. The two successful suites are still pending.

### Second Windows Release suite on 2026-12-13

On JaegAW at `e32a7c3a0`, `application_composition_source_contract`
passed in 73.31 seconds. The four-job `directFull2` result was 1,174
passes, 11 failures and zero skips. The 1,182 JUnit results and three
preflight checks matched the selection. See [[BPR-2582]] for the seven
serial repeats and [[BPR-2526]] for the timing failures. The same
contract passed again in 67.42 seconds in the 15-test `directFixed2`
selection at `fb6e5676b`. Neither run qualifies as a complete pass.

### Third direct Windows Release suite on 2026-12-13

The source contract passed again on JaegAW in 62.92 s, at fb6e5676b.
I matched directFull3 timings, selection and JUnit results. The complete
suite failed four of 1,185 checks, with no skips. See [[BPR-2526]] and
[[BPR-2582]]. This gives no full-suite pass.

### Fourth direct Windows Release suite on 2026-12-13

On JaegAW, `directFull4` at `99c61987a` passed
`application_composition_source_contract` in 67.39 s. The separate
`application_composition_contract` failed in its tests-off build.
[[BPR-2582]] records all eight failures and the corrections. The two
complete passing suites are still outstanding.

### Fifth direct Windows Release suite on 2026-12-13

The `application_composition_source_contract` row passed in 61.31 s on
JaegAW at `d42b2b745`. The full `directFull5` run still failed three
rows. Two were appearance timings on [[BPR-2526]]. The third was
`native_release_contract`. The cold configuration read the option list
before `BPR_BUILD_LIVE_FEEDBACK_COURSE` was declared. A warm cache
already held its default. `34aa6accf` moves the declaration before the
observation. The release contract and 20 focused local checks passed.
Both full passing suites are still required.

### Sixth direct Windows Release suite on 2026-12-13

At `8e2279243` on JaegAW, `application_composition_source_contract`
passed in 62.22 s and `native_release_contract` passed in 76.35 s.
Seven other rows failed. [[BPR-2526]] records the results and the
checker repair. The full `directFull6` run earns no suite credit.

### Windows Release verification on 2026-12-14

On JaegAW, `directFull7` and `directFull12` at `25c87de7a` each passed
all 1,185 checks with zero skips. I matched the comprehensive selection
and manifest to the timings, the three preliminary checks and all
1,182 JUnit results per run. The runs took 4,732.65 s and 4,707.97 s.

`application_composition_source_contract` passed in
63.93 s and 62.95 s. The timeout remains 180 seconds.

The intervening suites passed this row. None counts as a full
pass. Counts include all three preliminary checks. No test skipped.

| Run | Row (s) | Passed of 1,185 | Failures |
|---|---|---|---|
| `directFull8` | 63.58 | 1,184 | `application_profile_window_review_restoration_public_path` |
| `directFull9` | 64.25 | 1,184 | `application_first_tab_comparison` |
| `directFull10` | 63.79 | 1,183 | `git_process_contract`, `git_cache_contract` |
| `directFull11` | 60.66 | 1,184 | `application_feedback_response_across_windows_public_path` |

[[BPR-2582]] records the individual reruns and remaining uncertainty.
