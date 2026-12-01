---
schema: "implement-rfc.card.v1"
id: "BPR-2438"
title: "Web search in Settings UI, Agent tab scope line, footer tooltip, and docs"
status: "In Progress"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2437"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-ui-and-docs","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md","criteria":["AC04","AC06"]}
---

# BPR-2438: Web search in Settings UI, Agent tab scope line, footer tooltip, and docs

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-ui-and-docs` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

## Scope

Add the **Web search** control next to **MCP servers** in `agent_entry_dialog` (offering only each protocol's supported values), include `web_search` in Profile Settings dialogs (`agent_configuration_dialogs`), surface the current web search value in the Agent tab scope line (`agentReviewScope`) and footer picker tooltip before the first send (with own configuration described as "the agent's own settings decide"), and document the setting, defaults, and boundaries in the Settings guide, security overview, and agent boundary document.

## Acceptance

- **AC04:** The Agent tab's scope line and the footer tooltip name the current web search value before the first send.
- **AC06:** The Settings guide, the security overview and the agent boundary document describe the setting, its defaults and what each value leaves possible.
