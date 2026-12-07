---
schema: "implement-rfc.card.v1"
id: "BPR-2535"
title: "One state-wait helper and named conditions; the end-to-end courses migrate to it"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC01", "AC06"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"efdb52d3b","evidence":{"kind":"command","detail":"personal_discovery_public_path_tests.cpp takes its SQLite lock behind wait_for_state on QueueQuiescent && discovery().Quiescent && github_application_fixture_access::busy_host_lane(*owner).empty() (hosts idle). BPR_TEST_JITTER_SEED=N ctest --preset dev -R '^application_personal_discovery_cli_public_path$' for N=1..10: all exit 0 (macOS dev tree); with the wait disabled seeds 3 and 5 fail (see BPR-2537). The 83 ctest rows over the 55 migrated end-to-end executables, without jitter: 83/83 pass (ctest --preset dev -R <rows> -j 4; application_terminal_diagnostics first refused for an unbuilt driver, passed once test_terminal_diagnostics was built)."}},{"criterion":"AC06","outcome":"pass","revision":"efdb52d3b","evidence":{"kind":"observation","detail":"Part owned here: every wait_for_state overload passes its ceiling through scaled(), which multiplies by BPR_TEST_TIME_SCALE read as a number and never below 1, and the expiry message names the ceiling and the scale. The fixture start-up waits and the slow-host run belong to BPR-2538."}}]
---

# BPR-2535: One state-wait helper and named conditions; the end-to-end courses migrate to it

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Add `tests/support/wait_for_state.hpp`: `wait_for_state(condition, what, diagnose, ceiling)` spins the Qt event loop until the condition holds, fails naming `what` after running `diagnose` at the ceiling (default 60 s), and multiplies the ceiling by `BPR_TEST_TIME_SCALE` (never below 1).

Add named conditions on the existing fixture evidence under `BPR_BUILD_TESTING`: application hosts idle (every effect lane the profile owns idle and the completion lane empty), generalising `QueueQuiescent` / `Quiescent`.

Migrate the per-file `wait_for` copies in `tests/end_to_end/` to it (owner decision 3, 2026-12-07). The personal-discovery course's lock waits for hosts idle.

## Acceptance

- **AC01** (part): the personal-discovery course's state wait uses the helper and the hosts-idle condition.
- **AC06** (part): every `wait_for_state` ceiling is scaled by `BPR_TEST_TIME_SCALE`.
