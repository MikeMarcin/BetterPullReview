# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-0168-native-delivery** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## notification-replay

Identify the current macOS notification bundle and verify its platform delivery and activation.

**Work:** `BPR-0168`

**Prerequisites:** None

**Completion:**

- Compare bundle bytes to the accepted executable and verify the notification contract on the replacement.
- The owner reads the exact Title and body without private text and clicks the macOS banner to focus the intended review. Inspect the resulting log and verdict.

**Boundary:** No scripted permission, foreground launch, platform click or real repository access. Use a tests-on fixture and a private wizard.
