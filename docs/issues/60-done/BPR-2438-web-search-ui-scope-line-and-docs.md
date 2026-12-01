---
schema: "implement-rfc.card.v1"
id: "BPR-2438"
title: "Web search in Settings UI, Agent tab scope line, footer tooltip, and docs"
status: "Done"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2437"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-ui-and-docs","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md","criteria":["AC04","AC06"]}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"c9cea3005","evidence":{"kind":"command","detail":"qt_agent_setup_view, qt_agent_footer, qt_composed_github_scale_100, application_fixture_agent_guard_public_path, and application_agent_antigravity_setup_public_path (all passed at c9cea3005): agent_entry_dialog offers per-protocol Web search choices next to MCP servers (Claude: Off/Search only/Own; Codex: Off/Own; Antigravity: Off/Search only; plain-text harness: Off disabled); Agent tab scope line (agentReviewScope) and footer picker tooltip both name the active web search value before the first send (own configuration described as \"the agent's own settings decide\", and Antigravity Search only without a search qualification record states it isn't qualified for web search)."}},{"criterion":"AC06","outcome":"pass","revision":"c9cea3005","evidence":{"kind":"command","detail":"Updated docs/development/settings.md, docs/security/corporate-security-overview.md, and docs/architecture/ai-agent-boundary.md covering the Web search setting, defaults (new vs migrated Claude/Codex vs Antigravity), per-program values and boundaries (including Codex omitting Search only and disabling web_search + features.apps, Antigravity omitting own configuration and requiring separate bpr-review-search qualification), read-only/Enhance/one-off Off override, turn activity queries, and Profile Settings sharing. Verified with scripts/verify_documentation.py (DOCUMENTATION_OK) and tests/scripts/verify_documentation_tests.py (88/88 OK)."}}]
---

# BPR-2438: Web search in Settings UI, Agent tab scope line, footer tooltip, and docs

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-ui-and-docs` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

## Scope

Add the **Web search** control next to **MCP servers** in `agent_entry_dialog` (offering only each protocol's supported values), include `web_search` in Profile Settings dialogs (`agent_configuration_dialogs`), surface the current web search value in the Agent tab scope line (`agentReviewScope`) and footer picker tooltip before the first send (with own configuration described as "the agent's own settings decide"), and document the setting, defaults, and boundaries in the Settings guide, security overview, and agent boundary document.

## Acceptance

- **AC04:** The Agent tab's scope line and the footer tooltip name the current web search value before the first send.
- **AC06:** The Settings guide, the security overview and the agent boundary document describe the setting, its defaults and what each value leaves possible.
