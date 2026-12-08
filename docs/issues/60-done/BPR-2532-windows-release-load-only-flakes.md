---
schema: "implement-rfc.card.v1"
id: "BPR-2532"
title: "Three Windows Release courses fail only under suite load"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2532: Three Windows Release courses fail only under suite load

## Finding

In the build 151 Windows Release suite these failed once each and passed
3/3 in solo serial reruns:

- `application_private_review_native`
- `application_agent_suggestion_range_public_path`
- `application_drafted_tour_publication_github-com`

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Acceptance

- Read each failing message in the Release qualification log and record it
  here.
- For each, find the unchecked wait, fixed settle or shared resource that
  load exposes (compare [[BPR-2350]]'s unchecked lookup) and fix it.
- Each passes in two consecutive full Windows Release suites.

## The failing messages

Read over `ssh aito-main-win` from
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`
(UTF-16). The suite ran 1092 tests; the solo reruns in
`rerun151\release\ctest.log` passed each in 6–7 s.

- `application_private_review_native`, 96.98 s:
  `COURSE_MODALITY_STALLED:wanted=Review waited_ms=5014 wait_cap_ms=5000 waits=245 modality=Review host_modality=Review centre=comparison offered=comparison,files_drawer,conversations_drawer ... outstanding_requests=1`,
  then `PRIVATE_REVIEW_COURSE_FAILED phase=seed stage=2 reason=condition_timeout`.
- `application_drafted_tour_publication_github-com`, 40.24 s:
  `drafted-tour-publication:github-com:fail: the setup offers Check it works on the fixture agent`.
- `application_agent_suggestion_range_public_path`, 57.50 s:
  `suggestion-range: Check it works passes on the fixture codex`,
  `agent-panel: No agent invocation`, `turns: 0`.

All three passed in the Debug qualification of the same build (31.28,
12.20 and 11.92 s).

## Causes and changes

**Private review: a five-second modality bound timed the pull request's
load.** The course opens the pull request and presses Review on the next
tick, while it loads. `enter_course_modality` answers `entered` only when
the window and host agree and no workbench host request is outstanding, and
fails, stickily, five seconds after the press. At the bound everything
agreed and every needed surface was shown; one host request was still in
flight. The five seconds was written for "a modality change and the drawer
store behind it", but a press during loading also waits for the load and the
first diff read the press overlapped. Once failed, the step never looked
again, so the course sat out its 90 s budget.
`src/app/src/github_application/fixture_course_modality.cpp` now keeps five
seconds for a window and host that disagree and, when they agree with only
host work outstanding, waits up to thirty seconds from the same press
(`course_modality_host_work_wait`; no restart). The stall line then says
`waiting_for=host_work`. Documented in the access header and
`docs/verification/fixture-catalog.md`. The file is in the production app
manifest, so the composition contract's pin is resealed with this card.

**Drafted tour: a fixed 15-second settle, then a wait for a button that could
not appear.** A Fixture agent session checks by itself ([[BPR-2177]]). The
course gave that check 15 s, then opened the setup and waited 20 s for
Check. Under load the session's check was still running: while it runs the
setup offers Stop, and once it passes it needs no Check, so the wait could
only time out (40.24 s = startup + 15 + 20).

**Suggestion range: a 45-second wait that ignored how the check ended.** The
course pressed Check and waited 45 s for Ready. A Codex check runs status
and version, each allowed 15 s (`agent_status_timeout_milliseconds`); one
that times out fails the check, and readiness then never comes, so the wait
ran out without saying why. The log has no row states, so which row failed
is not known.

Both courses now use `tests/end_to_end/agent_setup_ready.hpp`
(`e2e::finish_agent_setup`): every wait ends on what the setup shows. A
running check is waited for; Check is pressed when offered (for a session,
only after a failed check); a failed check is printed with its rows,
failures and detail and pressed again, at most three presses; the budget,
120 s, only bounds a setup that never settles. A check that fails every
time still fails, naming its rows. The same copied `agent_ready` remains in
other courses (returning review, explain file, keep action, ask menu and
others) which did not fail here; they can adopt the helper when touched.

## Verification on macOS (arm64, dev preset, load average 46–52)

- `ctest --preset dev -R` over `application_private_review_native`, `_file`,
  `application_drafted_tour_publication_github-com` and `_ghes`,
  `application_agent_suggestion_range_public_path` and
  `application_review_round_trip_composition_contract` (manifest pin
  resealed): 6/6 pass (22.58, 29.49, 10.57, 6.04, 10.60, 17.84 s).
- The four course rows with `-j 4 --repeat until-fail:3`: 12/12 pass. No
  `agent-setup:` retry line or `waiting_for=host_work` line appeared, so the
  load these runs reached did not exercise the new branches; they are
  reasoned from the Windows messages above, not reproduced.
- clang-format 22 on the five C++ files; clang-tidy 22 on the three
  translation units passes; `scripts/verify_documentation.py` passes.

## Status

Fix landed on the lane; the acceptance's two consecutive full Windows
Release suites are not run (this station is a Mac). Remaining: run two full
Windows Release suites on JaegAW containing this change, and record the
three rows' results, plus any `agent-setup:` retry line or
`waiting_for=host_work` line they print.

### Windows round (2026-12-07): the suites did not start

The station checkout `C:\bpr-winev\source` was cloned from a release
checkout, so its `origin` named a local path. Two `windows-qualification-release`
suites were queued at 8b8f4e596 (main `0604cdd84` plus this lane's test-only
changes). Both stopped at the tooling preflight: `documentation_structure`
refused with "project identity mismatch: origin does not name configured
repository 'BetterPullReview'", and 1113 tests did not run. Logs:
`C:\bpr-winev\evidence\suite1-plan6-preflight\suite\preflight.log` and
`suite2-plan6-preflight`.

`origin` is now set to the project URL. A run on that checkout also needs
`.agents\skills\cpp-architecture-rules`, which is present there as a
junction to the pinned payload in `C:\bpr-winev\skills\`. The owner ended
the round before the suites were run again. Remaining work is unchanged: two
consecutive full Windows Release suites, with the three rows' results and
any `agent-setup:` or `waiting_for=host_work` line.

## Windows verification (2026-12-08): two consecutive full Release suites

Station JaegAW over `ssh aito-main-win`, checkout `C:\bpr-winev\source` at
`428692134` (main `6aed7acd3`, containing this card's changes, plus one
test-only commit that lets the Insights agents test compile under MSVC),
fresh `windows-dev` tree, `windows-qualification-release`, run by an
interactive scheduled task owned by the run: `scripts/run_test_suite.py
--preset windows-qualification-release --profile comprehensive --jobs 4`,
twice in a row (`C:\bpr-winev\evidence\suite1-9\`, `suite2-9\`). Each
admitted 1133/1133 rows; preflight passed 3/3 both times.

| Row | Suite 1 | Suite 2 |
|---|---|---|
| `application_private_review_native` | Passed, 21.88 s | Passed, 23.95 s |
| `application_agent_suggestion_range_public_path` | Passed, 14.29 s | Passed, 11.77 s |
| `application_drafted_tour_publication_github-com` | Passed, 17.17 s | Passed, 13.00 s |

No `waiting_for=host_work` and no `COURSE_MODALITY_STALLED` line was printed;
the only `agent-setup:` lines were `agent-setup:already-ready` (three in
suite 1's junit, six in suite 2's full log, from courses that found the
setup already checked). So neither new branch was exercised by this load,
and none of the three rows failed. The acceptance is met.

Not this card's rows: each suite failed other rows (11 and 13 of 1121); they
are listed in [[BPR-2525]]'s 2026-12-08 section and were reported for
carding.

Station setup found on the way: the `.agents\skills\cpp-architecture-rules`
junction made `architecture_boundaries` refuse ("not deployed") because the
network-isolated test cannot follow it; a plain copy of the pinned payload
passes (9.48 s). `implement-rfc` was also replaced by a copy.
