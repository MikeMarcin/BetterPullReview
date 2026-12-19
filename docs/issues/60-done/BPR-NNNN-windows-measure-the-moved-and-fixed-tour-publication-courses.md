---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "test_network_isolation_manifest fails on Windows because the moved and fixed tour courses are pinned unmeasured"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["windows"]
metadata: {"kind":"defect","found_by":"0.6.0 release blocker: BPR-2694 pinned both courses unmeasured on macOS, which the windows-appcontainer backend refuses","related_cards":["BPR-2694","BPR-2641","BPR-2676","BPR-2679","BPR-1343"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1: both courses are measured direct and contained on Windows and pinned with their measured refusal","outcome":"pass","revision":"d3da0e64f","evidence":{"kind":"command","detail":"Windows station, Release tree at 67881ddf0, Interactive Limited session 1. Each configured command ran from a generated CTest file that kept every configured property. moved: direct passed in 12.02 s with review-tour-publication:moved:pass; behind better_pull_review_network_sandbox.exe it exited 1 and its first line was 'private data root refused'. fixed: direct passed in 13.49 s with review-tour-publication:fixed:pass; contained it exited 1 and its first line was 'private data root refused'. Executable, fixture agent and launcher SHA-256 were unchanged before and after. Both pinned private-data-root-refused."}},{"criterion":"AC2: the changed gate no longer refuses either course on Windows","outcome":"pass","revision":"d3da0e64f","evidence":{"kind":"command","detail":"Station checkout at d3da0e64f. ctest -C Release and -C Debug -R '^test_network_isolation_manifest$' against build/windows-dev: neither course is named. The row still fails on 11 other rows that are pinned 'unmeasured (registered on macOS)', whose pins BPR-2677, BPR-2683 and BPR-2688 added (see Owed). macOS: verify_test_network_isolation_tests.py and the documentation gate."}}]
---

# BPR-NNNN: measure the moved and fixed tour courses on Windows

## What is wrong

[[BPR-2694]] pinned `application_review_tour_publication_moved` ([[BPR-2676]])
and `application_review_tour_publication_fixed` ([[BPR-2679]])
`"unmeasured (registered on macOS)"`. [[BPR-1343]] lets a non-Windows author
write that pin. The `windows-appcontainer` backend refuses it, so Windows
`test_network_isolation_manifest` fails on both names.

## Measurement

Measured on the Windows station on 2026-12-19, as [[BPR-2641]] did for the
revoked course. The station checkout was detached at `67881ddf0`. It was
configured with the `windows-dev` preset, and the course executable, the
fixture agent and the launcher were built in Release and Debug, all in an
Interactive Limited session 1. Each configured Release command ran directly
and then unchanged behind the AppContainer launcher. Both runs used a
generated CTest file that kept every configured property, with the working
directory set to the row's own.

| Course | Direct | Contained exit | First contained observation |
| --- | --- | ---: | --- |
| `application_review_tour_publication_moved` | passed, 12.02 s | 1 | `private data root refused` |
| `application_review_tour_publication_fixed` | passed, 13.49 s | 1 | `private data root refused` |

Both are now pinned `private-data-root-refused`, the same pin as the revoked
course. The measurement is recorded in
`docs/verification/release-v050-windows-containment.md`.

Linux and macOS need no change: the gate refuses an unmeasured pin only for
the `windows-appcontainer` backend.

## Owed

At `d3da0e64f` the Windows gate still fails, Release and Debug, on 11 rows
whose unmeasured pins were added on 2026-12-18, by the commits named below. They are not part of this
card. Each must be measured and pinned the same way before Windows
qualification of 0.6.0 passes the manifest gate:

- [[BPR-2677]] (`67509d318`): `application_author_source_desktop_public_path`,
  `application_author_source_look_current`,
  `application_author_source_look_behind`,
  `application_author_source_look_github-ahead`
- [[BPR-2688]] (`cdd9b9c24`): `application_feedback_evaluation_look_items`,
  `application_feedback_evaluation_look_iterated`,
  `application_feedback_result_look_iterated`
- [[BPR-2683]] (`4648db18c`): `application_feedback_implement_desktop_public_path`,
  `application_feedback_implement_look_answer`,
  `application_feedback_implement_look_answered`,
  `application_feedback_implement_look_undecided`
