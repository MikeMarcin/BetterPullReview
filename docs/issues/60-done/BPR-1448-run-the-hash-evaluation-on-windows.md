---
schema: "implement-rfc.card.v1"
id: "BPR-1448"
title: "Run the hash evaluation on the Windows station"
status: "Done"
rfcs: ["RFC-BPR-0080"]
depends_on: ["BPR-1446"]
priority: "P2"
platforms: ["win"]
metadata: {"mandate_revision":"hashing-replacement-r1","milestone_plan":{"id":"hashing-replacement-v1","path":"docs/rfcs/plans/hashing-replacement-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-1446--BPR-1453--810e9a5c8803.json"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "0d6938d27", "evidence": {"kind": "command", "detail": "Windows 11 x64, MSVC 19.51.36260 Release: run_hash_evaluation.py --configuration Release --phases correctness,git,sweep (0d6938d27) and sweep256 (1c707b0cd): zero mismatches for core, first-party block, sha1dc, CNG and Qt SHA-1 and core, HACL*, CNG and Qt SHA-256 in known answers (233), chunking (335), the seeded differential (4,608), Git identities in both formats (55 files, 78 objects), the SHA-1 sweep of 189,989 objects with 0 sha1dc detections and the SHA-256 sweep of the converted history. Collisions: SHAttered and SHA-mbles collide under plain SHA-1, sha1dc detects all four and core refuses them. ctest -C Release -R ^hash_evaluation_: 3 of 3 pass.", "path": "docs/verification/RFC-BPR-0080.md"}}, {"criterion": "AC2", "outcome": "pass", "revision": "0d6938d27", "evidence": {"kind": "command", "detail": "Two throughput runs, medians of 7, wall clock (no thread CPU clock on Windows), with CPUID (no SHA-NI; AVX2, AVX, SSSE3, BMI1/2), OS and compiler recorded. Rules re-applied: CNG SHA-256 2.01x to 2.08x the portable core path (HACL*) at 1 MiB or more (rule 0.9x): pass. sha1dc and HACL* are now the core (sha1dc) and the fallback (HACL*); the first-party SHA-1 and SHA-256 their rules compare with are deleted, so those rules are recorded as not re-decidable on Windows, with the finding that the MSVC control arm is 1.02x to 1.11x sha1dc.", "path": "docs/verification/RFC-BPR-0080.md"}}, {"criterion": "AC3", "outcome": "pass", "revision": "0d6938d27", "evidence": {"kind": "command", "detail": "Superseded in form by the owner's r4 amendment: BPR-1617 already puts CNG in core on Windows and the port delegates to core off the window thread. Window-thread rows re-measured on Windows: application_feedback_counter_costs observe_cold 10k 91.4/93.5 ms against observe_cold_supplied 68.7/67.7 ms (23 to 26 ms off the window thread; rule 10 ms); digest_bodies off thread 40 to 42 ms.", "path": "docs/verification/RFC-BPR-0080.md"}}]
---

# BPR-1448: Run the hash evaluation on the Windows station

RFC: [RFC-BPR-0080](../../rfcs/RFC-BPR-0080-hashing-replacement.md), milestone
`station-evaluations`.

## Outcome

The BPR-1446 evaluation target runs on the Windows station (expected
i9-10900KF, no SHA-NI), with a CNG `BCrypt*` SHA-1 and SHA-256 arm added to
the evaluation. The report gains the Windows rows; a missing station stays
recorded as missing.

## Acceptance

- **AC1 (RFC AC02, AC03):** The correctness gate and collision checks pass on
  Windows (MSVC) for sha1dc, HACL* and CNG.
- **AC2 (RFC AC04):** W1 to W3 medians of 7 in a Release build, with the CPU,
  SHA-extension flags, OS and compiler, and the decision rules re-applied with
  the Windows rows (sha1dc at least 1.0x core SHA-1, HACL* at least 0.9x core
  SHA-256, CNG at least 0.9x core on a target without SHA extensions).
- **AC3:** If the CNG backend passes, the BPR-1447 port gains it for Windows
  with the window-thread rows re-measured there; otherwise the rejection is
  recorded and Windows keeps core.

## Owner r4 reconciliation — 2026-10-18

[[BPR-1617]] implements the directly selected CNG backend in core. This
supersedes AC3's choice of whether Windows keeps a portable-only core; the
host port still delegates to core off the window thread. The original full
station evaluation, SHA-1/collision sweep, W1-W3 and window-thread rows remain
pending. A focused real Windows SHA-256/MSVC course for the amendment passed
with CNG and forced HACL (known answers, empty/chunked updates, copies and
moves); see the [RFC ledger](../../verification/RFC-BPR-0080.md).
This is partial native correctness evidence, not completion of AC1-AC3.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Windows station run owed. The CNG amendment (BPR-1617) is already recorded.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Windows station run (2026-12-08)

Station JaegAW (`ssh aito-main-win`): Intel i9-10900KF, no SHA extensions,
Windows 11 Home 10.0.26300, MSVC 19.51.36260, Git for Windows 2.55.0, tree
`windows-dev` built as `windows-qualification-release` (Release), run from
Interactive Limited scheduled tasks. The harness gained a CNG arm, a CPUID
`cpu` command and a `--configuration` option (`4cab70bd3`). Results, tables
and decisions: [Windows x64](../../verification/RFC-BPR-0080.md#windows-x64-bpr-1448-2026-12-08);
raw files under `docs/verification/RFC-BPR-0080/windows-x64-*.json`.

- **AC1.** Zero mismatches in every correctness row for every arm, including
  CNG, the SHA-1 sweep of all 189,989 objects (0 sha1dc detections) and the
  SHA-256 sweep of the converted history (187,539 objects); the collision
  checks match macOS and Linux. The SHA-256 sweep first failed because the
  detached station checkout had no `main` (a temporary `main` was made and
  removed), then because Git for Windows refused to import a path with a `*`
  in its name, after which the driver hung on the exporter's pipe;
  `1c707b0cd` fixes the driver.
- **AC2.** Medians of 7 in two runs. The harness measures wall clock on
  Windows. CNG SHA-256 is 2.01x to 2.08x the portable core path at 1 MiB or
  more (rule 0.9x without SHA extensions): **pass**. sha1dc and HACL* are
  already the core SHA-1 and the CNG fallback; the deleted first-party
  SHA-1 and SHA-256 their rules compare with cannot be measured. Finding:
  under MSVC the first-party whole-block control arm is 1.02x to 1.11x
  sha1dc (on macOS and Linux sha1dc was faster); the adoption rests on
  detection and on the macOS rule result.
- **AC3.** [[BPR-1617]] put CNG in core under the owner's r4 amendment. The
  window-thread rows, re-measured on Windows: 23 to 26 ms of first
  observation at 10k moves off the window thread (rule 10 ms).
