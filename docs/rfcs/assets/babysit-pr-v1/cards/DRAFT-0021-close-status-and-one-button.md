---
schema: "implement-rfc.card.v1"
id: "DRAFT-0021"
title: "Close status and one button per raise"
status: "Backlog"
rfcs: ["RFC-DRAFT-0007"]
depends_on: ["DRAFT-0019", "DRAFT-0020"]
closeout_for: ["RFC-DRAFT-0007"]
metadata: {"criteria": ["AC01", "AC02", "AC03", "AC04", "AC05", "AC06", "AC07", "AC08", "AC09"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Close status and one button per raise

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0007](../RFC-DRAFT-0007-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for the status, the one-write buttons and the hand-off to Address feedback.

## Intended verification

Judge every criterion on the composed application with the fixture agent. The one-write buttons are observed once on `MikeMarcin/BPR-Test` through an independent read, with the test account as the reviewer to ask again; what it creates it closes.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
