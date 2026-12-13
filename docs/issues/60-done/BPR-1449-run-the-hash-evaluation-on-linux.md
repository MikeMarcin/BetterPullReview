---
schema: "implement-rfc.card.v1"
id: "BPR-1449"
title: "Run the hash evaluation on the Linux station"
status: "Done"
rfcs: ["RFC-BPR-0080"]
depends_on: ["BPR-1446"]
priority: "P2"
platforms: ["linux"]
metadata: {"mandate_revision":"hashing-replacement-r1","milestone_plan":{"id":"hashing-replacement-v1","path":"docs/rfcs/plans/hashing-replacement-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-1446--BPR-1453--810e9a5c8803.json"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"Linux x64 (i9-10900KF, Ubuntu 26.04 WSL2, GCC 15.2.0, Release -O3, OpenSSL 3.5.5): ctest -R '^hash_evaluation_' 3/3 pass; run_hash_evaluation.py --phases correctness,git,sweep,sweep256 --card BPR-1449 exit 0, zero mismatches for core, first-party block, sha1dc, libcrypto and Qt (SHA-1) and core, HACL*, libcrypto and Qt (SHA-256) across known answers (233), chunking (335), seeded differential (4,608), Git identities, trees and commits in both formats, 184,995 SHA-1 objects and 184,993 SHA-256 objects; sha1dc detects SHAttered and SHA-mbles while plain SHA-1 collides, core refuses them, sweep detections 0.","path":"docs/verification/RFC-BPR-0080/linux-x64-correctness.json"}},{"criterion":"AC2","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"run_hash_evaluation.py --phases throughput,window twice: W1-W3 medians of 7 in thread CPU time; sha_ni absent (AVX2 present), Ubuntu 26.04 LTS WSL2 kernel 6.18.33.2, GCC 15.2.0. Rules re-applied in docs/verification/RFC-BPR-0080.md 'Linux x64': libcrypto SHA-256 on 1 MiB or more 1.74x-2.21x core (run 2: 2.02x-2.07x; rule at least 0.9x without SHA extensions); sha1dc and HACL* are core on Linux; QCryptographicHash SHA-256 0.66x-0.82x. The Windows host was not idle (another agent compiling natively).","path":"docs/verification/RFC-BPR-0080/linux-x64-throughput-run2.json"}},{"criterion":"AC3","outcome":"pass","revision":"19d076f3dbe4c7100e68920c9b28bdeee0bbd3ab","evidence":{"kind":"observation","path":"docs/verification/RFC-BPR-0080.md","detail":"Q3 Accept on 2026-12-12, human decision 995f3c0c-c673-4813-8eb9-5422c1c45ad9 in session 87e0648c1b41789c1978a68a231a702e through handback 16. Ubuntu 26.04 WSL2 x64 Release with GCC 15.2 and OpenSSL 3.5.5, strict build, five focused CTest rows passed. Desktop ELF directly needs system libcrypto.so.3 and core ELF is independent. Overview fixture trace: 75/75 EVP calls on workers. Injected second-call refusal after poisoning the first digest recovered the whole batch. The public course passed with jitter seed 1449, two contention workers, threefold wait ceilings and 125% font width. Cold observation of 20,015 supplied digests hashed zero body bytes on the window thread."}}]
---

# BPR-1449: Run the hash evaluation on the Linux station

RFC: [RFC-BPR-0080](../../rfcs/RFC-BPR-0080-hashing-replacement.md), milestone
`station-evaluations`.

## Outcome

The BPR-1446 evaluation target runs on the Linux station (Comet Lake, expected
without SHA-NI, so it measures fallback paths), with a system libcrypto EVP
SHA-1 and SHA-256 arm added to the evaluation. The report gains the Linux rows.

## Acceptance

- **AC1 (RFC AC02, AC03):** The correctness gate and collision checks pass on
  Linux (GCC) for sha1dc, HACL* and libcrypto.
- **AC2 (RFC AC04):** W1 to W3 medians of 7 in a Release build, with
  `/proc/cpuinfo` `sha_ni`, the OS and compiler, and the decision rules
  re-applied with the Linux rows.
- **AC3:** The libcrypto backend's rule outcome is recorded. If it passes, RFC
  Q3 (link the system libcrypto directly) goes to the owner with the
  measurement, and the BPR-1447 port gains the backend only after an Accept;
  otherwise Linux keeps core.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Linux station run owed; no commit names it.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Linux station run (2026-12-07)

The station is the Windows 11 PC's Ubuntu 26.04 WSL2 guest (owner,
2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable from
ssh"): Intel i9-10900KF, no `sha_ni`. The harness gained a system libcrypto
arm (`4ce7d5063`; its `find_package` moved into the evaluation provider in
`0ab3df682`, as `dependency_modernization_contract` requires). Only
`bench_hash_evaluation` links libcrypto. The tree was the
`qualification-release` preset (Release, `-O3`, tests on) with
`-DBPR_HASH_EVALUATION=ON`, at `0ab3df682`.

```sh
ctest --test-dir build/qualification-release -R '^hash_evaluation_' -j1
python3 tests/hash_evaluation/run_hash_evaluation.py --build build/qualification-release \
  --repository . --card BPR-1449 --phases correctness,git,sweep,sweep256 --output linux-x64-correctness.json
python3 tests/hash_evaluation/run_hash_evaluation.py --build build/qualification-release \
  --repository . --card BPR-1449 --phases throughput,window --output linux-x64-throughput-runN.json
```

- AC1 passes: zero mismatches in every row; see the report's
  [Linux x64](../../verification/RFC-BPR-0080.md#linux-x64-bpr-1449-2026-12-07)
  section and [raw](../../verification/RFC-BPR-0080/linux-x64-correctness.json).
- AC2 passes: two throughput runs
  ([1](../../verification/RFC-BPR-0080/linux-x64-throughput-run1.json),
  [2](../../verification/RFC-BPR-0080/linux-x64-throughput-run2.json)), rules
  re-applied in the report. The WSL guest's load stayed below 1, but another
  agent was compiling natively on the same PC, so the machine was not idle;
  the decisions rest on thread-CPU ratios with a 2x margin over a 0.9x rule.
- AC3: the libcrypto backend **passes its rule** (1.74x to 2.21x core
  SHA-256 on inputs of 1 MiB or more; the site already moves body hashing
  off the window thread). So RFC Q3 goes to the owner. The BPR-1447 port
  gains the Linux backend only after an Accept; on a Reject, Linux keeps
  core and the rejection is recorded.

## Parked on human-review (2026-12-07)

One question, RFC-BPR-0080 Q3:

> The system libcrypto (OpenSSL 3.5.5 on Ubuntu 26.04) hashed SHA-256 2.0x
> faster than the core's HACL* on the Linux station, which has no SHA
> extensions (rule: at least 0.9x), with zero mismatches. Adopting it means
> the Linux application links libcrypto directly for the feedback body
> digests the host port computes off the window thread: libcrypto becomes a
> load-time requirement and a package dependency record (today only Qt's TLS
> plugin loads it). May the Linux build link the system libcrypto directly?
> Accept, or Reject to keep the core SHA-256 on Linux.

## Execution record

The owner answered **Accept** on 2026-12-12. The Linux GitHub adapter now uses
system libcrypto EVP SHA-256 for the feedback body digest port. The
[adoption check](../../verification/RFC-BPR-0080.md#linux-host-port-adoption-2026-12-12)
records the startup dependency, observed calls on the provider workers,
digest equivalence, whole-batch fallback and window-thread counters.
