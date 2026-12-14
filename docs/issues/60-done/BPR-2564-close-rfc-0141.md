---
schema: "implement-rfc.card.v1"
id: "BPR-2564"
title: "Verify and close RFC-BPR-0141"
status: "Done"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2561", "BPR-2562", "BPR-2563"]
closeout_for: ["RFC-BPR-0141"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0014-close-prepared-answers.md","draft_title":"Close prepared answers"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"568653370134178575d9f80c1c2bfaa9578545d4","evidence":{"kind":"command","detail":"First Babysit statement and per-profile choice, [[BPR-2561]]. The owner accepted the shortened statement. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC02","outcome":"pass","revision":"d37e72cd2df8fd452f5088285c25196fd06a5a70","evidence":{"kind":"command","detail":"The reviewed desktop course checks both returning prompts and quoted context. [[BPR-2563]] covers the check and feedback invocations with read-only grants. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC03","outcome":"pass","revision":"89eb57504b084190b5fc62e34b16021563c09ed4","evidence":{"kind":"command","detail":"Host isolation with a hostile answer, reviewed PR mutation counters, Seen checks and no saved feedback before a decision. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC04","outcome":"pass","revision":"89eb57504b084190b5fc62e34b16021563c09ed4","evidence":{"kind":"command","detail":"Interesting changes and at most five eligible conversations, raised check, completed round, stale and missing associations. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC05","outcome":"pass","revision":"568653370134178575d9f80c1c2bfaa9578545d4","evidence":{"kind":"command","detail":"Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC06","outcome":"pass","revision":"568653370134178575d9f80c1c2bfaa9578545d4","evidence":{"kind":"command","detail":"Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC07","outcome":"pass","revision":"568653370134178575d9f80c1c2bfaa9578545d4","evidence":{"kind":"command","detail":"Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC08","outcome":"pass","revision":"89eb57504b084190b5fc62e34b16021563c09ed4","evidence":{"kind":"command","detail":"Reviewed update and held raise, first word, deadline and late delivery. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC09","outcome":"pass","revision":"ac405d4395d5f4b95e3157904b715e398ed88358","evidence":{"kind":"command","detail":"Mark, commit, time, discard and activity log in the preparation widget and desktop courses. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC10","outcome":"pass","revision":"ac405d4395d5f4b95e3157904b715e398ed88358","evidence":{"kind":"command","detail":"Mark, commit, time, discard and activity log in the preparation widget and desktop courses. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC11","outcome":"pass","revision":"89eb57504b084190b5fc62e34b16021563c09ed4","evidence":{"kind":"command","detail":"Tool-free prepared check with MCP disabled, including the outside build and unavailable log. See application_babysat_preparation_public_path, application_check_failure_public_path and application_babysitting_preparation_host, plus the supporting cases on BPR-2561 through BPR-2563."}},{"criterion":"AC12","outcome":"pass","revision":"ccf01a12db97d3ad41d8c5142ed73a9e58c5bbc1","evidence":{"kind":"observation","detail":"First statement accepted on [[BPR-2561]]. Notification, prepared check and proposed feedback accepted on [[BPR-2563]]. The owner accepted the returning conversation and the corrected report file tab. The owner accepted the corrected report in session 71a0ba76d7c7b93cd933f46492be0e7b after the file tab fix. Decision 2a752678-efa1-4736-b3e5-b50ef0eb5802."}}]
---

# BPR-2564: Verify and close RFC-BPR-0141

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`.

Acceptance assessment for preparation runs and prepared answers, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A6).

## Intended verification

Judge every criterion on the composed application with the fixture agent. One live course with a real agent is run only if the owner asks for it, on a `freeze --live` build, because it spends their usage.

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A newly babysat pull request has preparation on where an agent is set up; the first Babysit in a profile says once which questions may run, with which agent and under what budget, and Babysitting options… shows the same; with Agent preparation off for a pull request, babysitting starts no agent run for it under any observation; and with no agent set up nothing runs and the options say why. | First Babysit statement and per-profile choice, [[BPR-2561]]. The owner accepted the shortened statement. | Fixture passed | 568653370 |
| **AC02:** A preparation run uses the same brief, built-in prompt and read-only grants as the pressed control of its kind, with other people's text marked as quoted data, and its record names babysitting as what started it. | The reviewed desktop course checks both returning prompts and quoted context. [[BPR-2563]] covers the check and feedback invocations with read-only grants. | Fixture passed | ac405d439, 89eb57504, d37e72cd2 |
| **AC03:** No preparation run, and no content of any answer, results in a GitHub write, a changed worktree file, a Seen, a receipt, a disposition, a draft reply or an act; a fixture answer instructing each of these changes nothing. | Host isolation with a hostile answer, reviewed PR mutation counters, Seen checks and no saved feedback before a decision. | Fixture passed | 568653370, ac405d439, 89eb57504 |
| **AC04:** Each kind starts on its stated condition and no other: a failed check that is not raised starts nothing; an update whose files are all uninteresting starts nothing; a pull request of mine with no associated local draft gets no evaluation; and a sixth changed conversation in one update is not asked about. | Interesting changes and at most five eligible conversations, raised check, completed round, stale and missing associations. | Fixture passed | ac405d439, 89eb57504 |
| **AC05:** The same check on the same commit is asked about once; a seventh run for one pull request and a twenty-first for the profile within 24 hours do not start; two preparation runs never run at once; and reaching a limit is one quiet note. | Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. | Fixture passed | 568653370 |
| **AC06:** With an agent that reports cost, no run starts once 5.00 dollars is reached in 24 hours; with one that does not, the options say the cost is not known and the counts still apply. | Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. | Fixture passed | 568653370 |
| **AC07:** A run still going after 5 minutes is stopped; a failed, stopped or usage-limited run is not retried for that subject; and in each case the raise is delivered without an answer. | Admission, rate and cost limits, single active run, deadline and no retry. See the host and supplied-clock cases on [[BPR-2561]]. | Fixture passed | 568653370 |
| **AC08:** A raise with a run is delivered within 3 minutes of its cause, leading with the answer's first word when the answer arrived in time and with no other answer text; an answer that arrives later appears in the pull request. | Reviewed update and held raise, first word, deadline and late delivery. | Fixture passed | ac405d439, 89eb57504 |
| **AC09:** A prepared answer is marked as prepared by babysitting with its commit and time, says when the head has moved since, is discarded with one press, and stopping, pausing or turning the option off cancels a run in flight. | Mark, commit, time, discard and activity log in the preparation widget and desktop courses. | Fixture passed | 568653370, ac405d439 |
| **AC10:** The activity log names the answers prepared for a raise and lists each run with its kind, agent, duration and reported cost. | Mark, commit, time, discard and activity log in the preparation widget and desktop courses. | Fixture passed | 568653370, ac405d439 |
| **AC11:** (amended 2026-12-10, [[BPR-2606]]: check tools withdrawn) Babysitting options… names no check tools; a prepared Why the check failed launches with no tools at all, and no kind of preparation run is given a tool of the agent's MCP configuration. | Tool-free prepared check with MCP disabled, including the outside build and unavailable log. | Fixture passed | 89eb57504 |
| **AC12:** On a frozen build with the fixture agent, the owner accepts turning preparation on, a raise led by an answer's word, and the prepared answers where they wait. | First statement accepted on [[BPR-2561]]. Notification, prepared check and proposed feedback accepted on [[BPR-2563]]. The owner accepted the returning conversation and the corrected report file tab. | Owner accepted | 568653370, 89eb57504, d37e72cd2, ccf01a12d |

## Verification on 2026-12-13

Amendment A6 is reflected in RFC-BPR-0116, RFC-BPR-0119,
RFC-BPR-0123 and the agent entry point. The two installed-agent
checks ran on their own cards. This card used the Fixture agent.

The reviewed PR course passed on the desktop. Its two frozen examples
opened the What changed answer in Agent and an assessment on its
conversation. I checked both offscreen, including the preparation
label, commit and time in the report and Partly beside the thread.

Session `a3d9f84957e3d237961a938ab11756c5` is ready and protected at event 6.
State directory `/Users/jaeger/.attended-review-state/bpr-grant-20261213.1wjLI09z/reviewed/state`.
Frozen revision `d37e72cd2df8fd452f5088285c25196fd06a5a70`. The two sessions on this build
use separate programs. Keep the build until both reviews end.

## Returned decisions on 2026-12-13

Session `a3d9f84957e3d237961a938ab11756c5` returned through event 20.
The reviewed revision was `d37e72cd2df8fd452f5088285c25196fd06a5a70`.

- Rejected `reviewed-report` (`7fcd2afd-14eb-4c6d-ac13-687b41b05795`).
- Accepted `reviewed-thread` (`36f16cf7-38d8-4178-ae2b-8755edda009f`).

I verified the decisions against the original fingerprints. The session
released its candidates at event 21 and the host stopped.

The conversation placement was accepted. The owner wants the report in
a file tab and observed the sample close when trying What changed. The
report and the follow-up interaction need another check.

## File tab and launcher correction on 2026-12-13

The launcher log matched a reproduced early press. The course showed its
window while checking that preparation had launched no window requests.
Pressing What changed during that check failed the assertion and ended
the course. The sample now stays hidden until its checks finish.

Open report places What changed in a file tab with the preparation time,
head and source. It reuses that tab on a second press. Discard removes
the open report. A prepared answer has no originating chat, so its menu
omits Show in conversation. The separate thread answer stays where the
owner accepted it.

I used frontend-design:frontend-design and inspected the offscreen
render. The attended check saw C++ colours, pressed What changed again,
waited for the answer and verified that the window stayed open. The Qt
report and preparation tests and the Ask menu and preparation public
paths all passed. Only the corrected report needs another look.

The replacement review is ready at event 3 in session
`71a0ba76d7c7b93cd933f46492be0e7b` at
`/Users/jaeger/.attended-review-state/bpr-report-tab-20261213.lJUr5h4T/reviewed/state`.
The protected launcher uses `99c61987a74c3a7dee4af0c9319abd663945b645`.
Its offscreen check passed. Only the corrected file tab is under review.

## File tab accepted on 2026-12-13

The owner accepted the corrected report at revision
`99c61987a74c3a7dee4af0c9319abd663945b645` in session
`71a0ba76d7c7b93cd933f46492be0e7b` (decision
`2a752678-efa1-4736-b3e5-b50ef0eb5802`). I matched its fingerprint and
revision to the prepared candidate, consumed event 6, released it at
event 7 and stopped the server. The report and thread decisions complete
the remaining visual review for AC12. No further look is outstanding.

## Dependency check and closeout

RFC-BPR-0119 closed with [[BPR-2081]] in `6bdb2ec49` and RFC-BPR-0123
closed with [[BPR-2111]] in `4751e723f`. The prepared-answer host,
desktop and failed-check courses passed on macOS. The optional live
preparation trial was outside this check. It has no bearing on the
required fixture and owner decisions.
