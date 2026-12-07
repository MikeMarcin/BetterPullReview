---
schema: "implement-rfc.card.v1"
id: "BPR-2536"
title: "A mechanical test check refuses unbounded locks, fixed-sleep waits and local wait helpers, over a shrinking ratchet"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC04"]}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"252b379e1","evidence":{"kind":"command","detail":"python3 tests/scripts/verify_test_waits_tests.py -v: 9/9 ok, including test_refuses_a_write_lock_without_busy_timeout, test_refuses_a_new_fixed_sleep_wait, test_refuses_a_new_local_wait_for (staged files in a scratch tree), test_accepts_a_write_lock_with_busy_timeout and test_the_tree_matches_its_ratchet. python3 scripts/verify_test_waits.py --root . -> TEST_WAITS_OK: 123 ratcheted file(s), 282 ratcheted hit(s). ctest --preset dev -R '^test_waits_contract$': Passed."}}]
---

# BPR-2536: A mechanical test check refuses unbounded locks, fixed-sleep waits and local wait helpers, over a shrinking ratchet

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

A Python check beside `scripts/verify_test_network_isolation.py`, registered as a CTest row, refuses in `tests/`: `BEGIN IMMEDIATE` / `BEGIN EXCLUSIVE` in a file that never calls `sqlite3_busy_timeout`; a `sleep_for` / `msleep` / `qWait` / `QThread::sleep` line; a local `wait_for` definition. Existing hits are listed per file and count in a ratchet file that may only shrink (owner decision 3, 2026-12-07): a count above the ratchet fails, and a count below it fails until the ratchet is lowered.

## Acceptance

- **AC04:** refuses a staged test with a write lock and no busy timeout, a new fixed-sleep wait and a new local `wait_for`; accepts the tree with its ratchet.
