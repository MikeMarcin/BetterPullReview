---
schema: "implement-rfc.card.v1"
id: "BPR-2081"
title: "Verify and close RFC-BPR-0119"
status: "In Progress"
rfcs: ["RFC-BPR-0119"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0009-close-ask-why-a-check-failed.md","draft_title":"Close Ask why a check failed"}
depends_on: ["BPR-2080"]
closeout_for: ["RFC-BPR-0119"]
---

# BPR-2081: Verify and close RFC-BPR-0119

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0119](../../rfcs/RFC-BPR-0119-ask-the-agent-why-a-check-failed.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

Acceptance assessment for asking the agent why a check failed.

## Intended verification

Judge every criterion on the composed application, and with an installed agent on a real failed check on `MikeMarcin/BPR-Test`.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/agent-assistance-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `a9663a706fd72061f60b615bd8e749ee0ddb66b5`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Only failed, timed-out, cancelled and action-required check rows offer Ask why it failed. Pressing it opens the Agent tab with a chip naming the check and its commit and asks the first available suggested question. The row context menu offers the check’s suggested questions. | The button asks the first suggested question. The selected row menu offers both questions. The application test checks the chip, the single check sent by each route, preservation of an unsent draft and unchanged GitHub reads. | Pass (fixture) | `67a072700` |
| **AC02:** A question asked with the chip has the check as its subject, and its brief carries the check's name, producer, conclusion, summary and details address, with the provider's text marked as quoted data. | `core_check_failure`, `core_agent_context_supplement`, `application_agent_launch_policy` (`test_a_check_question_is_one_fresh_tool_free_call`); course: subject `check`, the material carries name, producer, conclusion, details address, commit and the `> `-quoted summary, an injected instruction rides quoted | pass (fixture) | `df2919b0c` |
| **AC03:** BPR requests no log and passes no credential for the question, and no rerun or GitHub write exists on this path. | Course: the account's read operations are equal before the press and after both answers; the request carries no credential and says no log was downloaded; the path calls no GitHub effect | pass (fixture) | `df2919b0c` |
| **AC04:** An agent that cannot read the log produces an answer saying so, shown as a claim, and not an error state. | Course: the fixture agent without access to shader-lint's log says "I could not read this check's log" and answers from the summary as an ordinary answer | pass (fixture) | `df2919b0c` |
| **AC05:** The chip says when the head has moved past the check's commit, and a check gone from the current result set removes it. | `core_check_failure` (`the_chip_follows_the_pull_request`); `present_asked_check` re-decides on every accepted read. No composed course moves a head under a chip | pass (core and code path) | `df2919b0c` |
| **AC06:** The operation is briefed by its own built-in prompt, whose edit reaches the next check question and no other prompt. | `core_check_failure`, `application_agent_launch_policy`, `application_writing_delivery`, `sqlite_workbench_settings_storage` (`test_check_failure_hook_migrates_from_forty`), `qt_settings_window` | pass (fixture) | `df2919b0c` |
| **AC07:** On a frozen build serving a pull request with a failed check, the owner accepts the control, the chip and an answer. | The owner accepted the chip and answer on December 13. The revised control awaits review on [[BPR-2080]]. | Pending | `67a072700` |

Still open for closeout: the owner's AC07 verdict, and the card's run with an
installed agent on a real failed check on `MikeMarcin/BPR-Test` (not run: it
spends the owner's agent usage). Evidence ledger:
[RFC-BPR-0119](../../verification/RFC-BPR-0119.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Closeout; waits on BPR-2080.
This is a read-only tracker audit: it changes no status, folder or metadata.
