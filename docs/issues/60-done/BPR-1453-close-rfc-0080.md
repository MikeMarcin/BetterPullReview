---
schema: "implement-rfc.card.v1"
id: "BPR-1453"
title: "Verify and close RFC-BPR-0080"
status: "Done"
rfcs: ["RFC-BPR-0080"]
depends_on: ["BPR-1446", "BPR-1447", "BPR-1448", "BPR-1449", "BPR-1450", "BPR-1451"]
priority: "P2"
metadata: {"mandate_revision":"hashing-replacement-r1","milestone_plan":{"id":"hashing-replacement-v1","path":"docs/rfcs/plans/hashing-replacement-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-1446--BPR-1453--810e9a5c8803.json"}
closeout_for: ["RFC-BPR-0080"]
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"513b2c0f5631b3a9939abac97495cb13bba4e33c","evidence":{"kind":"observation","path":"docs/verification/RFC-BPR-0080.md","detail":"All seven RFC criteria reconcile against 5620a9f15a391dde7750112294f7562f2f64a32f. Q1, Q2 and the collision amendment were Accept on 2026-10-13. Q3 was Accept on 2026-12-12, attended handback 16. The station results include the Windows portable HACL throughput miss and the direct r4 selection of CNG with HACL fallback."}},{"criterion":"AC2","outcome":"pass","revision":"513b2c0f5631b3a9939abac97495cb13bba4e33c","evidence":{"kind":"observation","path":"docs/verification/RFC-BPR-0080.md","detail":"The current core-only and dev checks, optimized window courses and native universal macOS package/source audits pass. Both architecture slices contain sha1dc and HACL and import CommonCrypto. The release inventory records distro libcrypto. The report, issue cards, RFC and index agree."}}]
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
| **AC01:** A committed report records raw results, hardware, SHA-extension flags and builds, and applies the decision rules. It gives one adopt, reject or pending decision per component, and records the owner's answers verbatim with dates. | Pass. The committed report gives the decisions, all owner answers and raw station evidence, including paired baseline comparison and the failed Windows portable ratio. |
| **AC02:** Each adopted implementation shows zero mismatches across the known answers, the differential runs, the full repository object sweep and the existing digest-using rows. Data persisted before adoption still loads and matches. | Pass. BPR-1450, BPR-1451 and BPR-1617 record the known answers, sweep and persisted digests. Current core, SQLite and composed checks pass. Windows and Linux station sweeps have zero mismatches. |
| **AC03:** *Amended 2026-10-13.* With sha1dc adopted, the SHAttered and SHA-mbles inputs are detected and refused when hashed as raw byte streams while the plain-SHA-1 control collides. Code inspection and tests show that core identity construction, host blob verification, transport verification and Review Cycle publication all compute SHA-1 with that same detecting library and treat a detection as a refusal. Ordinary objects, and pack checksums of valid packs, are still accepted. | Pass as amended. Q1 and the collision amendment were accepted 2026-10-13. The raw pairs are refused and the plain control collides. BPR-1450 records the historical publication path. Current Git identity, transport and local-draft publication checks pass. |
| **AC04:** Measurements on each available target support every adopt and reject decision. Each rejection names the failing measurement or the owner answer. | Pass under the recorded owner selections. sha1dc passes on each station. The HACL portable Windows build misses 0.9x. The r4 instruction selects CNG on Windows and HACL as fallback. The native Windows default exceeds the original baseline. Linux adopts system libcrypto after Q3 Accept. |
| **AC05:** The window-thread rows pass, with before-and-after results and counters recorded. No adopted change makes a recorded row worse by more than its run-to-run spread. | Pass on the remaining public paths. The original feedback comparison, the BPR-1476 keyboard repair and current Release window courses reconcile the old failure. The 16 MiB syntax key and bounded refusal are measured. The owner retired Review Cycle capture and export. |
| **AC06:** `core-only` and `dev` build. The architecture checks admit only the approved pure targets and the scoped CommonCrypto/CNG SHA-256 backend in core (owner r4, 2026-10-18). Other OS crypto remains behind host ports. | Pass. Current core-only and dev targets built. The boundary checks admit the native core SHA-256 backends and keep Linux libcrypto in the GitHub adapter. |
| **AC07:** For each adopted library, the release inventory, provenance, notices, SPDX and corresponding source are complete, and the package audit passes on macOS. Unavailable stations are recorded explicitly. | Pass. The macOS universal package audit and separate source verification pass. Both slices link the adopted hash libraries. Linux uses the distro-owned libcrypto verified on Ubuntu. |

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

## Closeout 2026-12-12

The focused dev and core-only checks used `a8b7f9ac8`. The optimized window
courses and native macOS package used
`513b2c0f5631b3a9939abac97495cb13bba4e33c`, which fixes unnumbered local
preparation on Bash 3.2.
The [baseline reconciliation](../../verification/RFC-BPR-0080.md#baseline-reconciliation)
records the evidence for all seven criteria. The Q1 and Q2 answers were
**Accept** on 2026-10-13, and Q3 was **Accept** on 2026-12-12.

The two new native baseline runs expose the portable Windows HACL
throughput miss. The owner-selected CNG default is faster than the
original SHA-256 in all five workloads. The exact ratios and fallback
decision are recorded in the report.

The package audit covered local universal build artifacts with ad-hoc
seals, the installed notices and SPDX, and the complete separate
corresponding-source archive.
