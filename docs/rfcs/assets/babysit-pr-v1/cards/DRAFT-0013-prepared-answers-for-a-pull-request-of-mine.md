---
schema: "implement-rfc.card.v1"
id: "DRAFT-0013"
title: "Prepared answers for a pull request of mine"
status: "Backlog"
rfcs: ["RFC-DRAFT-0004"]
depends_on: ["DRAFT-0011", "DRAFT-0017"]
metadata: {"criteria": ["AC04", "AC08", "AC11", "AC12"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Prepared answers for a pull request of mine

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0004](../RFC-DRAFT-0004-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`, `AC11`, `AC12`.

Why the check failed and Evaluate feedback as preparation runs: started only for a failure that is raised and for a round that has ended on a pull request with an associated local draft; the held raise of at most 3 minutes and the closed set of words a notification may carry; proposals waiting unaccepted on their items; and the check tools of the agent, named in Babysitting options… and given to a prepared Why the check failed and to no other kind. Needs RFC-BPR-0119's check question (BPR-2080) and RFC-BPR-0123's Evaluate feedback (BPR-2108) built first; until then this card stays in Backlog. The use of check tools by a run nobody is present for is put to the owner first (P19).

## Intended verification

Host and Qt tests with the fixture agent: a quiet failure starts nothing, a pull request with no local draft gets no evaluation, a late answer appears after its raise. The launch of a prepared check question with and without check tools named. The owner's look (AC12) is an attended review on a frozen tests-on build; it never runs an installed agent.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
