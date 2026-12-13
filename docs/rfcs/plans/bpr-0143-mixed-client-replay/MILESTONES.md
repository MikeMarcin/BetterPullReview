# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-0143-mixed-client-replay** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## live-thread-round-trip

Establish what two GitHub clients see before and after ordinary review actions and local state loss.

**Work:** `BPR-0143`

**Prerequisites:** None

**Completion:**

- Reconcile existing mixed-client edits, replies, deletions and draft conflict evidence with accepted external identities.
- Exercise Resolve and Reopen from the actual composition on a disposable BPR-Test thread and independently verify GitHub state. Check viewed and unviewed behavior and explicit degradation for each applicable transport.
- Read a shared review in a fresh local profile and record exactly which GitHub content survived disposal of the previous application data.

**Boundary:** Use only synthetic MikeMarcin/BPR-Test records. Keep the owner profile and account selection untouched and never change collaborators. No manual sign-in may be simulated.
