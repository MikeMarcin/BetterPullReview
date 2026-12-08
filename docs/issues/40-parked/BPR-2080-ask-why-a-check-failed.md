---
schema: "implement-rfc.card.v1"
id: "BPR-2080"
title: "Ask why a check failed"
status: "Parked"
rfcs: ["RFC-BPR-0119"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0008-ask-why-a-check-failed.md"}
depends_on: []
parked_on: "human-review"
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"qt_pull_request_overview_page (test_ask_why_a_check_failed) and application_check_failure_public_path on check-failure-v1: Ask why it failed is on build-linux, shader-lint and build-windows (failed, failed, timed out) and not on build-mac or deploy-preview. The press shows a chip naming the check and b20cb44, and the turn count does not move."}},{"criterion":"AC02","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, core_agent_context_supplement, application_agent_launch_policy (test_a_check_question_is_one_fresh_tool_free_call). In the course, the turn's subject is check. The sent material has the name, producer, conclusion, details address, commit and the summary quoted with '> '. An injected instruction rides quoted."}},{"criterion":"AC03","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"application_check_failure_public_path: the account's read operations are the same before the press and after both answers. The request carries no credential and says no log was downloaded. The path calls no GitHub effect, so there is no rerun or write."}},{"criterion":"AC04","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"application_check_failure_public_path: the fixture agent cannot reach shader-lint's log. It says 'I could not read this check's log' and answers from the summary, shown as an ordinary answer, not an error."}},{"criterion":"AC05","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure (the_chip_follows_the_pull_request): moved past, gone, and unknown commit. present_asked_check re-decides on every accepted read. No composed course moves a head under an attached chip."}},{"criterion":"AC06","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, application_agent_launch_policy, application_writing_delivery, sqlite_workbench_settings_storage (test_check_failure_hook_migrates_from_forty), qt_settings_window: review.check-failure is its own built-in prompt. An edit reaches the next check question and no other prompt."}},{"criterion":"AC07","outcome":"pending","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"artifact","detail":"Frozen tests-on build bpr-2080-check-failure-v001 at /Users/jaeger/bpr-2080-check-failure-v001.i59x1snc serving check-failure-v1 with the fixture agent. It waits on the owner's Accept or Reject on the control, the chip and an answer. The attended-review session is not opened."}}]
---

# Ask why a check failed

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0119](../../rfcs/RFC-BPR-0119-ask-the-agent-why-a-check-failed.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

The control on failing check rows; the chip and its prompts; the check as a fifth question subject; the brief built from what BPR already holds, with provider text as quoted data; the stale and removed states; and its own built-in prompt, `review.check-failure`. BPR downloads no log and passes no credential. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for which rows offer the control and for the new subject. The request log of a fixture session shows no log download. A fixture agent with and without access to the log. The owner's look (AC07) is an attended review on a frozen build serving a pull request with a failed check.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/agent-assistance-v1/IMPLEMENTATION_PROMPT.md).

## Review handoff (AC07)

Implemented in `c15133b5c` and `4609307e1`, resealed and recorded in
`df2919b0c`; evidence in [RFC-BPR-0119](../../verification/RFC-BPR-0119.md).
Frontend-design was loaded before the Qt work.

Frozen tests-on build `bpr-2080-check-failure-v001`, root
`/Users/jaeger/bpr-2080-check-failure-v001.i59x1snc`, launched with
`python3 /Users/jaeger/bpr-2080-check-failure-v001.i59x1snc/launch.py`. It serves
check-failure-v1 with the fixture agent and opens the pull request on its Overview.
Session line: Frozen from df2919b0c398 “Reseal the app manifest pin and record
RFC-BPR-0119's runs (BPR-2080)” (2026-12-08T05:10:39-08:00).

No attended-review session is open yet. When one opens, it needs a fresh
`--state` directory and asks three Accept/Reject questions, each carrying the
session line:

1. The control: in Overview › Checks, select shader-lint (failed). **Ask why it
   failed** sits beside **Open check details**. Select build-mac (passed): the
   button is not there.
2. The chip: press it. The Agent tab shows "Check shader-lint (outside-ci):
   Failed on b20cb44" with the check's own prompt chips (Why did this fail?,
   Did this change cause it?). Nothing is sent.
3. An answer: press Why did this fail?. The fixture agent says it could not read
   the log and answers from the provider's summary, shown as an ordinary answer.
   Asked about build-linux, it says it read the log with its own access.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: RFC-BPR-0128's ledger says Why did a check fail? has no row.
This is a read-only tracker audit: it changes no status, folder or metadata.
