---
schema: "implement-rfc.card.v1"
id: "BPR-2581"
title: "Dif comparison clip is recorded when it starts, not polled"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows","mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2581: Dif comparison clip is recorded when it starts, not polled

## Finding

`application_agent_finding_dif_context_contract` failed `dif-showed-comparison` in one Windows suite: `agent_finding_composition_public_path.cpp:689` polls the frame for the one-shot `compare_glance` clip (about 1 s), so a loaded run can miss it (evidence `0:1:1:1:1:1:0`).

## Acceptance

- The course records the clip when the Dif starts it, and passes under `--profile hostile` and in two full Windows suites.

## Fix

The Dif now records each clip when it starts it.
`dif_widget_statistics::StartedClips` holds one bit per clip index, set in
`dif_widget::play` and in Home's automatic start, and `dif_widget::started`
reads it. The `dif-context` course no longer samples `current_frame()` for
the glance: choosing the AI tools cues `compare_glance` synchronously, and
after the corner placement settles the course reads
`dif->started(compare_glance)`. A station that spends the glance's second
settling the corner still sees it. The record outlives the clip and is not
cleared by a context reset; a refused cue records nothing.

`qt_dif_runtime` covers it: a refused cue records no start, a started
`compare_glance` is recorded and `consider` is not, the record survives
`reset_contextual`, and Home records its greeting.

## Verification (macOS, dev preset)

- `ctest --preset dev -R '^(qt_dif_runtime|application_agent_finding_dif_context_contract)$'`:
  both pass.
- `scripts/run_test_suite.py --preset dev --tests-regex
  '^(application_agent_finding_dif_context_contract|qt_dif_runtime)$'
  --jitter-seed {2581,2582,2583} --time-scale 3 --contend 2` (the hostile
  profile's conditions; its own regex, `public_path|^qt_.*_scale_`, does not
  select this `_contract` row): all three seeds pass (dif-context 27.2 s,
  24.0 s, 23.5 s).
- `ctest --preset dev -R '^application_agent_finding'`: the 14 courses of
  `agent_finding_composition_public_path` pass.
  (`application_agent_finding_protocol` is a separate binary not built in
  this tree.)
- `coding-format-check`, clang-tidy 22 on the three changed translation
  units, `scripts/verify_test_waits.py` and `scripts/verify_documentation.py`
  pass.

## Status

Waiting on the Windows station. The fix is done and verified on macOS. This
station is a Mac, so the acceptance's two full Windows suites have not been
run. Remaining: run two full Windows suites containing this change and record
`application_agent_finding_dif_context_contract`'s result in each.
