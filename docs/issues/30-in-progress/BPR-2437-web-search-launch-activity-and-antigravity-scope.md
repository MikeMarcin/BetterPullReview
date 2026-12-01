---
schema: "implement-rfc.card.v1"
id: "BPR-2437"
title: "Web search launch arguments, turn activity, and Antigravity search scope"
status: "In Progress"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2436"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-launch-and-activity","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md","criteria":["AC01","AC02","AC03"]}
---

# BPR-2437: Web search launch arguments, turn activity, and Antigravity search scope

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-launch-and-activity` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

## Scope

Plumb `WebSearch` through `agent_invocation_request`, `agent_launch_options`, `agent_launch_request`, and `native_agent_connection::matches`. Emit Claude Code and Codex launch/thread-config flags per value (and always Off on read-only, Enhance, and fresh one-off runs). Add Antigravity's second agent file (`bpr-review-search` with `tools: [read_file, search_web]`) and require a matching qualification record for Search only while keeping existing Off records valid. Decode search tool activity with query text for Claude (`WebSearch`), Codex (`webSearch`/`web_search`), and Antigravity (`search_web`). Verify AC02 against installed Claude Code and Codex CLIs.

## Acceptance

- **AC01:** For Claude Code and Codex, each offered value produces the launch described in RFC-BPR-0132 for a conversation, observed in the launch arguments. A read-only, Enhance or one-off run has web search off under every value.
- **AC02:** With **Off**, a Claude Code or Codex conversation asked to search the web reports that it cannot, and no search tool call completes. With **Search only**, a search completes and appears in tool activity with its query, and a page fetch does not complete.
- **AC03:** Antigravity CLI offers **Off** and **Search only**, never own configuration. **Search only** launches with the search agent file only where a qualification record names it, and otherwise refuses before sending anything. Off keeps the existing records valid.
