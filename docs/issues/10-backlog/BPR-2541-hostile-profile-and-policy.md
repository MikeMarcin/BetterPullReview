---
schema: "implement-rfc.card.v1"
id: "BPR-2541"
title: "The hostile test profile and the pre-merge policy"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535", "BPR-2536", "BPR-2537", "BPR-2538", "BPR-2539", "BPR-2540"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC06", "AC07"]}
---

# BPR-2541: The hostile test profile and the pre-merge policy

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

`tests/release_test_profiles.json` gains `hostile`: public-path and Qt layout rows with jitter (a run seed or `--jitter-seed`), the wide font for layout rows, `BPR_TEST_TIME_SCALE=3` and `--contend 2`; `run_test_suite.py --profile hostile` runs it on macOS and records seed, time scale and contention. Policy in `tests/AGENTS.md` and `CONTRIBUTING.md`: every feature with a public-path course runs it once under jitter, and once with the wide font if it lays anything out, before it merges (owner decision 1, 2026-12-07); the card names the seed. Debug timings stay nongating.

## Acceptance

- **AC06:** `run_test_suite.py --profile hostile` runs on macOS and passes on the tree, recording seed, time scale and contention.
- **AC07:** `src/adapters/qt/AGENTS.md`, `tests/AGENTS.md` and `CONTRIBUTING.md` carry the rules; the documentation gate passes.
