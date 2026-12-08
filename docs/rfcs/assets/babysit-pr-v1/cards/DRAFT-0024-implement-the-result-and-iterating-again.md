---
schema: "implement-rfc.card.v1"
id: "DRAFT-0024"
title: "Implement, the result and iterating again"
status: "Backlog"
rfcs: ["RFC-DRAFT-0008"]
depends_on: ["DRAFT-0023"]
metadata: {"criteria": ["AC04", "AC05", "AC06"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Implement, the result and iterating again

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0008](../RFC-DRAFT-0008-addressing-feedback-is-three-decisions.md), criteria `AC04`, `AC05`, `AC06`.

Implement as one press: dispositions accepted as shown, my answers in the brief, one change run over the items to fix under RFC-BPR-0115's rules, then the reply drafting and the drafted commit subject and description, with nothing asked in between and Stop throughout. The result: the changes with their attribution, a file not reverted counted as kept, and what was not done. Iterate… on the result as a further turn of the same Changes session followed by a redraft of the replies it affected, marking what changed and leaving what I edited by hand unless selected. Drafted replies as ordinary draft replies marked as the agent's until edited. Builds on change runs (BPR-2068), the fix run (BPR-2109) and reply drafts (BPR-2110). Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests with the fixture agent for the chain, a run that could not fix one item, Stop mid-run, and two rounds of Iterate… after hand edits to a file and a reply. A test that no commit, push or post happens anywhere in this card. Qt tests for the result.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
