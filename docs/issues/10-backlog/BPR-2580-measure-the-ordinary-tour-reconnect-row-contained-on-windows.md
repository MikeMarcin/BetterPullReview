---
schema: "implement-rfc.card.v1"
id: "BPR-2580"
title: "Measure the ordinary tour reconnect row contained on Windows"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2580: Measure the ordinary tour reconnect row contained on Windows

## Finding

test_network_isolation_manifest fails in both Windows suites because `application_review_tour_cli_ordinary_reconnect` is pinned "unmeasured (registered on macOS)" in `scripts/verify_test_network_isolation.py:231`. Its siblings `_native` and `_stop` measured `private-test-root-refused`.

## Acceptance

- On the Windows station, run the row directly and behind `better_pull_review_network_sandbox.exe`, pin the first contained observation, and `test_network_isolation_manifest` passes in a full Windows suite.

## Also unmeasured: `application_check_failure_public_path`

Added 2026-12-08: BPR-2080's `application_check_failure_public_path` was registered without a pin, so `test_network_isolation_manifest` failed on macOS too. It is now pinned "unmeasured (registered on macOS)" in `scripts/verify_test_network_isolation.py`, beside its sibling `application_draft_description_public_path`. Measure it on the Windows station in the same pass and replace the pin with the first contained observation.
