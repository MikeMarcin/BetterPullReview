---
schema: "implement-rfc.card.v1"
id: "BPR-2542"
title: "Verify and close RFC-BPR-0136"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535", "BPR-2536", "BPR-2537", "BPR-2538", "BPR-2539", "BPR-2540", "BPR-2541"]
closeout_for: ["RFC-BPR-0136"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC01", "AC02", "AC03", "AC04", "AC05", "AC06", "AC07"]}
---

# BPR-2542: Verify and close RFC-BPR-0136

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

RFC base: `436a66cd931e6a47d74ffd540931e056ac7113b9`.

Records direct evidence for every criterion against the closing revision,
runs the documentation gate, and moves the RFC to Auto-Verified.

## Closeout checklist

| Criterion | Result |
|---|---|
| **AC01:** With the course's state wait from `9e0f8c58d` reverted, `application_personal_discovery_cli_public_path` fails under the `hostile` profile on macOS within ten seeds, and passes with the fix; the failing log names the seed and a rerun with it fails again. | Pending |
| **AC02:** With `agent_pending_list.cpp`'s fix reverted, the present-while-editing pattern fails on macOS; with it, the pattern passes for every Qt view that rebuilds on `present()` and hosts an editor. | Pending |
| **AC03:** A tests-off build contains no jitter, contention or test-font code (a symbol or string check on the binary), and `core_dependency_boundary` and `architecture_boundaries` pass unchanged. | Pending |
| **AC04:** The test check refuses a staged test that takes a SQLite write lock without a busy timeout, a new fixed-sleep wait and a new local `wait_for`, and accepts the tree with its ratchet file. | Pending |
| **AC05:** The `_wide` layout rows run on macOS and either pass or fail with a classified layout defect for each failing row; the six Windows title-row failures are classified. | Pending |
| **AC06:** `run_test_suite.py --profile hostile` runs on macOS and passes on the tree after this RFC, with a record of its seed, time scale and contention. | Pending |
| **AC07:** `src/adapters/qt/AGENTS.md`, `tests/AGENTS.md` and `CONTRIBUTING.md` carry the rules above, and the documentation gate passes. | Pending |
