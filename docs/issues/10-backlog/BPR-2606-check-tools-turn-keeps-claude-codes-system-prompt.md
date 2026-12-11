---
schema: "implement-rfc.card.v1"
id: "BPR-2606"
title: "A continued check-tools turn keeps Claude Code's own system prompt"
status: "Backlog"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2604"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"follow-up","origin":"owner, 2026-12-10, on BPR-2604's trade-off: \"keep claude code's system prompt, file a follow-up\"","related_cards":["BPR-2604","BPR-2565"]}
acceptance: []
---

# BPR-2606: A continued check-tools turn keeps Claude Code's own system prompt

[[BPR-2604]] lets Ask more on a check answer continue in the Agent tab with
the named check tools. On Claude Code it does this by selecting an agent of
its own, `bpr-check-tools-turn`, whose tool list holds the Agent tab's
built-ins plus only the named check tools. That agent's prompt takes the
place of Claude Code's own system prompt, and the turn has no helper agents
(Task, Agent) and no tool search.

The owner wants Claude Code's own system prompt kept on those turns.

## Acceptance

- AC1. A continued check-tools turn on Claude Code runs under Claude Code's
  own system prompt; the Agent tab's instructions follow it as on any Agent
  tab turn.
- AC2. The turn still offers only the named check tools of their servers:
  no other tool of a named server, no unnamed server, no `.mcp.json` from
  the checkout. An unnamed MCP tool, or its use, still stops the turn
  (BPR-2604 AC4).
- AC3. Helper agents and tool search are available as on an ordinary Agent
  tab turn, unless allowing them would let an unnamed MCP tool in; the card
  records which, with evidence.
- AC4. `application_check_failure_public_path`,
  `application_agent_launch_policy`, `core_check_tools`,
  `application_review_round_trip_composition_contract`,
  `architecture_boundaries` and the documentation gate pass.

## Notes

Look for a launch shape that narrows tools without an agent definition: for
example `--allowedTools`/`--disallowedTools` naming `mcp__server__tool`
entries with a generated `--mcp-config` and `--strict-mcp-config`, or an
agent definition that appends to rather than replaces the system prompt, on
the Claude Code version the app qualifies.
