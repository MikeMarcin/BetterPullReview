---
schema: "implement-rfc.card.v1"
id: "BPR-2538"
title: "Slow-host time scale for fixture start-up waits and a contention option for the suite runner"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC03", "AC06"]}
---

# BPR-2538: Slow-host time scale for fixture start-up waits and a contention option for the suite runner

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

`BPR_TEST_TIME_SCALE` (default 1, never shortening) multiplies the start-up waits fixtures use as well as every `wait_for_state` ceiling. `run_test_suite.py --contend N` starts N CPU- and fsync-heavy workers from `tests/support/` for the run and stops them by their own process IDs.

## Acceptance

- **AC03** (part): no contention code in a tests-off build (it lives only in `tests/support/` and the runner).
- **AC06** (part): the runner records time scale and contention.
