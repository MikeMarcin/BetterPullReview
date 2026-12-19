---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "test_network_isolation_manifest fails on Windows because thirteen 0.6.0 rows are pinned unmeasured"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["windows"]
metadata: {"kind":"defect","found_by":"0.6.0 release blocker: BPR-2694, BPR-2677, BPR-2683 and BPR-2688 pinned rows unmeasured on macOS, which the windows-appcontainer backend refuses","related_cards":["BPR-2694","BPR-2641","BPR-2676","BPR-2679","BPR-2674","BPR-2677","BPR-2683","BPR-2688","BPR-1343"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1: the moved and fixed tour courses are measured direct and contained on Windows and pinned with their measured refusal","outcome":"pass","revision":"d3da0e64f","evidence":{"kind":"command","detail":"Windows station, Release tree at 67881ddf0, Interactive Limited session 1, generated CTest file keeping every configured property. moved: direct passed in 12.02 s; behind better_pull_review_network_sandbox.exe, exit 1, first line 'private data root refused'. fixed: direct passed in 13.49 s; contained, exit 1, 'private data root refused'. Digests unchanged. Both pinned private-data-root-refused."}},{"criterion":"AC2: the eleven author source and Feedback look rows are measured the same way and pinned with their measured refusal","outcome":"pass","revision":"2f1d4e08e","evidence":{"kind":"command","detail":"Same station, source and session. All eleven contained runs stop first at 'FAILED: fixture git command': child exit 1 for the author source and Implement rows, 3 for the evaluation and result looks. All are pinned fixture-git-command-failed. Directly, nine pass. application_feedback_implement_desktop_public_path and application_feedback_implement_look_answered fail natively, twice, at 'the answer is typed in a box the page was scrolled to: thread:T3' (see Owed). Digests unchanged."}},{"criterion":"AC3: the Windows manifest gate passes and no registered row is still pinned unmeasured","outcome":"pass","revision":"2f1d4e08e","evidence":{"kind":"command","detail":"Station checkout at 2f1d4e08e. ctest -C Release and -C Debug -R '^test_network_isolation_manifest$' against build/windows-dev: TEST_NETWORK_ISOLATION_OK:configured=1220:registrations=1139:backend=windows-appcontainer for both. None of the 13 pins still unmeasured is among the 1220 rows ctest -N lists for Release or Debug. macOS: verify_test_network_isolation_tests.py passed; the documentation gate's only error is this card's placeholder ID."}}]
---

# BPR-NNNN: measure the 0.6.0 rows pinned unmeasured on Windows

## What is wrong

[[BPR-1343]] lets a non-Windows author pin a `WINDOWS_UNCONTAINED` row
`"unmeasured (registered on macOS)"`. The `windows-appcontainer` backend
refuses that pin, so Windows `test_network_isolation_manifest` failed on 13
such rows in 0.6.0:

- [[BPR-2694]] pinned `application_review_tour_publication_moved`
  ([[BPR-2676]]) and `application_review_tour_publication_fixed`
  ([[BPR-2679]]).
- [[BPR-2677]] (`67509d318`) pinned the [[BPR-2674]] rows
  `application_author_source_desktop_public_path` and its looks
  `current`, `behind` and `github-ahead`.
- [[BPR-2683]] (`4648db18c`) pinned
  `application_feedback_implement_desktop_public_path` and its looks
  `answer`, `answered` and `undecided`.
- [[BPR-2688]] (`cdd9b9c24`) pinned
  `application_feedback_evaluation_look_items`,
  `application_feedback_evaluation_look_iterated` and
  `application_feedback_result_look_iterated`.

## Measurement

The rows were measured on the Windows station on 2026-12-19, as [[BPR-2641]]
did for the revoked course. The station checkout was detached at `67881ddf0`
and configured with the `windows-dev` preset. Each course executable, the
fixture agent and the launcher were built in Release and Debug, in an
Interactive Limited session 1. Each configured Release command ran directly
and then unchanged behind the AppContainer launcher. Both runs used a
generated CTest file that kept every configured property, with the working
directory set to the row's own.

| Rows | Direct | Contained | Pin |
| --- | --- | --- | --- |
| tour `moved`, `fixed` | pass | exit 1, `private data root refused` | `private-data-root-refused` |
| author source course and three looks | pass | exit 1, `FAILED: fixture git command` | `fixture-git-command-failed` |
| Implement course and three looks | answer and undecided pass; the course and answered fail natively | exit 1, `FAILED: fixture git command` | `fixture-git-command-failed` |
| evaluation `items`, `iterated`; result `iterated` | pass | exit 3, `FAILED: fixture git command` | `fixture-git-command-failed` |

Each pin is the same as its siblings' pin: the revoked tour course for the
first, the local-draft courses for the rest. The per-row times, observations
and digests are in `docs/verification/release-v050-windows-containment.md`.
Linux and macOS need no change.

## Owed

`application_feedback_implement_desktop_public_path` and
`application_feedback_implement_look_answered` fail on Windows when run
directly. Release at `67881ddf0` failed twice with exit 1 and
`FAILED: the answer is typed in a box the page was scrolled to: thread:T3`.
The failure is native, not containment, and the manifest pin does not depend
on it. Unless another card already owns it, Windows qualification of 0.6.0
will fail on those two rows.
