---
schema: "implement-rfc.card.v1"
id: "DRAFT-0012"
title: "Prepared answers for a pull request I reviewed"
status: "Backlog"
rfcs: ["RFC-DRAFT-0004"]
depends_on: ["DRAFT-0009", "DRAFT-0011"]
metadata: {"criteria": ["AC04", "AC08"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Prepared answers for a pull request I reviewed

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0004](../RFC-DRAFT-0004-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`.

What changed and Was this addressed as preparation runs: their starting conditions from the uninteresting-updates decision, the limit of 5 conversations per update, the brief about the interesting files, where each answer waits, and the held raise with the answer's leading word. Uses RFC-BPR-0116's runs as built.

## Intended verification

Host and Qt tests with the fixture agent through the composed window: an update with no interesting file starts nothing; six changed conversations start five runs; the answers wait in the Agent tab and on their conversations.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
