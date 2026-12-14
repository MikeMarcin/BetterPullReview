# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-1789-windows-desktop-launch** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## desktop-launch

A Windows desktop launch shows the application without a console, while redirected diagnostics and the command-line program remain available.

**Work:** `BPR-1789`

**Prerequisites:** None

**Completion:**

- Recheck desktop and command-line subsystem configuration and MSVC startup.
- Verify a Windows Explorer or Start menu launch and that a parent capturing standard error still receives application diagnostics.

**Boundary:** Use the original card’s native launch criterion. Keep the MSI installation and scope tests with BPR-1788.
