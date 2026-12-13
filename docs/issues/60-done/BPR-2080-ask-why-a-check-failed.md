---
schema: "implement-rfc.card.v1"
id: "BPR-2080"
title: "Ask why a check failed"
status: "Done"
rfcs: ["RFC-BPR-0119"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0008-ask-why-a-check-failed.md"}
depends_on: []
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"67a0727005eec3fdf9f768b6cdb6ae3d3a086945","evidence":{"kind":"command","detail":"qt_pull_request_overview_page and application_check_failure_public_path. The button asks the first suggested question. The selected row menu offers both questions. The application test checks the chip, the single check sent by each route, preservation of an unsent draft and unchanged GitHub reads."}},{"criterion":"AC02","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, core_agent_context_supplement, application_agent_launch_policy (test_a_check_question_is_one_fresh_tool_free_call). In the course, the turn's subject is check. The sent material has the name, producer, conclusion, details address, commit and the summary quoted with '> '. An injected instruction rides quoted."}},{"criterion":"AC03","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"application_check_failure_public_path: the account's read operations are the same before the press and after both answers. The request carries no credential and says no log was downloaded. The path calls no GitHub effect, so there is no rerun or write."}},{"criterion":"AC04","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"application_check_failure_public_path: the fixture agent cannot reach shader-lint's log. It says 'I could not read this check's log' and answers from the summary, shown as an ordinary answer, not an error."}},{"criterion":"AC05","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure (the_chip_follows_the_pull_request): moved past, gone, and unknown commit. present_asked_check re-decides on every accepted read. No composed course moves a head under an attached chip."}},{"criterion":"AC06","outcome":"pass","revision":"df2919b0c39807c703cb10f3ebb5f6238f7d1f53","evidence":{"kind":"observation","detail":"core_check_failure, application_agent_launch_policy, application_writing_delivery, sqlite_workbench_settings_storage (test_check_failure_hook_migrates_from_forty), qt_settings_window: review.check-failure is its own built-in prompt. An edit reaches the next check question and no other prompt."}},{"criterion":"AC07","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"observation","detail":"The owner accepted check-control on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card."}}]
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

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: RFC-BPR-0128's ledger says Why did a check fail? has no row.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Direct verification and owner review, 2026-12-12

The old Overview render had the Agent tab in front of the actions.
The revised course at `fa2657908` opens Checks in Status, checks the visible
action against all five rows, selects shader-lint, presses the enabled
button and verifies the chip is visible. It waits for the saved conversation
before sending the first question. Both log cases passed without more
GitHub reads, including two repeats at seed 3141874376 and time scale 3.
The later change is confined to the test. The frozen app opens Overview
with the same checks. This session supersedes the earlier handoff.

The `check-answer`, `check-chip` and `check-control` reviews were ready in
session `f4e6c14907ed453c50b29a1a83f25d9e`, through event 15.
The state lives at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/state`.
The frozen build at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/review-samples-v001.nq6oa2o0` uses
`check-failure-v1` from `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.
No installed agent started. This session ended with the decisions below.

## Owner review on 2026-12-13

Session `f4e6c14907ed453c50b29a1a83f25d9e` returned through event 52.
The reviewed revision was `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.

- Accepted `check-answer` (`21ee3a5f-ac61-4f77-8715-04fd759e779c`).
- Accepted `check-chip` (`48071f51-b156-442b-bc6f-9aa010fcb850`).
- Rejected `check-control` (`65bed025-99c9-451f-b141-2e0947aab400`).

The owner accepted the chip and answer. The requested revision
to the control supersedes the original two-step behavior in AC01.
The action uses the Agent accent. It asks the first suggested question.
The context menu offers both. The check identity, commit and current
prompt are checked again on selection. The ordinary send protections
still apply. The earlier session ended and AC07 was reopened only for the
revised control.

## Follow-up on 2026-12-13

The owner’s earlier acceptances stand. The revised question is
`check-control` in session `5c54016c917eb50098a2852a42518985`
at `/Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/returned/state`.
All six questions were ready and protected at event 18.
The launcher’s offscreen check passed at `2092ff1f4349d5394a6a3affd835e89dcf614708`.
This is a Fixture agent build. No installed agent ran.

`python3 /Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/changes-v003.i0c3156l/launch-check-failure-v1.py`

## Revised decisions on 2026-12-13

Session `5c54016c917eb50098a2852a42518985` returned through event 31.
The reviewed revision was `2092ff1f4349d5394a6a3affd835e89dcf614708`.

- Accepted `check-control` (`0c83730d-62fb-4e11-9fd3-0b3527a92c0d`).

The handback at event 31 matches the frozen revision and each candidate fingerprint. The session ended and released the reviewed files at event 32.
