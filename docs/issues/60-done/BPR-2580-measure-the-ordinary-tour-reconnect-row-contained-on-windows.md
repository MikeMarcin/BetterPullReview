---
schema: "implement-rfc.card.v1"
id: "BPR-2580"
title: "Measure the ordinary tour reconnect row contained on Windows"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "21736f5fe", "evidence": {"kind": "command", "detail": "Windows station, windows-qualification-release (Release), Interactive Limited session 1. Each row run directly through ctest, then its configured command, environment and working directory behind better_pull_review_network_sandbox.exe. application_review_tour_cli_ordinary_reconnect: direct pass (5.7 s), contained 'private data root refused' -> private-data-root-refused. application_check_failure_public_path: registered only off Windows (if(APPLE OR UNIX)), no Windows row, marker kept. application_feature_block_surfaces_public_path (the manifest check's next refusal): direct pass (11.0 s), contained 'private data root refused'. application_local_draft_self_review_desktop_public_path: contained 'FAILED: fixture git command' as its siblings. ctest --preset windows-qualification-release -R ^test_network_isolation_manifest$ at 21736f5fe: passed (it reads the whole tree's manifest)."}}]
---

# BPR-2580: Measure the ordinary tour reconnect row contained on Windows

## Finding

test_network_isolation_manifest fails in both Windows suites because `application_review_tour_cli_ordinary_reconnect` is pinned "unmeasured (registered on macOS)" in `scripts/verify_test_network_isolation.py:231`. Its siblings `_native` and `_stop` measured `private-test-root-refused`.

## Acceptance

- On the Windows station, run the row directly and behind `better_pull_review_network_sandbox.exe`, pin the first contained observation, and `test_network_isolation_manifest` passes in a full Windows suite.

## Also unmeasured: `application_check_failure_public_path`

Added 2026-12-08: BPR-2080's `application_check_failure_public_path` was registered without a pin, so `test_network_isolation_manifest` failed on macOS too. It is now pinned "unmeasured (registered on macOS)" in `scripts/verify_test_network_isolation.py`, beside its sibling `application_draft_description_public_path`. Measure it on the Windows station in the same pass and replace the pin with the first contained observation.

## Windows measurement (2026-12-08)

Station JaegAW (`ssh aito-main-win`), Windows 11 x64, `windows-dev` built as
`windows-qualification-release` (Release), run from an Interactive Limited
scheduled task. Each row ran directly through CTest, then its configured
command, environment and working directory unchanged behind
`better_pull_review_network_sandbox.exe`, as the earlier Windows measurements
did.

| Row | Direct | Contained, first observation | Pin |
|---|---|---|---|
| `application_review_tour_cli_ordinary_reconnect` | passed, 5.7 s | "private data root refused" | `private-data-root-refused` (`4cb059386`) |
| `application_check_failure_public_path` | not registered on Windows (`if(APPLE OR UNIX)`) | — | marker kept, with the reason (`4cb059386`) |
| `application_local_draft_self_review_desktop_public_path` | **failed**, exit 8, "FAILED: AC01: a change run, briefed with the Local comment" | "FAILED: fixture git command" | `fixture-git-command-failed`, as its siblings (`4cb059386`) |
| `application_feature_block_surfaces_public_path` | passed, 11.0 s | "private data root refused" | `private-data-root-refused` (`21736f5fe`) |

The last row was not named here: with the first three pinned, the manifest
check stopped at it, registered on Windows and still marked unmeasured
([[BPR-2227]]). `ctest --preset windows-qualification-release -R
"^test_network_isolation_manifest$"` then passed at `21736f5fe`. The row
checks the whole tree's CTest manifest, so a full suite would run the same
check; the full suites were not re-run for this card.

The self-review desktop course's direct failure is a native Windows failure
of the course itself, not of its pin, and is reported to the coordinator for
its own card.

Logs: `C:\bpr-winev\a49\evidence\contained\`, `fbmeasure\` (each with
`receipt.json`) and `netiso2\`.
