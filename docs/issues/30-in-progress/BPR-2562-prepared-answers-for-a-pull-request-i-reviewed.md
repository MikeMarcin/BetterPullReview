---
schema: "implement-rfc.card.v1"
id: "BPR-2562"
title: "Prepared answers for a pull request I reviewed"
status: "In Progress"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2559", "BPR-2561"]
metadata: {"criteria":["AC04","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0012-prepared-answers-for-a-pull-request-i-reviewed.md"}
---

# Prepared answers for a pull request I reviewed

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`.

What changed and Was this addressed as preparation runs: their starting conditions from the uninteresting-updates decision, the limit of 5 conversations per update, the brief about the interesting files, where each answer waits, and the held raise with the answer's leading word. Uses RFC-BPR-0116's runs as built.

## Intended verification

Host and Qt tests with the fixture agent through the composed window: an update with no interesting file starts nothing; six changed conversations start five runs; the answers wait in the Agent tab and on their conversations.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Carried from BPR-2561

BPR-2561 AC02 moved here on 2026-12-09: a preparation run uses the same brief, built-in prompt, read-only grants and quoted data as the pressed control. It needs a production preparation port that launches a real run, which this card's briefs make possible. Set the Insights "started by babysitting" flag from that port.
