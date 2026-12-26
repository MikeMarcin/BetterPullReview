# Adopted amendment: AWS-LC's SHA-256 assembly in core

Owner instruction, 2026-12-25, r6, answering whether core may compile AWS-LC's
pinned upstream assembly:

> Yes AWS-LC is fine to take as a dependency

Follow-up the same day:

> We should also address the repeat hashing issue

## Source before amendment

- Source checkout revision: `0b6744c6b1006308b7756a9c79287f972182bd9e`.
- `docs/rfcs/RFC-BPR-0080-hashing-replacement.md` SHA-256 `5df43900a130fd25f261f0037bf94bc1c1a3974767839e196868de3841521884`.

## What changes

| Platform | Core SHA-256 before (r4) | Core SHA-256 now |
|---|---|---|
| macOS | CommonCrypto | AWS-LC, HACL* where the CPU has no accelerated path |
| Linux | HACL* | AWS-LC, HACL* where the CPU has no accelerated path |
| Windows | CNG | CNG; HACL* for a whole input that fits one block |
| `BPR_CORE_SHA256_PORTABLE=ON` | HACL* | HACL* |

- Core may compile AWS-LC v5.19.0's generated SHA-256 assembly, pinned file by
  file, and call its block functions from `src/core/src/sha256_awslc.cpp` only.
  No other AWS-LC code or API is admitted. Core gains no first-party SHA-256
  block code; it pads the last block, as every block-level caller must.
- CommonCrypto leaves core and the macOS feedback port, which now uses core.
  Only the designated live test tools still name it.
- HACL* keeps its two roles: the fallback, and the reference every accelerated
  function is tested against.
- AWS-LC's SHA-256 is widely deployed and well tested, not formally verified.
  Its published proofs cover SHA-384 and SHA-512.

## What does not change

Digests, persisted identities, `noexcept`, independent stream copies and moves,
and CNG's failure rules are as r4 left them. The AWS-LC and HACL* paths allocate
nothing, start no native object and cannot fail. The CPU query affects only
which function runs, never a digest, so r4's determinism reasoning covers it.
SHA-1 and its collision detection are out of scope. Q3 stands: Linux feedback
bodies still use the system libcrypto on the worker.

Windows does not take AWS-LC, because its Windows files need NASM, a build tool
this project does not use. Adding one is a separate question for the owner.

Evidence is in the [RFC report](../../verification/RFC-BPR-0080.md#aws-lc-in-core-and-fewer-repeated-digests-2026-12-25).
