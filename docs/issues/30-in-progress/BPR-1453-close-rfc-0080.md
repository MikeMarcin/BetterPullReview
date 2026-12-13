---
schema: "implement-rfc.card.v1"
id: "BPR-1453"
title: "Verify and close RFC-BPR-0080"
status: "In Progress"
rfcs: ["RFC-BPR-0080"]
depends_on: ["BPR-1446", "BPR-1447", "BPR-1448", "BPR-1449", "BPR-1450", "BPR-1451"]
priority: "P2"
metadata: {"mandate_revision":"hashing-replacement-r1","milestone_plan":{"id":"hashing-replacement-v1","path":"docs/rfcs/plans/hashing-replacement-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-1446--BPR-1453--810e9a5c8803.json"}
closeout_for: ["RFC-BPR-0080"]
---

# BPR-1453: Verify and close RFC-BPR-0080

RFC base: `5620a9f15a391dde7750112294f7562f2f64a32f`.

## Acceptance

- **AC1:** Reconcile every RFC criterion against the immutable baseline, with
  the owner's Q1, Q2 and Q3 answers recorded verbatim with dates (Q1, Q2 and
  the collision amendment: Accept, 2026-10-13).
- **AC2:** Focused integration and documentation checks pass; the report's
  decisions, the cards and the architecture text agree.

## Closeout checklist

| Criterion | Status and evidence |
|---|---|
| **AC01:** A committed report records raw results, hardware, SHA-extension flags and builds, and applies the decision rules. It gives one adopt, reject or pending decision per component, and records the owner's answers verbatim with dates. | Pending. |
| **AC02:** Each adopted implementation shows zero mismatches across the known answers, the differential runs, the full repository object sweep and the existing digest-using rows. Data persisted before adoption still loads and matches. | Pending. |
| **AC03:** *Amended 2026-10-13.* With sha1dc adopted, the SHAttered and SHA-mbles inputs are detected and refused when hashed as raw byte streams while the plain-SHA-1 control collides. Code inspection and tests show that core identity construction, host blob verification, transport verification and Review Cycle publication all compute SHA-1 with that same detecting library and treat a detection as a refusal. Ordinary objects, and pack checksums of valid packs, are still accepted. | Pending; Q1 and the amendment answered Accept 2026-10-13. |
| **AC04:** Measurements on each available target support every adopt and reject decision. Each rejection names the failing measurement or the owner answer. | Pending. |
| **AC05:** The window-thread rows pass, with before-and-after results and counters recorded. No adopted change makes a recorded row worse by more than its run-to-run spread. | Pending. |
| **AC06:** `core-only` and `dev` build. The architecture checks admit only the approved pure targets and the scoped CommonCrypto/CNG SHA-256 backend in core (owner r4, 2026-10-18). Other OS crypto remains behind host ports. | Pending. |
| **AC07:** For each adopted library, the release inventory, provenance, notices, SPDX and corresponding source are complete, and the package audit passes on macOS. Unavailable stations are recorded explicitly. | Pending. |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Waits on the Windows and Linux hash station runs, BPR-1448 and BPR-1449 (Ready).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Station judgement 2026-12-08

Not closable yet. [[BPR-1448]] finished the Windows evaluation on 2026-12-08
(CNG passes and is already in core through [[BPR-1617]]), so every station
half has run. [[BPR-1449]] stays Parked on the owner's RFC-BPR-0080 Q3 (link
the system libcrypto directly on Linux), and AC1 needs Q3's answer recorded
verbatim with its date. This card stays in Backlog until Q3 is answered and
[[BPR-1449]] finishes.
