# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-2627-align-home-change-counts** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## aligned-counts

Home keeps one right edge for changes and history, regardless of the action a row offers.

**Work:** `BPR-2627`

**Prerequisites:** None

**Completion:**

- Reproduce the mismatch on synthetic Home rows and verify the fixed alignment with labelled and icon actions.
- Check focus, hover, opening and the ordinary and stretched font cases offscreen.

**Boundary:** Keep the correction in Qt layout and use the existing row roles and actions. Do not copy private pull request data.
