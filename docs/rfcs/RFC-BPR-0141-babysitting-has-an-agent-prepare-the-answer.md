---
id: "RFC-BPR-0141"
title: "Babysitting has an agent prepare the answer I will want, under a budget"
status: "Proposed"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0004","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0101", "RFC-BPR-0107", "RFC-BPR-0116", "RFC-BPR-0119", "RFC-BPR-0123", "RFC-BPR-0138", "RFC-BPR-0140", "RFC-BPR-0143"]
---

# Babysitting has an agent prepare the answer I will want, under a budget

## Problem and grounded current behavior

When a babysat pull request is raised, the first thing I do is ask an agent
a question BetterPullReview already knows how to ask: why did this check
fail, what do these comments amount to, what changed since my review, was
my comment addressed. Each is, or is planned as, a control I press after I
arrive:

- **Ask why it failed**, with its own prompt `review.check-failure`
  ([RFC-BPR-0119](RFC-BPR-0119-ask-the-agent-why-a-check-failed.md);
  not built).
- **Evaluate feedback**, which proposes a disposition per feedback item,
  with `local-draft.feedback-evaluate`
  ([RFC-BPR-0123](RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md);
  not built).
- **What changed since my review** and **Was this addressed?**, with
  `review.latest-upload` and `review.proposed-fix`
  ([RFC-BPR-0116](RFC-BPR-0116-a-returning-pull-request-says-what-changed-and-whether-a-comment-was-addressed.md);
  built).

The reference does this waiting-time work itself, and goes on to change
code, push and reply ([note 2](assets/babysit-pr-v1/SOURCE_NOTES.md)). Here the rule so far has
been the opposite, stated many times over:

- "every AI action originates from an explicit visible user command"
  (`agent_entry_point`,
  [agent_chat_scope.hpp](../../src/core/include/bpr/core/agent_chat_scope.hpp));
- "Nothing starts either run but the reviewer's press. Opening, refreshing
  or returning to a pull request launches no agent." (RFC-BPR-0116);
- "None starts without a press, and none writes to GitHub." (RFC-BPR-0123);
- the product contract's non-goal, "Automatically publishing AI output".

No run starts without a press today, and nothing limits what runs cost. A
turn's cost is known only where the agent reports it (`agent_cost`,
[agent_cost.hpp](../../src/core/include/bpr/core/agent_cost.hpp)),
and [RFC-BPR-0121](RFC-BPR-0121-insights-shows-what-the-agents-did-and-what-was-kept.md)
leaves "budgets and alerts" out. The owner has been plain about spending
they did not choose: "why am I wasting a ton of money just seeing how
buttons and UI flow works" (root `AGENTS.md`, 2026-11-14).

## Proposed behavior and boundaries

### A preparation run

A **preparation run** is one of the questions above, started by babysitting
for a babysat pull request and not by a press. It is the same run a press
starts: the same brief, built-in prompt, grants, tools and workspace, and
the same rule that other people's text is quoted data. Only who starts it
differs, and every record of the run says so.

Its result is a **prepared answer**: an agent's claim, waiting where the
pressed answer would appear. A preparation run writes nothing to GitHub,
changes no file in any worktree, marks nothing seen, sets no disposition
and drafts no reply. Nothing an answer says causes an act
([the acts RFC](RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md))
or changes what is raised.

### Turning Babysit on is the press

The owner: "I think turning on the babysit on the PR in question is the
press" ([note 5](assets/babysit-pr-v1/SOURCE_NOTES.md)). So preparation needs no second consent.
A babysat pull request has it from the moment Babysit is turned on, where
an agent is set up, and that press is the visible command these runs
originate from.

- The first time Babysit is turned on in a profile, it says once what that
  starts: which questions may run, with which agent, and the budget below.
  Babysitting options… shows the same for each pull request. (Check tools,
  which it once named too, are withdrawn: [[BPR-2606]],
  [RFC-BPR-0143](RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md).)
- **Agent preparation** in Babysitting options… turns it off for one
  pull request, and a setting turns it off for new ones.
- Stopping or pausing babysitting, or turning the option off, stops the
  runs; one in flight is cancelled.
- With no agent set up, babysitting works without preparation and the
  options say why.

### The four kinds

| Kind | For | Started when | The answer |
|---|---|---|---|
| Why the check failed | My pull request | A required check's failure is about to be raised | RFC-BPR-0119's answer, led by one of: caused by this change, unrelated, flaky, stale base, cannot tell. A fresh call with no tools, as when pressed |
| Evaluate feedback | My pull request with an associated local draft | A round of feedback ends | RFC-BPR-0123's proposals, one per item, on the Feedback tab |
| What changed | A pull request I reviewed | An update has at least one interesting file | RFC-BPR-0116's answer, about the interesting files |
| Was this addressed | A pull request I reviewed | An update changes the lines of an unresolved conversation I commented in; at most 5 conversations per update | RFC-BPR-0116's answer, led by one of its four words |

The set is closed. A pull request of mine with no associated local draft
gets no feedback evaluation; its raise says feedback is waiting, as without
an agent.

A check that a build server outside GitHub reports carries one line and an
address, so a prepared Why the check failed cannot read the build: its
answer is "cannot tell" and says what it could not read. Ask more on that
answer continues as an Agent tab turn, which loads the agent's own MCP
servers when its MCP servers setting says so. Check tools, once the way a
preparation run reached a build server, are withdrawn (owner, 2026-12-10,
[[BPR-2606]]): no preparation run reaches anything outside
BetterPullReview.

### The budget

Whichever is reached first stops preparation, and babysitting carries on
without it:

