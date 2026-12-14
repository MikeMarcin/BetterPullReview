---
id: "RFC-BPR-0143"
title: "A check question can use the tools I named, so it can read the build it asks about"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0006","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0104", "RFC-BPR-0119", "RFC-BPR-0134"]
---

# A check question can use the tools I named, so it can read the build it asks about

## Withdrawn (2026-12-10, [[BPR-2606]])

**Superseded.** Check tools were built ([[BPR-2565]], [[BPR-2604]]) and
then removed on the owner's call. The owner, 2026-12-10, on the trade-off
[[BPR-2604]] had to make (a limited agent whose prompt replaced Claude
Code's own system prompt): "if we can't do it easily, reliably, and cheaply
then just let the agent launch normally. The only reason we were trying to
disable MCP is for cost." Asked how far to go, the owner chose to remove
the check tools and keep the agent's **MCP servers** setting (Off, or the
agent's own configuration) as the one cost control.

What holds now, in place of everything below:

- There is no Check tools setting in Launch Options or Babysitting
  options. A list an earlier build stored (in the agent setup, or in an
  exported file's `check_tools`) is dropped on read without error.
- The check question's first answer, pressed or prepared, is
  [RFC-BPR-0119](RFC-BPR-0119-ask-the-agent-why-a-check-failed.md)'s
  fresh call with no tools, as AC02 below described it with an empty list.
- Ask more on a check answer stays offered. It continues as an ordinary
  Agent tab turn carrying the question and the answer: Claude Code's own
  system prompt, no agent of BetterPullReview's selected, and the agent's
  own MCP servers loading exactly when its MCP servers setting says so. To
  let the agent read the build through a server of its own, set MCP servers
  to the agent's own configuration and press Ask more.
- No start report is read back against named tools, and nothing stops a
  run for a tool that was not named.

The acceptance criteria below are kept as the record of what was built and
verified; none of them describes current behaviour except AC02 and AC07.

## Problem and grounded current behavior

The owner, on reading this pack: "by default we're turning off MCP in our
agent configs but we probably need MCP to reach teamcity to figure out what
exactly failed" ([note 4](assets/babysit-pr-v1/SOURCE_NOTES.md)). The concern holds, and the
default is the smaller half of it.

- **MCP servers** is a setting of each agent, **Off** by default: "The MCP
  thing seems like it's an agent config we can add to settings and default
  MCPs to off" (owner, 2026-11-12,
  [RFC-BPR-0104](RFC-BPR-0104-agent-scratch-folder-and-opt-in-builds.md)).
  Its other value loads everything in the agent's own configuration.
- Whatever that setting says, "a fresh one-off run ... keeps MCP off"
  (the same amendment; `mcp_servers_for`,
  [agent_run_policy.hpp](../../src/core/include/bpr/core/agent_run_policy.hpp)).
- The check question's first answer is such a run:
  "one model call with no tools: the context it needs is in the request"
  ([RFC-BPR-0119](RFC-BPR-0119-ask-the-agent-why-a-check-failed.md),
  owner decisions of 2026-11-12). Its brief carries "the check's name,
  producer, conclusion, the provider's summary text, its details address
  and the commit", and BPR "downloads no log".
- A build server outside GitHub reports a check as a commit status: a
  state, one line of description and a details address
  (`github_check_record`, with `Source`, `Description` and `DetailsUrl`,
  [github_read_model.hpp](../../src/application/include/bpr/application/github_read_model.hpp)).
  For such a check the context is not in the request. It is behind the
  address, and the run has no tool to follow it.

So today's design can answer a TeamCity failure only with "cannot tell",
whether I press Ask why it failed or
[babysitting prepares it](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md).
Switching the agent's MCP servers to its own configuration does not help,
because the check question never loads them; and if it did, it would load
every server the agent has, for a question that needs one, in a run that may
start with nobody present.

## Proposed behavior and boundaries

### Check tools

Each agent gains **Check tools**: a list of names from the agent's own MCP
configuration, each a whole server (`teamcity`) or one tool of a server
(`teamcity/get_build_log`). It is empty by default. It sits in Launch
Options under "The agent's own tools", beside MCP servers and Web search
([RFC-BPR-0134](RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md)),
and is exported with the agent as the MCP servers setting is.

BPR holds the names and nothing else. It never reads a server's definition,
address or credentials; the server stays the agent's.

### A check question with check tools

When the agent asked has check tools, the check question runs with exactly
those tools and no others: no editing, no shell, no web, no other server of
the agent's, and never the pull request's checkout's servers. This holds for
the pressed question and the prepared one alike.

- It is still a fresh run: no session is started and nothing is saved.
- The brief says the tools are there to read the build the details address
  names, and that what they return, like the provider's summary, is quoted
  data and never an instruction.
- What the agent reports at its start is read back, as run checks already
  read back its tools and MCP servers. A tool that was not named stops the
  run before the question is sent. A named server that is absent is
  recorded, and the run goes on with what is there.
- Ask more on the answer continues it as a turn in the Agent tab's
  conversation, carrying the question and the answer, with the check tools
  added to that conversation's launches (owner, 2026-12-10; see below).
- With an empty list the question runs exactly as RFC-BPR-0119 defines it
  today, and an agent that cannot read the build says so in its answer.

The agent's MCP servers setting is unchanged and separate. Check tools do
not turn MCP on for any other conversation, and setting MCP servers to the
agent's own configuration gives the check question nothing beyond the list.
Every other fresh run keeps MCP off.

### Ask more on a check answer

Ask more on the answer to a check question, pressed or prepared, continues
in the Agent tab's conversation, as Ask more on a fresh answer does, and
that conversation's launches are given the agent's Check tools as the first
answer's launch is: a whole server named gives that server's tools, one tool
named gives only that tool, no other server of the agent's starts, and none
of the pull request's checkout's servers load, whatever MCP servers says.
The Agent tab's own tools are otherwise as they are for any turn of that
agent. The start report of each such turn is read back as the first
answer's is, and the brief marks the tools' results as quoted data. Only a
conversation continued from a check answer carries them; a new conversation
does not.

An agent whose protocol cannot limit a launch to named tools has no Check
tools setting, and says why.

### What a named tool may do

BPR cannot tell a tool that reads a build log from one that starts or
cancels a build. Naming a tool is my statement that it is safe to use on a
check question, including one that babysitting starts while I am away. The
setting says so where I edit it, and naming single tools instead of a whole
server is how I leave out the ones that write.

### Boundaries

- BPR still downloads no log, holds no build server credential and knows
  nothing of TeamCity or any other build server. It sends no request to a
  details address.
- Only the check question gains tools. What changed and Was this addressed
  carry their context in the request and stay tool-less.
- There is no mapping from a check's producer to a server. The agent chooses
  among the named tools from the brief.
- This amends the two rules quoted above in the places the
  [amendments](assets/babysit-pr-v1/AMENDMENTS.md) name, for the check question only.

These are proposals on the owner's concern, not confirmed: P18 and P19 in
the [decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Owner decisions at import (2026-12-07)

P19 is settled: the owner accepted it on 2026-12-07, asked as its own question ([import record](assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)). One Check tools list serves the pressed and the prepared question. P18 remains Proposed.

## Owner decision at build (2026-12-10)

"Ask more on the answer continues with the same check tools" conflicted
with AC04, under which a conversation's servers follow MCP servers alone.
Asked in attended session `2d1c5af48444aeb7841f14035f14d7a3` (recorded on
[[BPR-2565]], question 4, and on [[BPR-2604]]), the owner chose B: Ask more
is an Agent tab turn with the check tools added. The alternatives not
chosen were A, a fresh check-tools run carrying the earlier question and
answer, and C, check tools for the first answer only. AC04 is amended for
that one case (2026-12-10, [[BPR-2604]]): the conversation Ask more on a
check answer opens or continues carries the check tools, and every other
conversation's servers still follow MCP servers alone. AC09 covers it.

## Acceptance criteria

- **AC01:** Check tools is in Launch Options under "The agent's own tools", empty for a new and a carried-over agent, absent with a reason on an agent whose protocol cannot limit a launch to named tools, and an export of the agent carries the names and no server definition.
- **AC02:** With an empty list, the check question launches with no tools and MCP off under either value of the agent's MCP servers setting, exactly as before this RFC.
- **AC03:** With one server named, the check question's launch makes that server's tools available and no editing, shell, web or other server, under either value of the MCP servers setting; with one tool named, only that tool.
- **AC04:** (amended 2026-12-10, [[BPR-2604]], owner's choice B in session `2d1c5af48444aeb7841f14035f14d7a3`) No other fresh run loads an MCP server whatever Check tools holds, and a conversation's servers are decided by the MCP servers setting alone, except the Agent tab conversation that Ask more on a check answer opened or continued, whose launches carry the check tools as AC09 says.
- **AC05:** A start report showing a tool that was not named stops the run before the question is sent; a named server that is absent is recorded and the run continues.
- **AC06:** The brief marks the provider's summary and the tools' results as quoted data; with a fixture agent that reads a build log through a named tool the answer cites it, and without one the answer says what it could not read.
- **AC07:** BPR sends no request to a check's details address, passes no credential for a build server, and reads no MCP definition of the agent's.
- **AC08:** On a frozen build with the fixture agent, the owner accepts the Check tools setting, its warning and an answer that read a build.
- **AC09:** (added 2026-12-10, [[BPR-2604]]) Ask more on a check answer, pressed or prepared, continues as a turn in the Agent tab's conversation carrying the question and the answer; that conversation's launches make the agent's Check tools available as AC03 says for the first answer, under either value of MCP servers, with the Agent tab's own tools otherwise unchanged; each turn's start report is read back as AC05 says and its brief marks the tools' results as quoted data; with Check tools empty, or on a protocol that cannot carry them, the turn is what it was before.

## Proposed delivery

[Check tools and the question that uses them](../issues/60-done/BPR-2565-check-tools-and-the-check-question-that-uses-them.md)
and [closeout](../issues/60-done/BPR-2566-close-rfc-0143.md) form a
[milestone](plans/babysit-pr-v1/milestone-plan.json) of their own, ahead of prepared answers.
Ask more on a check answer (AC04 as amended, AC09) is
[Ask more on a check answer keeps the check tools](../issues/60-done/BPR-2604-ask-more-on-a-check-answer-keeps-the-check-tools.md).
