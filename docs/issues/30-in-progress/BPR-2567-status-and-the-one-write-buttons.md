---
schema: "implement-rfc.card.v1"
id: "BPR-2567"
title: "Status and the one-write buttons"
status: "In Progress"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2553", "BPR-2555", "BPR-2556"]
metadata: {"criteria":["AC01","AC02","AC03","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0019-status-and-the-one-write-buttons.md"}
---

# Status and the one-write buttons

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC01`, `AC02`, `AC03`, `AC08`.

The status of a babysat pull request, assembled by the core from observed facts and prepared answers with no further agent run: where it stands, including where its response stands, what is wrong, what the button will do and one primary button; Check now; core's choice of the button for each raise; Rerun, Merge the base in and Ask again as pressed writes under the one-shot grant, on a fresh read, never sent twice, with what a pressed merge of the base will cost stated beforehand; the notification that says what is wrong and opens the status; the count of raised, unseen babysat pull requests on the application's icon and its menu bar or tray item; and the button on a raised Home row without hover. The buttons that open Address feedback are chosen here and wired by the hand-off card. A design round for the status comes first. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests, one per row of the button table. Contract and host tests for the three pressed writes, including a lost answer. Qt tests through the composed window for the status, the row button and the count. Uses the rerun and update-branch mutations of the acts cards and the existing reviewer request.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
