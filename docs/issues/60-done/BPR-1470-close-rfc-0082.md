---
schema: "implement-rfc.card.v1"
id: "BPR-1470"
title: "Verify and close RFC-BPR-0082"
status: "Done"
rfcs: ["RFC-BPR-0082"]
depends_on: ["BPR-1465", "BPR-1466", "BPR-1467", "BPR-1468", "BPR-1469"]
priority: "P2"
platforms: ["mac", "win", "linux"]
closeout_for: ["RFC-BPR-0082"]
metadata: {"mandate_revision":"diff-engine-evaluation-r1"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "observation", "detail": "Every RFC criterion AC01-AC07 has direct evidence in the closeout checklist, reconciled against RFC_BASE_SHA cc9e9376e and the report docs/verification/RFC-BPR-0082.md; Linux (BPR-1468) and Windows (BPR-1469) qualification complete AC02 as amended.", "path": "docs/verification/RFC-BPR-0082.md"}}, {"criterion": "AC2", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "observation", "detail": "The recorded outcome follows the decision rules with the owner's dated deviations; macOS measured and Linux and Windows qualified as amended; no open owner question remains for an adopted component (Q3 blocks only P, which is rejected). The RFC, its index row and this card agree: RFC-BPR-0082 Auto-Verified."}}]
---

# BPR-1470: Verify and close RFC-BPR-0082

Mandate `diff-engine-evaluation-r1` authorizes the evaluation in
[RFC-BPR-0082](../../rfcs/RFC-BPR-0082-diff-engine-evaluation.md), adopted from RFC-DRAFT-0018.

RFC base: `cc9e9376e1fc02e2cdf3154fa56dfcc14991a8d5`.

Reservation: `docs/issues/_reservations/BPR-1465--BPR-1470--7021f30a9b8c.json`.

## Acceptance

- **AC1:** Every RFC criterion AC01 to AC07 has direct evidence on the exact
  candidate, reconciled against RFC_BASE_SHA, and the closeout checklist below
  agrees with it.
- **AC2:** The recorded outcome follows mechanically from the decision rules
  with all three platforms measured, open owner questions are recorded as
  "eligible pending Qn" rather than adopted, and any follow-up card cites the
  report. The RFC, its index row and this card agree. *Amended 2026-10-13
  (mandate `diff-engine-evaluation-r4`, owner delegation): "all three
  platforms measured" reads as macOS measured and Linux and Windows qualified
  by BPR-1468 and BPR-1469, as RFC AC02 is amended.*

## Closeout checklist

