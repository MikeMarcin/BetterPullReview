---
schema: "implement-rfc.card.v1"
id: "BPR-2519"
title: "Prove equality with the CMake gates on every contract case and 40 history commits"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2518"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"equality-proof","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC02","AC03"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"66c05a7b5b5667f98894fb718ea450dda2dc225d","evidence":{"kind":"command","detail":"Equality record (docs/verification/RFC-BPR-0135.md, RFC-BPR-0135-equality/contracts.json and history.json), macOS only. BPR_BOUNDARY_CHECKER=compare: architecture contract Ran 180 of 180 OK, 1,145 comparisons each with prefilter on and off: 1,127 identical sets (2 after a CMake string(SUBSTRING) stop with identical sets), 18 D2 (script stopped reading a missing file; new set holds 'required file is missing: <path>' and every old message), 0 undeclared; core contract 16 OK, 189 comparisons: 188 identical, 1 D4 (script stopped at its first FATAL_ERROR; new list starts with it). boundary_equality.py history over the 40 most recent commits changing either gate (82db87257..004910e4b, git archive of scan roots plus the three named files): 160 of 160 identical (both gates, prefilter on and off; 315 old-tree architecture violations agreed). D1 and D3 did not occur; every D1-D4 recogniser is tested in boundary_equality_tests.py (21 OK), D4's generator-expression part against the real core script. Drift control: a changed core message fails the compare-mode core contract."}},{"criterion":"AC03","outcome":"pass","revision":"66c05a7b5b5667f98894fb718ea450dda2dc225d","evidence":{"kind":"command","detail":"Contract part: with the Python checker (python or compare mode) each contract's full run lists every registered rule fired by no case with its own message and not exempted in tests/scripts/boundary_rule_coverage.py; exemptions are empty and the compare runs report no finding (172 architecture rules, 7 core). Negative controls: an extra unfired rule fails architecture_boundary_tests.py (python mode, RULE COVERAGE ..., FAILED, exit 1) and core_boundary_tests.py (exit 1). The CTest row architecture_boundary_contract runs the CMake script until BPR-2521 switches it to the Python checker, which turns the check on in the row."}}]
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
