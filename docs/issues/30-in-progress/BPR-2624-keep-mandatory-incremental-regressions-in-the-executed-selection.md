---
schema: "implement-rfc.card.v1"
id: "BPR-2624"
title: "Keep mandatory incremental regressions in the executed selection"
status: "In Progress"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T4"}
---

# Keep mandatory incremental regressions in the executed selection

Review T4 at `75e0879dd`.

**Reproduced with a temporary two-test CMake project.** On the normal incremental profile I passed `--include-tests-regex '^diagnostic_context_age$' --tests-regex '^baseline$'`. Only `baseline` ran. The runner exited zero, marked the run complete, listed `diagnostic_context_age` in `focused_regressions` and removed it from `omitted_heavy`. The generic omitted list still exposes the missing test. This affects combined filters. The standard release invocation does not pass both for normal incremental runs.

## Acceptance

- **AC01** Reject filters that drop any required focused regression. The receipt accurately names included and omitted tests.