| Criterion | Status and evidence |
|---|---|
| **AC01:** The opt-in harness runs every candidate–component pairing and the baseline over the full suite list and corpus through first-party validation. The committed report shows each gate's pass or fail with its commands and counts. | **Pass.** [[BPR-1466]]'s opt-in harness ran every candidate–component pairing and the baseline through first-party validation over the 86-comparison corpus and the full suite list on macOS ([[BPR-1467]]); the [report's gate table](../../verification/RFC-BPR-0082.md#gates-with-commands-and-counts-macos) gives each gate's commands and counts, and the [generated tables](../../verification/RFC-BPR-0082/macOS-results.md) every result. Evidence revisions are the report's; the evaluation build was retired by [[BPR-1485]]. |
| **AC02:** Measurements on macOS, Linux and Windows cover every size class and the measurement list under "Corpus and measurement", with the baseline measured in the same runs and conditions. *Amended 2026-10-13 under the owner's delegation: macOS carries the measurements; on Linux and Windows the adopted stack is qualified instead (shared-library xdiff, dtl and rapidfuzz-cpp built; the diff suites pass; the BPR-1485 equivalence tool reproduces the macOS digests and GitHub agreement 78 of 78; the package audits pass), because the baseline is deleted* (see "Owner delegation on Linux and Windows qualification" above). | **Pass, as amended.** macOS carries the measurements ([raw](../../verification/RFC-BPR-0082/macOS-raw.json), [L re-measurement](../../verification/RFC-BPR-0082/macOS-L-raw.json)); Linux ([[BPR-1468]], `0ab3df682`) and Windows ([[BPR-1469]], main `41a34fe0b`) qualify the adopted stack: shared-library xdiff linked dynamically, dtl and rapidfuzz-cpp header-only, the diff suites and both architecture checks 30 of 30, the six package and release audits, and each platform's 0.5.5 build 151 package carrying the xdiff library with its notice, offer and source. The equivalence tool's output is byte-identical on all three ([committed](../../verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv)), GitHub agreement 78 of 78 ([platform status](../../verification/RFC-BPR-0082.md#platform-status)). |
| **AC03:** GitHub agreement and comment-range flips are reported per candidate against recorded provider patches. This includes the BPR-0625 and BPR-0719 inputs and a lone-CR case showing LF-only line identity. | **Pass.** GitHub agreement and comment flips per candidate against the recorded provider patches ([diff-oracle-v1](../../../tests/fixtures/github/diff-oracle-v1/README.md) and UIforETW#74) are in the [comment-hunk table](../../verification/RFC-BPR-0082.md#comment-hunks-after-bpr-1482); the corpus includes BPR-0625's large-review-v1 comparison and table, the BPR-0719 replica, and the CRLF and lone-CR pathological pairs, with LF-only line identity ([[BPR-1432]]). |
| **AC04:** For each candidate the report records licence per shipped file, linkage, obligations, platform and Git-version dependence, and the owner answer it needs. A package and boundary check shows that no shipped target links an evaluation candidate. | **Pass.** The [licence table](../../verification/RFC-BPR-0082.md#licence-linkage-and-obligations) records each candidate's shipped files and licences, linkage, obligations, platform and Git-version dependence and the owner answer it needs. The package and boundary check below it showed no shipped target linking an evaluation candidate; the evaluation option and its targets are now deleted, and the adopted xdiff ships only as its own shared library (`arch.xdiff-shared-library`, the 0.5.5 packages). |
| **AC05:** Each component's recorded decision follows mechanically from "Decision rules", and any deviation is recorded as an owner decision. | **Pass.** The [recorded outcome per component](../../verification/RFC-BPR-0082.md#recorded-outcome-per-component) follows the decision rules; the deviations are owner decisions recorded verbatim with dates: L's speed and size waiver and the approximation-clause Accept (2026-10-13), Q1 and Q2 Accepts (2026-10-13), restart-only cancellation (2026-10-13) and the core placement amendment (2026-10-18). |
| **AC06:** Each intraline candidate that passes the mechanical gates receives an owner Accept or Reject on its render set, in its own attended-review session. | **Pass.** dtl, the one intraline candidate that passed the mechanical gates, received the owner's Accept on its render set in its own session `3dcb3e5660345ff127118964cc309faa` (decision `0552741d-9e4e-4c8b-8a7b-350e9d0326a8`, 2026-10-13); diff-match-patch failed the gates and needed none ([open questions](../../verification/RFC-BPR-0082.md#open-questions-and-the-evidence-for-them)). |
| **AC07:** Existing engine entry points produce identical results before and after the evaluation work. `core-only` and both architecture-boundary checks pass. | **Pass.** [[BPR-1465]]'s seam left the existing entry points byte-identical to RFC_BASE_SHA over 1,162 comparisons ([method](../../verification/RFC-BPR-0082.md#method)); the later adoptions changed results deliberately under their own cards. On this lane (main `41a34fe0b` plus test-only commits) `core-only` builds and `core_dependency_boundary`, `core_boundary_contract`, `architecture_boundaries`, `architecture_boundary_contract` and `architecture_boundary_entry_contract` pass on macOS, and `architecture_boundaries`, `architecture_boundary_contract` and `architecture_boundary_entry_contract` pass in the Windows Release tree ([[BPR-1469]]). |

## Current frontier

Closed 2026-12-08. [[BPR-1465]] to [[BPR-1469]] are Done; the checklist above
reconciles AC01–AC07 against `cc9e9376e`. Owner questions: Q1 and Q2 answered
Accept (2026-10-13); Q3 (results that depend on the installed Git) stays
unanswered and blocks only the rejected P shapes, so no adopted component
waits on it.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Waits on BPR-1468 and BPR-1469. Needs refreshing: its 'Current frontier' line still reads 'Imported; no evaluation work has begun', although BPR-1465 to 1467 are Done and AC02 was amended on 2026-10-13.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closeout (2026-12-08)

Verified at main `41a34fe0b`. Checks run for this closeout: `core-only`
configure and build with its architecture rows (above, macOS), the Windows
qualification of [[BPR-1469]] (30 of 30 diff, architecture and audit rows;
byte-identical equivalence output), and the documentation gate. RFC-BPR-0082
moves to `Auto-Verified`; its dependency RFC-BPR-0004 is `Auto-Verified`.
