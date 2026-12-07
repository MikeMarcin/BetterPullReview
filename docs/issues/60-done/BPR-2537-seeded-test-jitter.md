---
schema: "implement-rfc.card.v1"
id: "BPR-2537"
title: "Seeded test-only jitter on effect start, completion and SQLite commit"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC01", "AC03"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"61b952bf8","evidence":{"kind":"command","detail":"macOS dev tree. With 9e0f8c58d's state wait and busy timeout disabled (a temporary env-guarded edit, since removed): BPR_TEST_JITTER_SEED=N ctest --preset dev -R '^application_personal_discovery_cli_public_path$' -V for N=1..10 -> seeds 3 and 5 exit 8, 'FAILED: fixture blocks durable queue writes', log line 'bpr-test-jitter: seed=3 max_ms=200'; rerunning seeds 3 and 5 fails the same way again; the same reverted build without a seed passes (exit 0, no jitter line). With the wait (and the two further state waits the jitter found, efdb52d3b): seeds 1..10 all exit 0."}},{"criterion":"AC03","outcome":"pass","revision":"61b952bf8","evidence":{"kind":"command","detail":"worker_executor.cpp, sqlite_connection.cpp and profile_runtime_construction.cpp recompiled from compile_commands with BPR_BUILD_TESTING/BPR_SQLITE_TESTING removed: nm and strings show no test_jitter symbol, no 'bpr-test-jitter' / BPR_TEST_JITTER string and no commit-hook observer; the tests-on objects carry them (positive control). test_jitter.cpp is only added under BUILD_TESTING, observed_completion_lane.hpp's body is under BPR_BUILD_TESTING. python3 scripts/verify_architecture_boundaries.py --root . and core_dependency_boundary: 0 violations. A full tests-off application link is left to release qualification."}}]
---

# BPR-2537: Seeded test-only jitter on effect start, completion and SQLite commit

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Under `BPR_BUILD_TESTING` only: `BPR_TEST_JITTER_SEED` / `BPR_TEST_JITTER_MAX_MS` (default 200 ms), read once at start-up, print `bpr-test-jitter: seed=<n> max_ms=<m>` and delay by a seeded per-lane amount: an effect's start on a `worker_executor`, an effect's completion before it is posted to the profile's completion lane, and each SQLite write transaction committed on an effect lane (through a test-only commit observer the SQLite adapter exposes; the delay policy stays in `src/app/`). Not on by default (owner decision 4, 2026-12-07). Reseal the composition contract's pinned digests.

## Acceptance

- **AC01:** with the course's state wait from `9e0f8c58d` reverted, `application_personal_discovery_cli_public_path` fails under jitter within ten seeds, the log names the seed and a rerun with it fails again; it passes with the wait.
- **AC03:** a tests-off build carries no jitter code or string; `core_dependency_boundary` and `architecture_boundaries` pass.
