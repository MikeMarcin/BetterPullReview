---
schema: "implement-rfc.card.v1"
id: "BPR-2568"
title: "A raise hands the response to Address feedback"
status: "In Progress"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2563", "BPR-2567", "BPR-2574"]
metadata: {"criteria":["AC04","AC05","AC06","AC07","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0020-a-raise-hands-the-response-to-address-feedback.md"}
---

# A raise hands the response to Address feedback

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC04`, `AC05`, `AC06`, `AC07`, `AC09`.

What babysitting adds to the Address feedback workflow and nothing of the workflow itself. Address feedback and Fix the failure on a raise open the workflow at its current stage, onto a prepared evaluation where there is one; Open the conflict opens the local draft at Merge target in. The status reads the workflow's stage. A run of the workflow that ends on a babysat pull request while I am not looking at it is a raise that says what is ready and opens that stage. Babysitting starts no Implement, Iterate or publication. Turning Babysit on for a pull request with no associated local draft offers the folder once. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the raise on a run's end and its absence while the pull request is in front. Host tests with the fixture agent that no stage advances without a press. Qt tests for each button's destination. The owner's look (AC09) is an attended review on a frozen tests-on build that serves a babysat changes-requested pull request with a matching worktree and a prepared evaluation; it runs the fixture agent.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
