---
schema: "implement-rfc.card.v1"
id: "BPR-2624"
title: "Keep mandatory incremental regressions in the executed selection"
status: "Done"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T4"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"46c7e76001f2581242657828d45e755620a923b7","evidence":{"kind":"command","detail":"macOS dev CTest passed test_suite_runner_contract with a real small CTest preset. Narrowing out one or all required incremental rows refuses the run, and a diagnostic filter names only executed regressions and actual omissions."}}]
---

# Keep mandatory incremental regressions in the executed selection

Review T4 at `75e0879dd`.

**Reproduced with a temporary two-test CMake project.** On the normal incremental profile I passed `--include-tests-regex '^diagnostic_context_age$' --tests-regex '^baseline$'`. Only `baseline` ran. The runner exited zero, marked the run complete, listed `diagnostic_context_age` in `focused_regressions` and removed it from `omitted_heavy`. The generic omitted list still exposes the missing test. This affects combined filters. The standard release invocation does not pass both for normal incremental runs.

## Acceptance

- **AC01** Reject filters that drop any required focused regression. The receipt accurately names included and omitted tests.
