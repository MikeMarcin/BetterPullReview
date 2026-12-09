---
schema: "implement-rfc.card.v1"
id: "BPR-2582"
title: "Tour publication push: the stop opens its file at the pushed head (Windows flake)"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"kind": "defect", "reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2582: Tour publication push: the stop opens its file at the pushed head (Windows flake)

## Finding

`application_review_tour_publication_push` failed "the stop opens its file at the pushed head" in one of two full Windows Release suites; it passed in the other and directly in BPR-2215. The evidence says nothing more.

## Acceptance

- The course prints which file and head the stop opened on failure; the cause is found and fixed; two full Windows suites pass.

## Cause

The course refreshes the pull request onto its pushed head, waits until the
tour has observed that head, and presses the third stop's place in the tour's
tab. RFC-BPR-0133 defers a place pressed while the refresh settles
(`DeferredTourSource`) and opens it from `observe_tab_changes` once
`epoch_settling()` is false.

`epoch_settling()` treated the window as settled when the workbench listed
files and the epoch's status was `ready`. But the epoch adopts the accepted
pull request on a later turn of its own (`epoch_application_host::accept`
offers it to an actor). In that gap the epoch is still `ready` on the
earlier head, and the workbench may already list the new head's files. A
deferred place resumed in the gap opened `secondary.cpp` at the earlier head
`d590bd57`. The file's tab then held that pair, and in some runs the window
stayed on it for the rest of the course (displayed, at the earlier head,
more than 60 s at time scale 3). In others it reloaded at the pushed head,
late. On a loaded Windows suite either outcome misses the course's 20 s
budget.

Reproduced on macOS with `BPR_TEST_JITTER_SEED`, `BPR_TEST_JITTER_MAX_MS=400`
and `BPR_TEST_TIME_SCALE=3`, eight courses at once. A temporary trace in
`navigate_tour_source` printed `revision=d590 handoff=c8a8 front=1 settling=0
nav=1 accepted-right=d590` on the resumed press: the epoch had not yet
adopted the handoff's head.

## Change

- `src/app/src/github_application/window_tours.cpp`: `epoch_settling()` is
  also true while the epoch is `inactive`, `ready` or `maintaining` and its
  `AcceptedRevision` head is not the last accepted handoff's head. Failed,
  unavailable and cancelled stay not settling, as before. Only the tour's
  deferral reads `epoch_settling()`.
- `tests/end_to_end/review_tour_publication_public_path.cpp`: the push
  course fails at once with "the stop opens its file at the earlier head"
  when the press brings a file's tab in front at any head but the pushed
  one. On any miss it prints `tour-push-opened:` with the wanted file and
  head, the file and head the press first opened, the active tab, the
  publication and whether it is displayed, the selected file, the epoch's
  accepted head, and the pending comparison, tab and load flags.
- Production app manifest digest resealed in
  `tests/end_to_end/application_review_round_trip_composition_contract.cmake`.

## Verification on macOS (arm64, dev preset)

The jittered runs below are 96 courses each, eight at once, run directly
(`test_review_tour_publication_public_path push`, offscreen) with
`BPR_TEST_JITTER_MAX_MS=400 BPR_TEST_TIME_SCALE=3` and seeds 400 to 495 or
500 to 595.

| Build | Seeds | Result |
|---|---|---|
| Unfixed app, new course check (negative control) | 400–495 | 16/96 fail "the stop opens its file at the earlier head", each `first-opened=secondary.cpp@d590bd57…` |
| Fixed | 400–495 | 94/96; no run opened the earlier head. Two misses while an application build and `architecture_boundaries` ran beside them: seed 437 at the earlier "installed Git/cache produces exact selected file", seed 480 at this check with the pushed head opened and its load still running. Both seeds pass when replayed alone |
| Fixed | 500–595 | 96/96 |

- `scripts/run_test_suite.py --preset dev --tests-regex
  '^application_review_tour_publication_push$' --jitter-seed 2582
  --time-scale 3 --contend 2`: passed (29.89 s); report `stress.jitter_seed`
  2582.
- `ctest --preset dev`: all 14 `application_review_tour_publication_*`
  rows, `application_review_round_trip_composition_contract`,
  `architecture_boundaries`, and the courses that press a stop's place
  (`application_review_tour_composition_public_path`, `_scale_125`,
  `_scale_200`, `application_review_tour_cold_import_public_path`, `_link_`,
  `_others_draft_`, `_page_home_`, `application_review_tour_writing`,
  `_writing_wrapper`, `application_local_draft_tour_desktop_public_path`)
  pass.
- `coding-format-check` passes; clang-tidy 22 on the two changed translation
  units; `scripts/verify_documentation.py` passes.

## Status

Waiting on the Windows station. The fix and the diagnostic are done and
verified on macOS. This station is a Mac, so the acceptance's two full
Windows suites have not been run. Remaining: run two consecutive full
Windows Release suites containing this change and record
`application_review_tour_publication_push`'s result in each, plus any
`tour-push-opened:` line.
