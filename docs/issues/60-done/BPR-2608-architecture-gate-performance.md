---
schema: "implement-rfc.card.v1"
id: "BPR-2608"
title: "Speed up the architecture gate and its contract"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2608--BPR-2608--d93462927858.json"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"6d6d9c8d1d68b0868ba431a6810012c85df63d71","evidence":{"kind":"command","detail":"Python 3.15.0, macOS M4 Pro, existing MASK pin. Five alternating fresh runs of scripts/verify_architecture_boundaries.py --root . --gate architecture over stable source inputs reduced median wall time from 11.308 to 9.794 seconds (13.4%) and CPU from 8.549 to 6.788 seconds (20.6%). The full architecture_boundary_contract CTest row passed 188 tests and used 153.05 seconds of user CPU and 6.81 system, against the same interpreter's original 187-test script run at 173.61 user and 4.92 system (10.5% lower total CPU). The CTest run shared the host with other work and took 259.30 seconds elapsed, against 210.87 in the baseline run."}},{"criterion":"AC02","outcome":"pass","revision":"6d6d9c8d1d68b0868ba431a6810012c85df63d71","evidence":{"kind":"command","detail":"The original and candidate production gate printed byte-identical zero-finding results and exited 0. Both CLI entry points also matched byte-for-byte on a staged mixed process-rule fixture (exit 1 and ordered diagnostics) and a missing root (exit 2), each with prefiltering on and off. Nine focused tests passed, including the added parity fixture and five lexer cases. The configured network-isolated CTest rows architecture_boundaries, architecture_boundary_contract, architecture_boundary_entry_contract, core_dependency_boundary, core_boundary_contract and cmake_dialect_contract passed. The entry contract exercises the missing or modified MASK payload refusal and always-pass and legacy-view controls. The kept-runner prefilter reads every source in the existing scope before excluding impossible matches. The alternate-process prefilter checks the same alternatives and emits the original pattern text."}}]
---

# Speed up the architecture gate and its contract

The owner clarified that BetterPullReview architecture check performance is
the goal. Keep the pinned engine and the behavior established by
[RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md).

- **AC01** The production architecture gate and its serial contract run faster
  on the same source tree and interpreter.
- **AC02** Findings keep their text and order. The gate keeps its source
  coverage, lexer behavior, prefilter control, exit codes and pinned engine
  integrity checks.

The paired contract replay alternated all 187 original cases between two
isolated Python 3.15.0 workers using the same pinned engine, test module and
fixture snapshot at `6d6d9c8d1`. Both workers passed all cases and their
final rule coverage checks. Summed case execution fell from 221.751 to 191.799
seconds elapsed (13.5%) and from 182.129 to 160.024 CPU seconds. The timing
covers case execution within each worker. A disposable run with the same
consumer rules and the AgentSkills engine at `349281dc` measured a median
production gate time of 8.464 seconds over five launches.
