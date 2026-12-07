---
schema: "implement-rfc.card.v1"
id: "BPR-2535"
title: "One state-wait helper and named conditions; the end-to-end courses migrate to it"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC01", "AC06"]}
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
