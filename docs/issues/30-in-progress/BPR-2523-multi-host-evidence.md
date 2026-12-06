---
schema: "implement-rfc.card.v1"
id: "BPR-2523"
title: "Record the checker's hostile-input, timing and pinned-install evidence on Windows and Ubuntu 26.04"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2521"]
priority: "P2"
platforms: ["win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"multi-host-evidence-and-closeout","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC04","AC07","AC09"]}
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
