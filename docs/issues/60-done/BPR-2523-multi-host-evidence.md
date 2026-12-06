---
schema: "implement-rfc.card.v1"
id: "BPR-2523"
title: "Record the checker's hostile-input, timing and pinned-install evidence on Windows and Ubuntu 26.04"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2521"]
priority: "P2"
platforms: ["win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"multi-host-evidence-and-closeout","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC04","AC07","AC09"]}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"4aa8749db","evidence":{"kind":"command","detail":"Windows and Linux part. Fresh clones of the pushed lane on JaegAW Windows 11 (Python 3.14.7) and its WSL2 Ubuntu 26.04 guest (the release documents' Ubuntu 26.04 host; Python 3.13.15). Engine tests from the pinned deployment 35 OK on each; every AC04 input (400,000-character comment, 1 MB one-line literal, unterminated comment, raw strings with delimiters, lone CR, NUL, each also with invalid UTF-8) through run_check and all six views under the 5 s limit: worst 2.85 s Windows, 2.33 s WSL2. The current gate with a 1 MB one-line literal in src/adapters/qt passes in 9.4 s / 8.6 s. Control: VerifyArchitectureBoundaries.cmake at 79aa8a652 with that file overflows the stack on Windows (0xC00000FD, no output; lines 6472-6475 alone crash at 6475) and segfaults on WSL2 (exit 139). docs/verification/RFC-BPR-0135.md, milestone multi-host-evidence-and-closeout."}},{"criterion":"AC07","outcome":"pass","revision":"4aa8749db","evidence":{"kind":"command","detail":"Windows: architecture gate cold 20.4 s (cold file cache), 9.5 s, 10.5 s; core 0.83/0.80/0.80 s; architecture_boundary_tests.py serial 185 OK in 226.4 s; core_boundary_tests.py 16 OK 0.36 s. WSL2 Ubuntu 26.04: 8.5/8.6/8.6 s; 0.59/0.56/0.56 s; 185 OK in 205.2 s; 16 OK 0.21 s. Former CMake gate on the same hosts 68.4 s and 50.8 s. Mac times recorded by BPR-2521/BPR-2522; architecture_boundary_contract declares no PROCESSORS."}},{"criterion":"AC09","outcome":"pass","revision":"4aa8749db","evidence":{"kind":"command","detail":"Windows and Ubuntu 26.04 part. Before deployment both gates exit 2 naming the skill and mask repair on each host; with the lock's payload digest changed, exit 2 naming the pinned and deployed payloads and mask repair. MASK origin/main f44b9d5 from a scratch clone with a scratch home (register with its reviewed plan, then mask repair: nothing to change) deployed cpp-architecture-rules 9c0b7c1, payload 97f880ca, and both gates passed through it (0 violations) on each host. The hosts' own MASK installs fail (state.invalid on ~/.mask; Windows also refuses the lock's workflow descriptor, agent gemini): an operational update on JaegAW for the owner, recorded in the verification file. Scratch checkouts unregistered and removed."}}]
---

# BPR-2523: Record the checker's hostile-input, timing and pinned-install evidence on Windows and Ubuntu 26.04

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `multi-host-evidence-and-closeout` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Native evidence the Mac cannot supply: the AC04 hostile inputs on Windows and Linux under the fixed per-input limit, the AC04 control (what `VerifyArchitectureBoundaries.cmake` at `79aa8a652` does on Windows with a 1 MB one-line literal in a Qt adapter source), cold gate time and each contract's serial time on the Windows host and the Ubuntu 26.04 host (AC07), and the pinned skill installed with the gate passing through it on both hosts (AC09).

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC04:** These inputs each finish without a crash, under a fixed per-input
  time limit, on macOS, Windows and Linux:
  - a 400,000-character comment span
  - a 1 MB one-line string literal
  - an unterminated comment
  - raw strings with delimiters
  - lone CR
  - NUL
  - invalid UTF-8

  As a control, the record states what `VerifyArchitectureBoundaries.cmake`
  at `79aa8a652` does on Windows with a 1 MB one-line literal in a Qt adapter
  source, which reaches the pattern at line 6475.

- **AC07:** Recorded observations, not budgets, are kept for:
  - the gate's cold run time on the Mac, the Windows host and the Ubuntu 26.04
    host
  - each contract's serial time on the same three hosts

  `architecture_boundary_contract` declares no `PROCESSORS` above 1.

- **AC09:** The engine package contains no BPR identifier, as enforced by a
  test.
  - `AgentSkills/skills/cpp-architecture-rules` passes the AgentSkills test
    runner and package privacy check.
  - BPR's `.mask.lock.json` pins `cpp-architecture-rules` as an ordinary
    install. No dev-link remains in `.mask.json`.
  - With the skill not deployed, or deployed at a version other than the lock,
    `architecture_boundaries` exits 2 and names the skill and `mask repair`.
    It neither passes nor reports violations.
  - The Mac, the Windows release host and the Ubuntu 26.04 host each record
    the pinned skill installed and the gate passing through it.
