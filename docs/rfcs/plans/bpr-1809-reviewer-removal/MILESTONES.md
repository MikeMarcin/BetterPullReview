# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **bpr-1809-reviewer-removal** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## remove-request

People and the reviewer picker both withdraw a person's open request and say when GitHub refused or did not confirm it.

**Work:** `BPR-1809`

**Prerequisites:** None

**Completion:**

- Retain the core, REST, one-shot and lost-answer evidence for removal on both connections and servers.
- Exercise the visible People and picker actions, keyboard and accessibility, refusal and restoration, including the public path. Preserve the live BPR-Test result.
- Obtain the owner's separate judgments for People and the picker in a frozen build. Retain the team scope on its allocated successor BPR-2543.

**Boundary:** Do not change collaborators, ask for organization access or send live requests outside the designated repository. Team support was split into BPR-2543. The optional People re-request action remains separate from removal.
