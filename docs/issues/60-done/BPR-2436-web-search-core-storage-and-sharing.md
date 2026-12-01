---
schema: "implement-rfc.card.v1"
id: "BPR-2436"
title: "Web search in core run policy, SQLite migration, and Profile Settings"
status: "Done"
rfcs: ["RFC-BPR-0132"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-core-and-storage","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md","criteria":["AC05"]}
acceptance: [{"criterion":"AC05","outcome":"pass","revision":"bd7be7f51","evidence":{"kind":"command","detail":"core_agent_configuration (test_web_search_shares: Claude/Codex/Antigravity round-trip, unsupported Codex search_only and Antigravity own refused, omitted web_search reads Off, unknown extra agent field skipped cleanly) and sqlite_agent_setup_storage (pre-RFC-BPR-0132 store migrates Claude Code and Codex to own and Antigravity CLI to Off without changing other settings; new agents start with Off)"}}]
---

# BPR-2436: Web search in core run policy, SQLite migration, and Profile Settings

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-core-and-storage` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

## Scope

Add `core::agent_web_search` (`off`, `search_only`, `own`), per-protocol support (Claude: all three; Codex: `off` and `own`; Antigravity CLI: `off` and `search_only`), effective run-path resolution (`web_search_for` keeps fresh/read-only runs off), migration defaults (`migrated_web_search_for`), `agent_entry::WebSearch` (default `off`), SQLite `agent_entry_web_search` table and atomic migration of existing entries, and Profile Settings (`web_search` / `agent_field::web_search`) round-trip with unknown-field forward compatibility.

## Acceptance

- **AC05:** After the migration, existing Claude Code and Codex entries hold **Use the agent's own configuration**, existing Antigravity entries hold **Off**, and a newly added agent starts with **Off**. Their other settings are unchanged. Profile Settings round-trips the value, and an older importer skips only the unknown field.
