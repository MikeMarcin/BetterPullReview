---
schema: "implement-rfc.card.v1"
id: "BPR-2569"
title: "Verify and close RFC-BPR-0144"
status: "In Progress"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2567", "BPR-2568"]
closeout_for: ["RFC-BPR-0144"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0021-close-status-and-one-button.md","draft_title":"Close status and one button per raise"}
---

# BPR-2569: Verify and close RFC-BPR-0144

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for the status, the one-write buttons and the hand-off to Address feedback.

## Intended verification

Judge every criterion on the composed application with the fixture agent. The one-write buttons are observed once on `MikeMarcin/BPR-Test` through an independent read, with the test account as the reviewer to ask again; what it creates it closes.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A babysat pull request's status opens from its Home mark, a raise's notification and the Pull Request menu, and states where it stands including where its response stands, what is wrong with the agent's claims marked as such, what the button will do and exactly one primary button; Check now reads the pull request at once; and no agent run starts to produce the status. | Pending | Pending | Not implemented |
| **AC02:** For each row of the button table, a fixture raise with those facts shows that button and no other as primary, decided by the core. | Pending | Pending | Not implemented |
| **AC03:** Rerun, Merge the base in and Ask again each send one write under a one-shot grant on a fresh read and never twice after a lost answer; and a pressed Merge the base in whose status said an approval would be dismissed is sent. | Pending | Pending | Not implemented |
| **AC04:** Address feedback and Fix the failure on a raise open the workflow at its current stage, onto a prepared evaluation where there is one, and Open the conflict opens the local draft at Merge target in; none of them writes to GitHub. | Pending | Pending | Not implemented |
| **AC05:** A run of the workflow that ends on a babysat pull request while I am not looking at it raises once, says what is ready and opens that stage; one that ends while I am looking at it raises nothing. | Pending | Pending | Not implemented |
| **AC06:** Babysitting starts no Implement, Iterate or publication, and a published response that makes the row Waiting raises nothing. | Pending | Pending | Not implemented |
| **AC07:** Turning Babysit on for a pull request with no associated local draft offers the folder once, and without one Rerun, Merge the base in, Ask again and Check now still work. | Pending | Pending | Not implemented |
| **AC08:** A raise's notification says what is wrong, opens the status and offers no write; the count of raised, unseen babysat pull requests shows on the application's icon and its menu bar or tray item and clears when I look; and a raised row shows its button without hover. | Pending | Pending | Not implemented |
| **AC09:** On a frozen build with the fixture agent, the owner accepts the status, the button on a raised row, a raise that opens a proposal and a raise that opens changes and replies ready to publish. | Pending | Pending | Not implemented |
