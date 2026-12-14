---
schema: "implement-rfc.card.v1"
id: "BPR-2561"
title: "Preparation runs: consent, budget and admission"
status: "Done"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
metadata: {"criteria":["AC01","AC02","AC03","AC05","AC06","AC07","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0011-preparation-runs-consent-budget-and-admission.md"}
acceptance: [{"criterion": "AC01", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "application_babysitting_public_path: the profile's first Babysit shows the statement once in the core's words (the agent, the four questions and the budget, or why nothing runs), a newly babysat pull request has Agent preparation on, Babysitting Options... shows it with the same words and OK turns it off and on, and the Settings default turns it off for new ones. qt_babysitting_preparation_widgets: with no agent the options say why nothing runs, even with the option off. core_babysitting_preparation and application_babysitting_preparation_host: with the option off, or no agent, prepare is refused and the port is never called."}}, {"criterion": "AC03", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "application_babysitting_preparation_host: a fixture answer instructing a GitHub write, a worktree change, a Seen, a receipt, a disposition, a draft reply and each act changes nothing: no provider request, act, store change beyond the run's own record, or notification. The host has no path from answer text to an effect; the answer reaches only its observer. Read-only grants of a real run belong to AC02."}}, {"criterion": "AC05", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "core_babysitting_preparation with supplied times: the same kind, subject and head is asked about once; a seventh for one pull request and a twenty-first for the profile within 24 hours are refused and admitted again once the window passes. application_babysitting_preparation_host: two never run at once (FIFO queue), a run waits behind a run I started, and reaching a limit is one quiet log note, not a notification."}}, {"criterion": "AC06", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "Established: only Claude Code reports cost (total_cost_usd in its result frame); Codex, Antigravity and the plain-text harness do not. core_babysitting_preparation: with an agent that reports cost, nothing starts once $5.00 is reached in 24 hours; with one that does not, only the counts apply. qt_babysitting_preparation_widgets: the options say the cost is not known and the counts still apply."}}, {"criterion": "AC07", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "application_babysitting_preparation_host: a run past 5 minutes on the host's own timer is stopped through the port and its late answer dropped; a failed, stopped or usage-limited run is not retried for that subject; none notifies, so the raise goes without an answer."}}, {"criterion": "AC09", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "qt_babysitting_preparation_widgets and application_babysitting_public_path: the prepared mark names babysitting, the commit and the time, says when the head has moved since, and one press of Discard dispatches the run. application_babysitting_preparation_host: discard keeps the run's record; stopping, Pause and the option turned off cancel a run in flight through the port. Where each answer waits (and so where the mark is shown) is BPR-2562's and BPR-2563's."}}, {"criterion": "AC10", "outcome": "pass", "revision": "568653370", "evidence": {"kind": "command", "detail": "application_babysitting_public_path and qt_babysitting_preparation_widgets: a raise's log entry names the answers prepared for it, and the run list gives each run's kind and subject, agent, duration, reported cost (Not reported where none) and result, newest first."}}]
---

# Preparation runs: consent, budget and admission

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC01`, `AC02`, `AC03`, `AC05`, `AC06`, `AC07`, `AC09`, `AC10`.

Preparation on from the moment Babysit is turned on, where an agent is set up; the statement shown once at the first Babysit of a profile; Agent preparation in Babysitting options… and its default in Settings; the origin of a run recorded wherever a run is recorded; core's decision that a preparation run is due and its once-per-subject memory; the budget (6 per pull request and 20 per profile in 24 hours, one at a time, 5.00 dollars where cost is reported, 5 minutes) as settings; admission behind any run I started; cancellation on stop, pause or the option turned off; the prepared mark, the moved-head statement and discard; the log's run list. Built and verified with the fixture agent. The owner settled that turning Babysit on is the press (D07); the budget's numbers are proposals and are settings. Establish, do not assume: which agents report a cost, and where one admission point can hold every preparation run of a profile. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the budget and the once-per-subject rule with supplied times. Host tests with the fixture agent, including one scripted to fail, one to exceed 5 minutes and one to report a usage limit, and a fixture answer that instructs each forbidden effect (AC03).

## Checkpoint, 2026-12-09

Candidate `568653370` on `worktree-agent-ae7aa4feb9fcacfa4` (rebased on
`d48a821e0`). Delivered: the core admission, budget and once-per-subject
memory (`babysitting_preparation`), persistence (`babysitting.sqlite3`
version 3), the host's preparation port, timer, queue and cancellation, the
Insights census of runs I started, and the Qt surfaces (Agent preparation
in Babysitting Options... and Settings, the first-Babysit statement, the
budget in Settings, the log's run list, the prepared mark). The frontend
design skill was loaded before the Qt work.

Verified: `core_babysitting`, `core_babysitting_acts`,
`core_babysitting_preparation`, `application_babysitting_host`,
`application_babysitting_preparation_host`, `sqlite_babysitting_store`,
`qt_babysitting_preparation_widgets`,
`application_babysitting_public_path`, `core_insights_agents`,
`application_insights_host`, `sqlite_insights_agents_storage`,
`application_review_round_trip_composition_contract` (resealed),
`architecture_boundaries`, `coding-format-check` and
`scripts/verify_test_waits.py`.

Open: AC02 needs a production preparation port that launches a real run
with each kind's brief, built-in prompt and read-only grants; the kinds'
briefs are BPR-2562's and BPR-2563's. Both depend on this card, so either
the port and AC02's evidence move to them, or they start against this
candidate. Babysitting reads only pull requests of mine (RFC-BPR-0138), so
What changed and Was this addressed have no subject to run on until
BPR-2562 widens it.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).


## AC02 moved

AC02 (a run uses the pressed control's brief, prompt and read-only grants) moved to [[BPR-2562]] on 2026-12-09: no production run can launch until a kind's brief exists, which is that card's work.

## Statement rewritten (owner, 2026-12-10)

The owner rejected the first-Babysit statement in attended session
`2d1c5af48444aeb7841f14035f14d7a3`: "Too long, too slop. Have
technical-writer simplify it." `core::babysat_preparation_statement` and
`babysat_preparation_budget_words` now say the same facts in four short
sentences: the agent prepares answers to the four questions, it writes
nothing to GitHub or your files (and which check tools Why the check failed
can use, when there are any), the limits, and where to turn it off. With
Claude Code and the default budget:

> While babysitting, Claude Code prepares answers to Why the check failed,
> Evaluate feedback, What changed and Was this addressed. It writes nothing
> to GitHub or your files. Limits: 6 runs per pull request and 20 in 24
> hours, 5 minutes each, $5.00 in 24 hours. Turn this off in Babysitting
> Options or Settings.

An agent that does not report cost ends the limits with "The cost is not
known, so only the run limits apply." With no agent: "No agent is set up, so
babysitting prepares no answers. Set one up in Settings." One at a time is
no longer said; the queue still holds it (AC05). AC01 and AC06 hold:
`core_babysitting_preparation` and `qt_babysitting_preparation_widgets`
pass with the new words. The new words go back to the owner as a new look.


The shortened first-Babysit statement: owner Accept, attended review e5ef42388bc4d3a1eb6e80d78c941935, 2026-12-10.
