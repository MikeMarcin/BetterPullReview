---
schema: "implement-rfc.card.v1"
id: "BPR-2081"
title: "Verify and close RFC-BPR-0119"
status: "Parked"
rfcs: ["RFC-BPR-0119"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0009-close-ask-why-a-check-failed.md","draft_title":"Close Ask why a check failed"}
depends_on: ["BPR-2080"]
closeout_for: ["RFC-BPR-0119"]
parked_on: "human-review"
---

# BPR-2081: Verify and close RFC-BPR-0119

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0119](../../rfcs/RFC-BPR-0119-ask-the-agent-why-a-check-failed.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

Acceptance assessment for asking the agent why a check failed.

## Intended verification

Judge every criterion on the composed application, and with an installed agent on a real failed check on `MikeMarcin/BPR-Test`.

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
| **AC07:** On a frozen build serving a pull request with a failed check, the owner accepts the control, the chip and an answer. | The owner accepted the chip and answer and then the revised control. See [[BPR-2080]] for the decision IDs. | Owner accepted | `2092ff1f4` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Closeout; waits on BPR-2080.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Verification on 2026-12-13

On MikeMarcin/BPR-Test #234 the composed application offered the action on a failed whitespace check and omitted it on a passing file check. The reader stopped before sending. The [verification record](../../verification/RFC-BPR-0119.md) covers the live command, cleanup and fixture answers. An installed-agent answer on a real failure remains open.

The installed-agent exercise can spend provider usage. The guide uses
a separate live profile at `06ef6b826` and disposable test data. Its
launcher passed the self-test and offscreen startup check. No installed
agent was asked. The guide is active as `3a2fd1a6-47fb-4ec7-ac06-ce8224b35a03`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/installed/state`. Enter no credentials in the guide.
