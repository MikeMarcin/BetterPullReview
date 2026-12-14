---
schema: "implement-rfc.card.v1"
id: "BPR-2081"
title: "Verify and close RFC-BPR-0119"
status: "Done"
rfcs: ["RFC-BPR-0119"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0009-close-ask-why-a-check-failed.md","draft_title":"Close Ask why a check failed"}
depends_on: ["BPR-2080"]
closeout_for: ["RFC-BPR-0119"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"78158946b8be416bbd696d416f2ca601b76738fa","evidence":{"kind":"command","detail":"One press on bpr-whitespace on #240 opened the Agent tab with the failed check and head 09b3cab. The passing row had no action. qt_pull_request_overview_page and application_check_failure_public_path. The button asks the first suggested question. The selected row menu offers both questions. The application test checks the chip, the single check sent by each route, preservation of an unsent draft and unchanged GitHub reads."}},{"criterion":"AC02","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, core_agent_context_supplement, application_agent_launch_policy (test_a_check_question_is_one_fresh_tool_free_call). In the course, the turn's subject is check. The sent material has the name, producer, conclusion, details address, commit and the summary quoted with '> '. An injected instruction rides quoted."}},{"criterion":"AC03","outcome":"pass","revision":"78158946b8be416bbd696d416f2ca601b76738fa","evidence":{"kind":"observation","detail":"One tool-free turn, no new review comments, no change of state or head. The independent course closed #240 and deleted its branch. application_check_failure_public_path: the account's read operations are the same before the press and after both answers. The request carries no credential and says no log was downloaded. The path calls no GitHub effect, so there is no rerun or write."}},{"criterion":"AC04","outcome":"pass","revision":"78158946b8be416bbd696d416f2ca601b76738fa","evidence":{"kind":"observation","detail":"Installed Claude Code answered from the summary on #240, identified synthetic/checks.cpp line 3 and explicitly disclaimed opening either the file or the log. application_check_failure_public_path: the fixture agent cannot reach shader-lint's log. It says 'I could not read this check's log' and answers from the summary, shown as an ordinary answer, not an error."}},{"criterion":"AC05","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure (the_chip_follows_the_pull_request): moved past, gone, and unknown commit. present_asked_check re-decides on every accepted read. No composed course moves a head under an attached chip."}},{"criterion":"AC06","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, application_agent_launch_policy, application_writing_delivery, sqlite_workbench_settings_storage (test_check_failure_hook_migrates_from_forty), qt_settings_window: review.check-failure is its own built-in prompt. An edit reaches the next check question and no other prompt."}},{"criterion":"AC07","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"observation","detail":"The owner accepted check-control on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card."}}]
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

An offscreen macOS application with a fresh profile opened the disposable
MikeMarcin/BPR-Test #240 on head `09b3cabde2a6bb82a078af86c7ad3f09bf451259`.
The course used the composed application from `78158946b`, including the
uncommitted prompt import changes. A local extension of the second-account
course selected an installed Claude Code 2.1.345 entry (Haiku), verified
subscription sign-in and limited the tool-free launch to one turn.

The passing file check had no action. On the failed whitespace check one
press opened the Agent tab. The chip named the failed check, producer
and commit. The answer located trailing whitespace on line 3 of
`synthetic/checks.cpp` from the summary, said it had opened neither the file
nor the log, and suggested removing the whitespace. The local Git check
independently failed on that line. The head, comment counts and review
state were unchanged. The driver closed the draft and removed the branch.
The composed fixture, launch policy, settings storage and core checks
also passed. [[BPR-2080]] records the owner's decisions.

The installed-agent guide was paused before any owner step. The direct
course supersedes its request for this card.
