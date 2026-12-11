---
schema: "implement-rfc.card.v1"
id: "BPR-2604"
title: "Ask more on a check answer is an Agent tab turn with the check tools added"
status: "In Progress"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2565"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2604--BPR-2604--f2fb0b137fd6.json","kind":"feature","origin":"owner, attended session 2d1c5af48444aeb7841f14035f14d7a3 (handed back 2026-12-10), BPR-2565 question 4: chose B","related_cards":["BPR-2565","BPR-2080"],"related_rfcs":["RFC-BPR-0119"]}
acceptance: [{"criterion": "AC1. Ask more on an answer to Ask why it failed continues as a turn in the Agent tab's conversation, carrying the question and the answer as it does today", "outcome": "pending", "revision": "156ab3bd5", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC2. That turn's launch makes the agent's Check tools available, exactly as the first answer's launch does (one server named: that server's tools; one tool named: only that tool), under either value of MCP servers; with Check tools empty the turn is what it is today", "outcome": "pending", "revision": "156ab3bd5", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC3. Only a conversation continued from a check answer gets the check tools; every other conversation's servers follow MCP servers alone, and every other fresh run keeps MCP off", "outcome": "pending", "revision": "156ab3bd5", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC4. The turn's start report is read back as the first answer's is: a tool that was not named stops the turn before it is sent, a named server that is absent is recorded, and the brief marks the tools' results as quoted data", "outcome": "pending", "revision": "156ab3bd5", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC5. RFC-BPR-0143's AC04 (a conversation's servers follow MCP servers alone) is amended for this case in the RFC and its amendments before the build; core, launch-rendering and fixture-agent host tests cover AC1 to AC4; verify_documentation passes", "outcome": "pending", "revision": "156ab3bd5", "evidence": {"kind": "observation", "detail": "Not started."}}]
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
