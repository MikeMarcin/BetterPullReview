# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-2101-agent-disk-use** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## agent-disk-use

Authors can see and bound agent disk use and choose cleanup when a pull request leaves their list.

**Work:** `BPR-2101`

**Prerequisites:** None

**Completion:**

- Insights reports bounded workspace and scratch measurements. Settings offers manual and automatic cleanup, including the retained size cap and the selected departure states.
- Cleanup only touches the departing pull request's eligible owned data. Active work, changes, pending proposals, unverifiable paths and transcripts stay protected.
- The owner accepts the Insights disk section and Settings cleanup rows in separate judgments on a frozen build.

**Boundary:** Use the existing agent storage contracts, preserve unrelated pull requests and limit destructive verification to test fixtures.
