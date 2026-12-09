---
schema: "implement-rfc.card.v1"
id: "BPR-2561"
title: "Preparation runs: consent, budget and admission"
status: "In Progress"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
metadata: {"criteria":["AC01","AC02","AC03","AC05","AC06","AC07","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0011-preparation-runs-consent-budget-and-admission.md"}
---

# Preparation runs: consent, budget and admission

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC01`, `AC02`, `AC03`, `AC05`, `AC06`, `AC07`, `AC09`, `AC10`.

Preparation on from the moment Babysit is turned on, where an agent is set up; the statement shown once at the first Babysit of a profile; Agent preparation in Babysitting options… and its default in Settings; the origin of a run recorded wherever a run is recorded; core's decision that a preparation run is due and its once-per-subject memory; the budget (6 per pull request and 20 per profile in 24 hours, one at a time, 5.00 dollars where cost is reported, 5 minutes) as settings; admission behind any run I started; cancellation on stop, pause or the option turned off; the prepared mark, the moved-head statement and discard; the log's run list. Built and verified with the fixture agent. The owner settled that turning Babysit on is the press (D07); the budget's numbers are proposals and are settings. Establish, do not assume: which agents report a cost, and where one admission point can hold every preparation run of a profile. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the budget and the once-per-subject rule with supplied times. Host tests with the fixture agent, including one scripted to fail, one to exceed 5 minutes and one to report a usage limit, and a fixture answer that instructs each forbidden effect (AC03).

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
