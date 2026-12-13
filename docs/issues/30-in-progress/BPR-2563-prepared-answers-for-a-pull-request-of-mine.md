---
schema: "implement-rfc.card.v1"
id: "BPR-2563"
title: "Prepared answers for a pull request of mine"
status: "In Progress"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2561", "BPR-2565", "BPR-2080", "BPR-2108"]
metadata: {"criteria":["AC04","AC08","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0013-prepared-answers-for-a-pull-request-of-mine.md"}
---

# Prepared answers for a pull request of mine

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`, `AC11`, `AC12`.

Why the check failed and Evaluate feedback as preparation runs: started only for a failure that is raised and for a round that has ended on a pull request with an associated local draft; the held raise of at most 3 minutes and the closed set of words a notification may carry; proposals waiting unaccepted on their items; and the check tools of the agent, named in Babysitting options… and given to a prepared Why the check failed and to no other kind. Needs RFC-BPR-0119's check question (BPR-2080) and RFC-BPR-0123's Evaluate feedback (BPR-2108) built first; until then this card stays in Backlog. The use of check tools by a run nobody is present for is put to the owner first (P19).

## Intended verification

Host and Qt tests with the fixture agent: a quiet failure starts nothing, a pull request with no local draft gets no evaluation, a late answer appears after its raise. The launch of a prepared check question with and without check tools named. The owner's look (AC12) is an attended review on a frozen tests-on build; it never runs an installed agent.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Owner decision P19 (2026-12-07)

Accepted, asked as its own question: one Check tools list serves the pressed and the prepared check question, and naming a tool is the owner's statement that it is safe unattended ([import record](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)). This card's use of check tools no longer waits on the owner; it still waits on BPR-2080 and BPR-2108.

## Check tools withdrawn (2026-12-10, [[BPR-2606]])

The owner removed check tools (RFC-BPR-0143 is superseded; RFC-BPR-0141 AC11 is amended). A prepared Why the check failed launches with no tools at all, Babysitting options… names none, and the check-tools parts of the scope and verification above no longer apply.
