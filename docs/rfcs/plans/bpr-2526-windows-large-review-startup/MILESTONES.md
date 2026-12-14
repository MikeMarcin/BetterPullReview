# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-2526-windows-large-review-startup** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## startup-and-history

Identify the Windows large-review regression and verify the first Home render and history shutdown under the optimized Release workload.

**Work:** `BPR-2526`, `BPR-2584`

**Prerequisites:** None

**Completion:**

- Compare native startup measurements, isolate the regression and fix it against the existing Windows limits or obtain an explicit owner decision on a justified platform budget.
- Identify the cause of history shutdown input gaps and verify the fix or exclusion with native evidence.
- Run the relevant Windows Release courses solo and in the full suite across three runs. Retain failures and distinguish the specific rows from whole-suite success.

**Boundary:** Do not relax a timing limit or infer a waiver. Use a private profiling copy and leave the native qualification source and evidence intact.
