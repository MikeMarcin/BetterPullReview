---
schema: "implement-rfc.card.v1"
id: "DRAFT-0004"
title: "Close Babysit a pull request from Home"
status: "Backlog"
rfcs: ["RFC-DRAFT-0001"]
depends_on: ["DRAFT-0001", "DRAFT-0002", "DRAFT-0003"]
closeout_for: ["RFC-DRAFT-0001"]
metadata: {"criteria": ["AC01", "AC02", "AC03", "AC04", "AC05", "AC06", "AC07", "AC08", "AC09", "AC10"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Close Babysit a pull request from Home

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0001](../RFC-DRAFT-0001-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`.

Acceptance assessment for babysitting's watch, decision, raises, log and Home surface.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` with the test account as the reviewer: a failing required check, a review round and an approval, each raised or kept quiet as the table says.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
