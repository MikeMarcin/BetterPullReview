---
schema: "implement-rfc.card.v1"
id: "BPR-2641"
title: "test_network_isolation_manifest fails on Windows because the revoked-lease tour course is pinned unmeasured"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["windows"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2641--BPR-2641--2845af174e4d.json","found_by":"0.6.0 release build 168, Windows qualification (MSVC, windows-qualification-release and windows-dev, risk-preflight profile), source f79cfcad1","related_cards":["BPR-2628","BPR-2580","BPR-2215","BPR-1343"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"d89bacfe3","evidence":{"kind":"command","detail":"Windows station, build 168 Release tree at f79cfcad1, Interactive Limited session 1. application_review_tour_publication_revoked run with its configured command, environment, working directory, fail expressions and deadline from a generated CTest file: direct exit 0 (5.70 s, review-tour-publication:revoked:pass); behind better_pull_review_network_sandbox.exe exit 8, first contained line 'private data root refused'. Executable and launcher SHA-256 unchanged before and after. Pinned private-data-root-refused."}},{"criterion":"AC2","outcome":"pass","revision":"d89bacfe3","evidence":{"kind":"command","detail":"The changed verify_test_network_isolation.py, run contained exactly as test_network_isolation_manifest runs it against the build 168 tree: TEST_NETWORK_ISOLATION_OK:configured=1187:registrations=1111:backend=windows-appcontainer for --build-config Release and Debug. macOS: ctest --preset dev -R network_isolation passed; verify_test_network_isolation_tests.py, the documentation gate and coding-format-check passed."}}]
---

# BPR-2641: the revoked-lease tour course is pinned unmeasured on Windows

## What is wrong

[[BPR-2628]] registered `application_review_tour_publication_revoked` as
`WINDOWS_UNCONTAINED` on macOS and pinned it "unmeasured (registered on
macOS)", as [[BPR-1343]] allows a non-Windows author to do. Windows refuses
that pin until the station measures the row. Both build 168 Windows suites
failed `test_network_isolation_manifest`:

```
TEST_NETWORK_ISOLATION_FAILED:application_review_tour_publication_revoked is pinned 'unmeasured (registered on macOS)'; measure it contained on Windows and record its measured refusal
```

## Measurement

Measured on the Windows station on 2026-12-15, as [[BPR-2215]] and
[[BPR-2580]] did. The build 168 Release tree at `f79cfcad1` was used
unchanged, in an Interactive Limited session 1. The configured command
ran directly and then behind the AppContainer launcher. Both runs used a
generated CTest file that kept every configured property.

| Run | Exit | Observation |
| --- | ---: | --- |
| direct | 0 (5.70 s) | `review-tour-publication:revoked:pass` |
| contained | 8 | `private data root refused` |

The pin is now `private-data-root-refused`, the same pin as
`application_review_tour_cli_ordinary_reconnect`, which printed the same
line. The siblings measured in [[BPR-2215]] returned silently and are pinned
`private-test-root-refused`. The measurement is recorded in
`docs/verification/release-v050-windows-containment.md`.

Linux and macOS need no change: the gate refuses an unmeasured pin only for
the `windows-appcontainer` backend.
