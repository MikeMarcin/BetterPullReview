---
schema: "implement-rfc.card.v1"
id: "BPR-2604"
title: "Ask more on a check answer is an Agent tab turn with the check tools added"
status: "Done"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2565"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2604--BPR-2604--f2fb0b137fd6.json","kind":"feature","origin":"owner, attended session 2d1c5af48444aeb7841f14035f14d7a3 (handed back 2026-12-10), BPR-2565 question 4: chose B","related_cards":["BPR-2565","BPR-2080"],"related_rfcs":["RFC-BPR-0119"]}
acceptance: [{"criterion": "AC1. Ask more on an answer to Ask why it failed continues as a turn in the Agent tab's conversation, carrying the question and the answer as it does today", "outcome": "pass", "revision": "955bbf5f0", "evidence": {"kind": "command", "detail": "application_check_failure_public_path: Ask more is offered on the answer to Why did this fail? and takes the check's chip away; the typed question after it is an Agent tab turn whose request carries the earlier question and answer (the fixture answer says it started from it). core_check_tools a_conversation_continued_from_a_check_answer_carries_them.", "path": "docs/verification/RFC-BPR-0143.md"}}, {"criterion": "AC2. That turn's launch makes the agent's Check tools available, exactly as the first answer's launch does (one server named: that server's tools; one tool named: only that tool), under either value of MCP servers; with Check tools empty the turn is what it is today", "outcome": "pass", "revision": "955bbf5f0", "evidence": {"kind": "command", "detail": "application_agent_launch_policy test_a_continued_turn_carries_the_check_tools: one server gives bpr-check-tools-turn with the Agent tab's built-ins and mcp__teamcity, one tool only mcp__teamcity__get_build_log, --settings allowedMcpServers naming only it, identical under Off and own configuration; no name leaves the turn as it was. Course: the continued turn and the conversation's next read build 88's log through teamcity/get_build_log.", "path": "docs/verification/RFC-BPR-0143.md"}}, {"criterion": "AC3. Only a conversation continued from a check answer gets the check tools; every other conversation's servers follow MCP servers alone, and every other fresh run keeps MCP off", "outcome": "pass", "revision": "955bbf5f0", "evidence": {"kind": "command", "detail": "core_check_tools a_conversation_continued_from_a_check_answer_carries_them: only the conversation the check answer's seeded turn ran in carries the names; another or a new conversation, Ask more on another answer and every other run path get none; only_the_check_question_carries_them still holds MCP servers alone for every run.", "path": "docs/verification/RFC-BPR-0143.md"}}, {"criterion": "AC4. The turn's start report is read back as the first answer's is: a tool that was not named stops the turn before it is sent, a named server that is absent is recorded, and the brief marks the tools' results as quoted data", "outcome": "pass", "revision": "955bbf5f0", "evidence": {"kind": "command", "detail": "application_agent_launch_policy: the turn's start report with an unnamed MCP tool stops it before it is sent, an unnamed server stops it under strict checks, an absent named server is a harness warning, a use of an unnamed MCP tool stops it; the request's check_tools field marks the tools' results as quoted data. Course: with leaky/read_log the next turn stops at its start report with no answer.", "path": "docs/verification/RFC-BPR-0143.md"}}, {"criterion": "AC5. RFC-BPR-0143's AC04 (a conversation's servers follow MCP servers alone) is amended for this case in the RFC and its amendments before the build; core, launch-rendering and fixture-agent host tests cover AC1 to AC4; verify_documentation passes", "outcome": "pass", "revision": "955bbf5f0", "evidence": {"kind": "command", "detail": "RFC-BPR-0143 AC04 amended and AC09 added in a86b5e6a8 (with amendment A7 and RFC-BPR-0119's note) before the build in 955bbf5f0; core_check_tools, application_agent_launch_policy, application_check_failure_public_path (also under --jitter-seed 2604 --time-scale 3 --contend 2) pass; verify_documentation.py DOCUMENTATION_OK.", "path": "docs/verification/RFC-BPR-0143.md"}}]
---

# BPR-2604: Ask more on a check answer keeps the check tools

RFC-BPR-0143 says Ask more on a check answer "continues with the same check
tools", and also that check tools "do not turn MCP on for any conversation"
(AC04). [[BPR-2565]] built the first answer with the check tools and left
Ask more as it was: it promotes the answer to an Agent tab conversation,
whose servers follow MCP servers alone, so a follow-up cannot read the build
the first answer read.

The owner chose B (attended session `2d1c5af48444aeb7841f14035f14d7a3`,
handed back 2026-12-10): Ask more is an Agent tab turn with the check tools
added. The alternatives not chosen were A (a fresh check-tools run carrying
the earlier question and answer) and C (check tools for the first answer
only).

## Scope

- The Agent tab conversation that Ask more opens or continues from a check
  answer carries the agent's Check tools into its launches, as the first
  answer's launch does, for each protocol that can limit a launch to named
  tools. A protocol that cannot keeps today's behaviour and says so.
- Core decides which conversation carries the tools; the host launches and
  reads back the start report; Qt only presents.
- Amend RFC-BPR-0143 AC04 first: as written it forbids this.

## Intended verification

Core tests for which conversation carries the tools. Launch-rendering tests
for each protocol with no name, one server and one tool on a continued turn.
Host tests with the fixture agent: a continued turn reads a build log through
a named tool, and an extra tool in the start report stops the turn.

## Delivery

Built at `955bbf5f0` after RFC-BPR-0143's AC04 was amended and AC09 added
in `a86b5e6a8`. What was established against Claude Code 2.1.319, what was
built and the per-criterion evidence are in
[RFC-BPR-0143's verification](../../verification/RFC-BPR-0143.md#ask-more-on-a-check-answer-bpr-2604).
All five criteria pass on macOS `build/dev`. No owner look: nothing here is
a matter of taste, and Ask more on a check answer is the same button the
other fresh answers already offer.

The one trade the owner may want to know about: a continued turn on Claude
selects an agent of its own, whose prompt takes the place of Claude Code's
own system prompt (the Agent tab's instructions still follow), and it has no
helpers (Task, Agent) or tool search, since those reach the server's other
tools. That is the only way established to give one tool of a server and
not its siblings.