- **Once per subject.** One run per kind, subject and head commit: the same
  check on the same commit, or the same conversation in the same state, is
  never asked twice.
- **Per pull request:** 6 runs in 24 hours.
- **Per profile:** 20 runs in 24 hours, and one preparation run at a time.
  A preparation run waits while any run I started is active, and a run I
  start never waits for one.
- **Spend:** where the agent reports its cost, 5.00 US dollars in 24 hours
  per profile. Where it does not, only the counts apply, and the options
  say that the cost is not known.
- **Time:** a run that has not finished in 5 minutes is stopped.

The numbers are settings. A run that fails, is stopped or meets the agent's
own usage limit is not tried again for that subject. Reaching a limit is
one quiet note, not a raise.

### The raise waits briefly

A raise that has a preparation run is held for the answer for at most 3
minutes, so the notification can lead with the answer's first word:
"build-linux failed. Agent: unrelated." Only that closed
set of words reaches a notification; no other text of an answer does. With
no answer in time the raise goes out as it would without an agent, and the
answer appears when it arrives.

### Where a prepared answer waits

- Why the check failed and What changed wait in the pull request's Agent
  tab; Was this addressed waits on its conversation; Evaluate feedback's
  proposals wait on their items, unaccepted.
- Each is marked as prepared by babysitting, with the commit it was asked
  about and when. When the head has moved since, it says so and is not
  replaced without a new run.
- I discard one with one press. Asking more on one continues it as asking
  more on a pressed answer does.
- The activity log entry for the raise names the answers prepared for it,
  and each run is listed with its kind, agent, duration and, where
  reported, cost.

### Boundaries

- Nothing here is the reference's fixing, pushing or replying. The owner
  settled that babysitting never does those by itself (D04). A prepared
  evaluation changes nothing until a press: RFC-BPR-0123's and
  [RFC-BPR-0124](RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md)'s
  own, or the decisions of
  [the Address feedback RFC](RFC-BPR-0145-addressing-feedback-is-three-decisions.md),
  which opens onto what is prepared here.
- A tests-on build runs preparation with the fixture agent, as every look
  does.
- This amends the press rule in the adopted places the
  [amendments](assets/babysit-pr-v1/AMENDMENTS.md) name, for preparation runs only.

The owner settled what starts these runs (D07). Which four questions, the
budget's numbers and the rule that no answer causes a write are proposals
not confirmed: P14 to P16 in the [decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Owner decisions at import (2026-12-07)

P19 is settled: the owner accepted it on 2026-12-07, asked as its own question ([import record](assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)). Naming a check tool is the owner's statement that it is safe with nobody present, and one list serves the pressed and the prepared check question. Every other proposal of this RFC remains Proposed.

## Acceptance criteria

- **AC01:** A newly babysat pull request has preparation on where an agent is set up; the first Babysit in a profile says once which questions may run, with which agent and under what budget, and Babysitting options… shows the same; with Agent preparation off for a pull request, babysitting starts no agent run for it under any observation; and with no agent set up nothing runs and the options say why.
- **AC02:** A preparation run uses the same brief, built-in prompt and read-only grants as the pressed control of its kind, with other people's text marked as quoted data, and its record names babysitting as what started it.
- **AC03:** No preparation run, and no content of any answer, results in a GitHub write, a changed worktree file, a Seen, a receipt, a disposition, a draft reply or an act; a fixture answer instructing each of these changes nothing.
- **AC04:** Each kind starts on its stated condition and no other: a failed check that is not raised starts nothing; an update whose files are all uninteresting starts nothing; a pull request of mine with no associated local draft gets no evaluation; and a sixth changed conversation in one update is not asked about.
- **AC05:** The same check on the same commit is asked about once; a seventh run for one pull request and a twenty-first for the profile within 24 hours do not start; two preparation runs never run at once; and reaching a limit is one quiet note.
- **AC06:** With an agent that reports cost, no run starts once 5.00 dollars is reached in 24 hours; with one that does not, the options say the cost is not known and the counts still apply.
- **AC07:** A run still going after 5 minutes is stopped; a failed, stopped or usage-limited run is not retried for that subject; and in each case the raise is delivered without an answer.
- **AC08:** A raise with a run is delivered within 3 minutes of its cause, leading with the answer's first word when the answer arrived in time and with no other answer text; an answer that arrives later appears in the pull request.
- **AC09:** A prepared answer is marked as prepared by babysitting with its commit and time, says when the head has moved since, is discarded with one press, and stopping, pausing or turning the option off cancels a run in flight.
- **AC10:** The activity log names the answers prepared for a raise and lists each run with its kind, agent, duration and reported cost.
- **AC11:** (amended 2026-12-10, [[BPR-2606]]: check tools withdrawn) Babysitting options… names no check tools; a prepared Why the check failed launches with no tools at all, and no kind of preparation run is given a tool of the agent's MCP configuration.
- **AC12:** On a frozen build with the fixture agent, the owner accepts turning preparation on, a raise led by an answer's word, and the prepared answers where they wait.

## Proposed delivery

[Consent, budget and admission](../issues/60-done/BPR-2561-preparation-runs-consent-budget-and-admission.md),
[answers for a pull request I reviewed](../issues/60-done/BPR-2562-prepared-answers-for-a-pull-request-i-reviewed.md),
[answers for a pull request of mine](../issues/30-in-progress/BPR-2563-prepared-answers-for-a-pull-request-of-mine.md)
and [closeout](../issues/10-backlog/BPR-2564-close-rfc-0141.md) form the fourth
[milestone](plans/babysit-pr-v1/milestone-plan.json).
