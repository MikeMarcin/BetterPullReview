---
schema: "implement-rfc.card.v1"
id: "DRAFT-0007"
title: "Close babysitting's two acts"
status: "Backlog"
rfcs: ["RFC-DRAFT-0002"]
depends_on: ["DRAFT-0005", "DRAFT-0006"]
closeout_for: ["RFC-DRAFT-0002"]
metadata: {"criteria": ["AC01", "AC02", "AC03", "AC04", "AC05", "AC06", "AC07", "AC08", "AC09", "AC10", "AC11", "AC12"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Close babysitting's two acts

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0002](../RFC-DRAFT-0002-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`.

Acceptance assessment for the babysitting grant, Rerun checks and Merge the base in, and reconciliation of the live text the [amendments](../AMENDMENTS.md) name (A2, A3).

## Intended verification

Judge every criterion on the composed application. AC11 is live on `MikeMarcin/BPR-Test` only, observed through an independent read. Establish first whether that repository runs a workflow that can time out or be cancelled and has a rule requiring the branch to be current; the repository's settings are not changed to make it so, and a missing precondition is parked for the owner as a wizard, not worked around. The owner's look (AC12) is an attended review on a frozen build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
