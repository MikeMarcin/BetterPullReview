---
schema: "implement-rfc.card.v1"
id: "BPR-2564"
title: "Verify and close RFC-BPR-0141"
status: "In Progress"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2561", "BPR-2562", "BPR-2563"]
closeout_for: ["RFC-BPR-0141"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0014-close-prepared-answers.md","draft_title":"Close prepared answers"}
---

# BPR-2564: Verify and close RFC-BPR-0141

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`.

Acceptance assessment for preparation runs and prepared answers, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A6).

## Intended verification

Judge every criterion on the composed application with the fixture agent. One live course with a real agent is run only if the owner asks for it, on a `freeze --live` build, because it spends their usage.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A newly babysat pull request has preparation on where an agent is set up; the first Babysit in a profile says once which questions may run, with which agent and under what budget, and Babysitting options… shows the same; with Agent preparation off for a pull request, babysitting starts no agent run for it under any observation; and with no agent set up nothing runs and the options say why. | Pending | Pending | Not implemented |
| **AC02:** A preparation run uses the same brief, built-in prompt and read-only grants as the pressed control of its kind, with other people's text marked as quoted data, and its record names babysitting as what started it. | Pending | Pending | Not implemented |
| **AC03:** No preparation run, and no content of any answer, results in a GitHub write, a changed worktree file, a Seen, a receipt, a disposition, a draft reply or an act; a fixture answer instructing each of these changes nothing. | Pending | Pending | Not implemented |
| **AC04:** Each kind starts on its stated condition and no other: a failed check that is not raised starts nothing; an update whose files are all uninteresting starts nothing; a pull request of mine with no associated local draft gets no evaluation; and a sixth changed conversation in one update is not asked about. | Pending | Pending | Not implemented |
| **AC05:** The same check on the same commit is asked about once; a seventh run for one pull request and a twenty-first for the profile within 24 hours do not start; two preparation runs never run at once; and reaching a limit is one quiet note. | Pending | Pending | Not implemented |
| **AC06:** With an agent that reports cost, no run starts once 5.00 dollars is reached in 24 hours; with one that does not, the options say the cost is not known and the counts still apply. | Pending | Pending | Not implemented |
| **AC07:** A run still going after 5 minutes is stopped; a failed, stopped or usage-limited run is not retried for that subject; and in each case the raise is delivered without an answer. | Pending | Pending | Not implemented |
| **AC08:** A raise with a run is delivered within 3 minutes of its cause, leading with the answer's first word when the answer arrived in time and with no other answer text; an answer that arrives later appears in the pull request. | Pending | Pending | Not implemented |
| **AC09:** A prepared answer is marked as prepared by babysitting with its commit and time, says when the head has moved since, is discarded with one press, and stopping, pausing or turning the option off cancels a run in flight. | Pending | Pending | Not implemented |
| **AC10:** The activity log names the answers prepared for a raise and lists each run with its kind, agent, duration and reported cost. | Pending | Pending | Not implemented |
| **AC11:** (amended 2026-12-10, [[BPR-2606]]: check tools withdrawn) Babysitting options… names no check tools; a prepared Why the check failed launches with no tools at all, and no kind of preparation run is given a tool of the agent's MCP configuration. | Pending | Pending | Not implemented |
| **AC12:** On a frozen build with the fixture agent, the owner accepts turning preparation on, a raise led by an answer's word, and the prepared answers where they wait. | Pending | Pending | Not implemented |

## Checkpoint, 2026-12-10 (run babysit-pr-v1-r1)

- Done: BPR-2561 (re-verified at `6425a8bac`) and BPR-2562 (`ac405d439`,
  finished `deabef736`). Amendment A6's live text is reconciled in
  RFC-BPR-0116, RFC-BPR-0119, RFC-BPR-0123 and `agent_entry_point`'s
  comment.
- Blocked: BPR-2563, so this closeout too. It depends on BPR-2080 (Ask why
  a check failed, built, parked in `40-parked` for its owner look, AC07)
  and BPR-2108 (Evaluate feedback, RFC-BPR-0123, in Backlog and not
  built). Its held raise with the answer's leading word (AC08) and the
  prepared check question's tools (AC11) come with it.
- AC12's owner look waits for BPR-2563: the raise led by an answer's word
  is Why the check failed's. The look freezes a fixture with a babysat
  pull request of mine with a failed check and a reviewed one with an
  update, so one build shows turning preparation on, the raise and the
  answers in the Agent tab and on a conversation.
- Next action: once BPR-2080 is accepted and BPR-2108 is done, ready and
  claim BPR-2563. The production port (`babysat_preparation_runner`) ends
  check_failure and evaluate_feedback runs as failed until then.
