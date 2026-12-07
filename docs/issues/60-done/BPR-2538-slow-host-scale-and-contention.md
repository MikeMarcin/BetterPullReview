---
schema: "implement-rfc.card.v1"
id: "BPR-2538"
title: "Slow-host time scale for fixture start-up waits and a contention option for the suite runner"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC03", "AC06"]}
acceptance: [{"criterion":"AC03","outcome":"pass","revision":"6e5b190a3","evidence":{"kind":"command","detail":"Part owned here. Contention lives only in tests/support/contention_worker.py and scripts/run_test_suite.py; the time scale only in tests/support/wait_for_state.hpp (scaled_ms) and its test users. grep -rnE 'contention_worker|BPR_TEST_FONT_STRETCH|BPR_TEST_TIME_SCALE|font.setStretch' src: no hits. The tests-off binary check and both boundary gates are BPR-2542's closeout."}},{"criterion":"AC06","outcome":"pass","revision":"6e5b190a3","evidence":{"kind":"command","detail":"Part owned here (the runner records time scale and contention). python3 scripts/run_test_suite.py --preset dev --tests-regex '^application_personal_discovery_cli_public_path$' --contend 2 --time-scale 3 --jitter-seed 3 --output-dir <scratch>: exit 0, prints 'Hostile conditions: {\"time_scale\": 3.0, \"contend\": 2, \"jitter_seed\": 3, \"font_stretch\": null}'; selection.json and timings.json carry stress (timings adds worker_pids [14547, 14548]); ps finds neither pid after the run. tests/scripts/test_suite_runner_tests.py 43/43. The fixture QProcess waits now scale: the 11 rows of the changed end-to-end courses (release_update_transaction, application_release_maintenance_public_path, application_remembered_connection_restart, application_cpp_identifier_appearance, application_local_draft_{author,check,workflow}_desktop_public_path, application_local_draft_tour_draft_feedback_public_path, application_tour_chat_queue_{stop,whole_tour,local_draft}_public_path) pass 11/11 plain and 11/11 with BPR_TEST_TIME_SCALE=3. scripts/verify_test_waits.py: TEST_WAITS_OK 123 files, 282 hits."}}]
---

# BPR-2538: Slow-host time scale for fixture start-up waits and a contention option for the suite runner

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

`BPR_TEST_TIME_SCALE` (default 1, never shortening) multiplies the start-up waits fixtures use as well as every `wait_for_state` ceiling. `run_test_suite.py --contend N` starts N CPU- and fsync-heavy workers from `tests/support/` for the run and stops them by their own process IDs.

## Acceptance

- **AC03** (part): no contention code in a tests-off build (it lives only in `tests/support/` and the runner).
- **AC06** (part): the runner records time scale and contention.
