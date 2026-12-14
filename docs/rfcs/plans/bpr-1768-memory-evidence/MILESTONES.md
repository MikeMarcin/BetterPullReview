# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-1768-memory-evidence** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## memory-evidence

A sustained in-process review workload distinguishes memory regressions from allocator retention on the selected native platforms.

**Work:** `BPR-1768`

**Prerequisites:** None

**Completion:**

- Trace the surviving raw evidence and current binaries, allocator, runtime, fixture and real application lifetime. Preserve the existing ownership, cache, source, latency and historical process limits.
- Establish what each observation measures. Reproduce held, released and cross-thread controls before attributing coverage to an allocation counter.
- Demonstrate a justified signal across native workloads and a failing independent deliberate leak, retaining cold and warm samples, costs and false positives.
- Verify a causal product improvement or an owner-approved test amendment. Retain original failures and qualify only the demonstrated limits.

**Boundary:** No production collection hooks, process or child policy changes, or relaxed limits. Keep unqualified claims and missing artifacts visible. The original RFC remains closed.
