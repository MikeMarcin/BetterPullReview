---
schema: "implement-rfc.card.v1"
id: "BPR-2437"
title: "Web search launch arguments, turn activity, and Antigravity search scope"
status: "Done"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2436"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-launch-and-activity","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md","criteria":["AC01","AC02","AC03"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"7f5965201","evidence":{"kind":"command","detail":"application_agent_launch, application_agent_launch_policy, qt_agent_launch_canary (all passed at 7f5965201): Claude Code Off emits --disallowedTools WebSearch,WebFetch, Search only emits --allowedTools WebSearch --disallowedTools WebFetch, Own emits no web search flags; Codex Off emits -c tools.web_search=false -c web_search=\"disabled\" -c features.apps=false, Own emits none, Search only is refused as invalid_profile; read-only, Enhance, and fresh one-off runs keep web search off under every setting."}},{"criterion":"AC02","outcome":"pass","revision":"7f5965201","evidence":{"kind":"command","detail":"Live probes against installed Claude Code 2.1.319 (Off: init web tools [], reported unable to search, 0 searches completed; Search only: init web tools ['WebSearch'], WebSearch completed with query 'RFC 9110 HTTP Semantics', WebFetch absent and fetch did not complete) and Codex 0.167.0 (Off: no web_search tool, 0 web_search items; --strict-config --print-startup-config verified features.apps=false removes mcp__codex_apps__search_service_web_run); decoder unit tests application_agent_launch and application_antigravity_acp_decoder pass for Claude WebSearch/WebFetch, Codex app-server webSearch and exec web_search, and Antigravity search_web query activity."}},{"criterion":"AC03","outcome":"pass","revision":"7f5965201","evidence":{"kind":"command","detail":"core_antigravity_agent, application_agent_invocation_host, qt_agent_antigravity_fixture, application_fixture_agent_guard_public_path, and scripts/antigravity_qualification.py check (kept: 2, ok: true) all passed at 7f5965201: Antigravity CLI refuses own configuration, launches Search only with --agent=bpr-review-search (written to config/agents/bpr-review-search/agent.md) only when a qualification record names it, refuses before sending when unqualified, and keeps shipped Off records valid."}}]
---

# BPR-2437: Web search launch arguments, turn activity, and Antigravity search scope

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-launch-and-activity` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

## Scope

Plumb `WebSearch` through `agent_invocation_request`, `agent_launch_options`, `agent_launch_request`, and `native_agent_connection::matches`. Emit Claude Code and Codex launch/thread-config flags per value (and always Off on read-only, Enhance, and fresh one-off runs). Add Antigravity's second agent file (`bpr-review-search` with `tools: [read_file, search_web]`) and require a matching qualification record for Search only while keeping existing Off records valid. Decode search tool activity with query text for Claude (`WebSearch`), Codex (`webSearch`/`web_search`), and Antigravity (`search_web`). Verify AC02 against installed Claude Code and Codex CLIs.

## Acceptance

- **AC01:** For Claude Code and Codex, each offered value produces the launch described in RFC-BPR-0132 for a conversation, observed in the launch arguments. A read-only, Enhance or one-off run has web search off under every value.
- **AC02:** With **Off**, a Claude Code or Codex conversation asked to search the web reports that it cannot, and no search tool call completes. With **Search only**, a search completes and appears in tool activity with its query, and a page fetch does not complete.
- **AC03:** Antigravity CLI offers **Off** and **Search only**, never own configuration. **Search only** launches with the search agent file only where a qualification record names it, and otherwise refuses before sending anything. Off keeps the existing records valid.
