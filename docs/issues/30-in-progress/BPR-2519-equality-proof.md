---
schema: "implement-rfc.card.v1"
id: "BPR-2519"
title: "Prove equality with the CMake gates on every contract case and 40 history commits"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2518"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"equality-proof","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC02","AC03"]}
---

# BPR-2519: Prove equality with the CMake gates on every contract case and 40 history commits

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `equality-proof` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Equality record: every case of both contracts through both checkers with identical violation sets; both checkers over the scan roots of the 40 most recent commits that changed either gate (exported with `git archive`); the same comparison with the prefilter off; D1-D4 each named with the check that recognises it. Rule coverage: each registered rule fired by a contract case or exempted with a reason, and adding a rule without either fails `architecture_boundary_contract`. While both checkers coexist a rule change lands in both and the comparison fails on drift.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC02:** The equality record shows identical violation sets from both
  checkers for every case of both contracts and for each of the 40 history
  commits. The only exceptions are D1–D4, each named with its recognising
  check. The same comparison with the prefilter off is also identical.

- **AC03:** The rule-coverage check lists every registered rule as fired by a
  contract case or exempted with a reason. Adding a rule without either fails
  `architecture_boundary_contract`.
