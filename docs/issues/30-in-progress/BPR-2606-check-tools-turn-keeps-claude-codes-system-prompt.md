---
schema: "implement-rfc.card.v1"
id: "BPR-2606"
title: "Remove the check tools: check questions and Ask more launch the agent like any Agent tab turn"
status: "In Progress"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2604"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"simplification","origin":"owner, 2026-12-10: \"if we can't do it easily, reliably, and cheaply then just let the agent launch normally. The only reason we were trying to disable MCP is for cost.\" Chose: remove check tools; keep the MCP servers setting","related_cards":["BPR-2604","BPR-2565"]}
acceptance: []
---

# BPR-2606: Remove the check tools

The owner, 2026-12-10, on BPR-2604's trade-off (a limited agent replaced
Claude Code's own system prompt): "if we can't do it easily, reliably, and
cheaply then just let the agent launch normally. The only reason we were
trying to disable MCP is for cost." Asked how far to go, the owner chose to
remove the check tools and keep the existing **MCP servers** setting (Off,
or Use the agent's own configuration) as the one cost control.

## Acceptance

- AC1. The Check tools field (BPR-2565) is gone from agent setup and
  Babysitting options; stored values are dropped on read without error.
- AC2. A check question and Ask more on a check answer (BPR-2604) launch the
  agent exactly like an ordinary Agent tab turn: Claude Code's own system
  prompt, no `bpr-check-tools-turn` agent, the MCP servers setting decides
  whether the agent's own servers load. Ask more on a check answer stays
  offered.
- AC3. Code, tests and docs that only served check tools are removed
  (core check_tools, the launch agent, the unnamed-tool stop, the warning
  text); RFC-BPR-0143 is amended (withdrawn or marked superseded with the
  owner's words), and settings/product-contract docs no longer mention
  check tools.
- AC4. `application_check_failure_public_path`,
  `application_agent_launch_policy`, `application_agent_launch`,
  `application_review_round_trip_composition_contract` (resealed if needed),
  `architecture_boundaries`, core-only and the documentation gate pass.
