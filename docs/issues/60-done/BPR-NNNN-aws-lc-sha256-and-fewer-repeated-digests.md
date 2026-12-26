---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "Use AWS-LC's SHA-256 in core and stop hashing the same input again"
status: "Done"
rfcs: ["RFC-BPR-0080"]
depends_on: ["BPR-1617"]
priority: "P2"
metadata: {"mandate_revision":"hashing-replacement-r6","related_cards":["BPR-1404","BPR-1447","BPR-1451"]}
acceptance: [{"criterion":"AC1: core uses AWS-LC's pinned assembly on macOS and Linux, HACL* as the fallback, CNG on Windows; symbols renamed and hidden","outcome":"pass","revision":"claude/faster-sha256","evidence":{"kind":"command","detail":"macOS Release and Linux GCC core-only CMake builds; nm shows only local bpr_awslc_ symbols and no CC_SHA256 reference in the core library. core_boundary_tests.py and dependency_modernization_tests.py pass. The Windows CMake build was not run; core's CNG sources and tests were built by a script with MSVC and pass."}},{"criterion":"AC2: every accelerated block function agrees with HACL*, and every digest, noexcept and copy rule is unchanged","outcome":"pass","revision":"claude/faster-sha256","evidence":{"kind":"command","detail":"core_sha256 and core_sha256_backend pass with ARM instructions, SSSE3, AVX, the portable build and CNG; the x86 SHA function passes under QEMU only. The seeded differential, 4,602 cases at seed 20261225, has no mismatch."}},{"criterion":"AC3: no input size the product hashes gets slower","outcome":"pass","revision":"claude/faster-sha256","evidence":{"kind":"command","detail":"docs/verification/RFC-BPR-0080/adopted-core-sizes.json: 18 sizes, one-shot and streamed, before and after on four machines. No size is slower on macOS or Linux. Windows above 55 bytes makes the same CNG calls and varies by up to 3% either way."}},{"criterion":"AC4: the window thread no longer repeats the same digests on each publish","outcome":"pass","revision":"claude/faster-sha256","evidence":{"kind":"command","detail":"Recorded calls in the Release large-review courses: first-tab 104,341 to 15,457; responsiveness 95,499 to 13,601; history over 489,091 in 78 s to 165,541 for the whole course. All three courses pass."}},{"criterion":"AC5: the boundary, documentation, dependency and packaging gates know the dependency, and its license ships","outcome":"pass","revision":"claude/faster-sha256","evidence":{"kind":"command","detail":"architecture_boundary_tests.py (190), dependency_modernization_tests.py (32, 1 skipped), package_runtime_tests.py (38, 2 skipped), binary_dependency_audit_contract and verify_documentation.py pass."}}]
---

# BPR-NNNN: AWS-LC's SHA-256 in core, and fewer repeated digests

The owner asked whether SHA-256 could be faster without changing a digest, and
answered the investigation on 2026-12-25:

> Yes AWS-LC is fine to take as a dependency

> We should also address the repeat hashing issue

[RFC-BPR-0080 r6](../../rfcs/amendments/RFC-BPR-0080-aws-lc-r6.md) is the rule.
Numbers, machines and decisions are in the
[report](../../verification/RFC-BPR-0080.md#aws-lc-in-core-and-fewer-repeated-digests-2026-12-25).

## Acceptance

- **AC1:** Core computes SHA-256 with AWS-LC's pinned assembly on macOS and
  Linux, with HACL* where the CPU has no accelerated path and in the portable
  build. Windows keeps CNG. No first-party block code; the assembly's symbols
  are renamed and hidden.
- **AC2:** Every accelerated block function agrees with HACL* on known answers and
  seeded differential input. Every digest, `noexcept` and copy rule is unchanged.
- **AC3:** No input size the product hashes gets slower.
- **AC4:** The window thread no longer hashes the same paths, bodies and
  identities again on each publish. Recorded call counts show it.
- **AC5:** The boundary, documentation, dependency and packaging gates know the new
  dependency, and its license and notice ship on macOS and Linux.

## Review of the window's change

The window keeps each accepted conversation's durable identities with the
accepted snapshot. Points checked:

- Body digests come from the read host. A refresh lays new bodies and their
  digests over the snapshot together, and an observation whose digests fail is
  dropped whole, so an edit of the same length is never missed.
- The identities are dropped where the read state was: a newly accepted
  snapshot, a refreshed conversation, a retired ledger. Rebuilding them also
  drops the read state, which holds indexes into them.
- An identity two threads share still joins no defect, and still takes the
  complete observation.
- A path's identity never changes, so a kept one cannot go stale. Each holder
  bounds how many it keeps.
- No request, grant, credential, mutation or publication path changed.

## Not done

- No machine here has x86 SHA instructions. That function passed under an
  emulator and has no timing.
- Windows does not use AWS-LC: its Windows files need NASM.
- Linux feedback bodies still use the system libcrypto (Q3).
