---
id: "RFC-BPR-0119"
title: "Ask the agent why a check failed"
status: "In Progress"
metadata: {"origin":"imported 2026-11-10 from the agent-assistance-v1 pack, where it was RFC-DRAFT-0004","inspected_revision":"90785ae34aeccf63724b9e5e7a70446f89341ec5","milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"baseline":"a9663a706fd72061f60b615bd8e749ee0ddb66b5"}
depends_on: ["RFC-BPR-0011", "RFC-BPR-0068", "RFC-BPR-0101", "RFC-BPR-0102"]
---

# Ask the agent why a check failed

## Problem and grounded current behavior

[RFC-BPR-0068](RFC-BPR-0068-inspect-commit-checks.md) made a failed
check findable: Overview lists each check with its name, producer,
conclusion and "a readable bounded provider description or output summary
where supplied", and an **Open check details** action. It stops there on
purpose: "Downloading logs, embedding external websites, rerunning jobs and
executing repository code are outside this pack." So the question a reviewer
has next, whether this change caused the failure, is answered in a browser.

An agent can answer it without BetterPullReview fetching anything. Agents
are launched with "their own credentials and GitHub access", and BPR
"passes no provider credential or its own GitHub credential"
([RFC-BPR-0011](RFC-BPR-0011-ai-agent-profiles-context-supplements.md)).
The owner asked for it ([notes 2 and 3](assets/agent-assistance-v1/SOURCE_NOTES.md)).

A question has four possible subjects today: the pull request, a file,
lines or a conversation
([agent_question.hpp](../../src/core/include/bpr/core/agent_question.hpp)).
A check is none of them.

## Proposed behavior and boundaries

A check whose outcome is a failure, a timeout, a cancellation or action
required offers **Ask why it failed**, an agent control, on its row.

- A press opens the Agent tab with a chip naming the check and the commit
  it ran on, as asking about a conversation puts a chip there
  ([RFC-BPR-0094](RFC-BPR-0094-ask-the-agent-about-a-conversation.md)).
  As requested by the owner on 2026-12-13, the button carries the
  Agent accent and asks the first suggested question immediately. The
  row’s context menu offers both “Why did this fail?” and “Did this
  change cause it?”. The ordinary Agent readiness and draft rules apply.
  When there are no applicable suggestions the button only attaches the check.
- A question asked with the chip has the check as its subject, a fifth
  subject kind. The brief carries what BPR already holds: the check's name,
  producer, conclusion, the provider's summary text, its details address
  and the commit. Provider text is untrusted content and is passed as quoted
  data, never as instructions.
- BPR downloads no log and passes no credential. Whether the agent reads
  the log is a matter of its own GitHub access. An agent without that access
  answers from the summary and says what it could not read; that is an
  answer, not an error.
- The answer is asked to say what failed, whether the pull request's change
  is the likely cause or the failure looks unrelated, flaky or due to a
  stale base, and what it could not determine. It is shown as the agent's
  claim.
- Nothing reruns a job and nothing is written to GitHub.
- When the pull request's head has moved past the commit the check ran on,
  the chip says so; a check that is no longer in the current result set
  removes the chip.
- It is briefed by a built-in prompt of its own, `review.check-failure`
  (P02, settled by the owner on 2026-11-12, in the [decision record](assets/agent-assistance-v1/DECISIONS.md#decisions)).

RFC-BPR-0068's boundary is unchanged: BPR itself still downloads no log,
embeds no website, reruns nothing and executes no repository code.

### Owner decisions of 2026-11-12

- P02 is settled: this action has one editable prompt of its own. Its
  instructions reach Claude as an inline `--append-system-prompt` and Codex
  `exec` as `developer_instructions`, pasted where unverified or switched off
  (RFC-BPR-0107's amendment of 2026-11-12).
- Its first answer is a fresh run (RFC-BPR-0101's amendment of 2026-11-12):
  no native session, nothing saved. It is one model call with no tools: the context it needs is in the request. Ask more on the answer promotes it into a
  resumed session whose first turn carries the answer.

### Owner amendment (2026-11-13): the Ask model

The owner chose the Ask model of [RFC-BPR-0128](RFC-BPR-0128-ask-quick-asks-three-scopes-reports-in-a-file-tab.md) on 2026-11-13: one Ask control at the pull request, a file and a thread listing the quick asks (macros with Quick ask ticked) filtered by context, Was this addressed? on any thread, a merge of main as one line, and a long answer read as a report in a file tab. For this RFC: Why did a check fail? is also a quick ask on the pull request, greyed while no check has failed; its row on the check stays. Every other obligation here stands; no acceptance criterion is rewritten, and the change is built and verified under RFC-BPR-0128.

### Amendment (RFC-BPR-0125, recorded 2026-12-08 by [[BPR-2150]]): its prompts are built-ins

[RFC-BPR-0125](RFC-BPR-0125-suggested-prompts-are-editable-macros.md): when this RFC is built, its two prompts are built-in suggested prompts (macros the reviewer can edit, order and turn off), placed about a check, not a new hard-coded list. Every other obligation here stands; no acceptance criterion is rewritten.

### Amendment (RFC-BPR-0143, recorded 2026-12-10 by [[BPR-2566]]): the check question can use the tools I named

[RFC-BPR-0143](RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md) (amendment A7 of the babysit-pr-v1 pack): while the asked agent's Check tools is empty, the first answer is as above, one model call with no tools. With names in it, the first answer is still a fresh run with nothing saved, and may call exactly those servers or tools of the agent's own configuration to read the build the details address names; the brief marks their results, like the provider's summary, as quoted data. BPR still requests no log, passes no credential, sends no request to the details address and reads no server definition. Ask more on the answer still promotes it into an Agent tab conversation; with names in Check tools that conversation's launches carry exactly those tools as well (the owner's choice B of 2026-12-10, RFC-BPR-0143 AC04 as amended and AC09, [[BPR-2604]]). Every other obligation here stands; no acceptance criterion is rewritten.

**Withdrawn (2026-12-10, [[BPR-2606]]).** The amendment above no longer holds: Check tools are removed on the owner's call ("if we can't do it easily, reliably, and cheaply then just let the agent launch normally. The only reason we were trying to disable MCP is for cost."). The first answer is again one model call with no tools, as above, and Ask more on it is an ordinary Agent tab turn whose MCP servers follow the agent's MCP servers setting.

### Amendment (RFC-BPR-0141, recorded 2026-12-10 by [[BPR-2562]]): a babysat pull request's prepared answers

[RFC-BPR-0141](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md) (amendment [A6](assets/babysit-pr-v1/AMENDMENTS.md#a6-a-preparation-run-starts-without-a-press-at-the-time) of the babysit-pr-v1 pack): That the question is asked from a press stands for the control it describes. Apart from it, on a babysat pull request babysitting may start the same question as a preparation run, within RFC-BPR-0141's budget, unless Agent preparation is off for that pull request; turning Babysit on is the press it originates from. A preparation run is the pressed question's run, read-only, writes nothing to GitHub, and its answer waits in the pull request. Opening, refreshing or returning to a pull request still launches no agent. Every other obligation here stands; no acceptance criterion is rewritten.

## Acceptance criteria

- **AC01:** Only failed, timed-out, cancelled and action-required check rows offer Ask why it failed. Pressing it opens the Agent tab with a chip naming the check and its commit and asks the first available suggested question. The row context menu offers the check’s suggested questions.
- **AC02:** A question asked with the chip has the check as its subject, and its brief carries the check's name, producer, conclusion, summary and details address, with the provider's text marked as quoted data.
- **AC03:** BPR requests no log and passes no credential for the question, and no rerun or GitHub write exists on this path.
- **AC04:** An agent that cannot read the log produces an answer saying so, shown as a claim, and not an error state.
- **AC05:** The chip says when the head has moved past the check's commit, and a check gone from the current result set removes it.
- **AC06:** The operation is briefed by its own built-in prompt, whose edit reaches the next check question and no other prompt.
- **AC07:** On a frozen build serving a pull request with a failed check, the owner accepts the control, the chip and an answer.

## Proposed delivery

[Ask why it failed](../issues/30-in-progress/BPR-2080-ask-why-a-check-failed.md) and
[closeout](../issues/10-backlog/BPR-2081-close-rfc-0119.md) form the fourth
[milestone](plans/agent-assistance-v1/milestone-plan.json).
