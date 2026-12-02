---
schema: "implement-rfc.card.v1"
id: "BPR-2461"
title: "Draft Tour sizes its stop count to the change"
status: "Done"
rfcs: []
depends_on: ["BPR-1900", "BPR-2141"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":false,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"8657ed2ff","reservation":"docs/issues/_reservations/BPR-2461--BPR-2461--1151ecc61b58.json","origin":"owner, 2026-12-01: \"The built-in draft tour creates too many stops for small PRs. 11 stops on 4 changed files with basic changes to each is just too much.\""}
acceptance: []
---

# BPR-2461: Draft Tour sizes its stop count to the change

Owner, 2026-12-01: "The built-in draft tour creates too many stops for small
PRs. 11 stops on 4 changed files with basic changes to each is just too much."

## Outcome

- Core (`core::tour_stop_budget_for`) sizes a stop budget from the change:
  weight = files + hunks / 2 + changed lines / 50; target = smallest n with
  n * n >= weight (1..10); cap = target + max(1, target / 2), at most 12.
  `core::measure_tour_change_file` counts `@@` hunks and `+`/`-` lines of a
  GitHub patch; a file without a patch is one hunk.
- Draft Tour's request states "about N, never more than CAP", one stop per
  idea, related edits merged, trivial changes skipped, fewer richer stops
  (`core::tour_stop_budget_guidance`); its "At most" rule uses the cap
  instead of the fixed 12.
- Conservative enforcement: an answer past the cap keeps every stop; the
  proposal carries `BudgetNote` (`core::note_tour_stop_budget`), shown as one
  quiet line under the proposal ("11 stops for 4 files: Draft Tour aims for
  about 3. Discard the stops a reviewer can skip, or ask the tour chat to
  merge them.").
- The pr-tour skill carries no stop-count guidance (outlines are offered only
  when asked), so it is unchanged.

## Acceptance

- [x] Budget function, patch measurement, guidance and note tested in
  `tests/core/tour_agent_session_tests.cpp`.
- [x] Composed prompt tested in `tests/application/agent_launch_tests.cpp`.
- [x] Core tests (`core_tour_agent_session`) pass in the core-only preset;
  clang-tidy passes on the changed core units.
- [x] Note line shown and hidden in `tests/adapters_qt/tour_agent_session_view_tests.cpp`.
- [x] Dev preset, merged with main: application_agent_launch,
  application_tour_agent_conversation, qt_tour_agent_session_view,
  fixture_agent_answers, application_review_tour_composition_public_path and
  qt_workbench_window_scale_100 pass; clang-tidy passes on the changed units.
- [x] Documented in `docs/architecture/review-tours.md`.
