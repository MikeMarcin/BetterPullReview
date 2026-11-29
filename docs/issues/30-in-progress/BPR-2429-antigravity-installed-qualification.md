---
schema: "implement-rfc.card.v1"
id: "BPR-2429"
title: "Qualify the installed official Antigravity CLI per platform"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2425","BPR-2426","BPR-2427"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC09"]}
---

# BPR-2429: Qualify the installed official Antigravity CLI per platform

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Isolated course with the official binary: record version, platform, launch restrictions and auth outcome. Plant harmless customization fixtures in the workspace (`.agents/rules/`, `.agents/skills/`, `.agents/hooks/`, `.agents/mcp_config.json`, `AGENTS.md`, `GEMINI.md`) and user configuration (`~/.gemini/config/mcp_config.json`, `~/.gemini/antigravity-cli/settings.json` with permissive Allow/Turbo rules) and observe that none start or apply before and during a turn. In a controlled authenticated course with non-private content, show blocked operations under permissive settings; for checkout access, include an already-trusted workspace. Verify cached sign-in, the wire configOptions IDs, session/close cleanup, cold start within 15 seconds, process-tree teardown of the child language server on Stop and quit, cancel and exact-ID continuation. Record which scope each platform qualified. Steps that need the owner's own Antigravity sign-in or a human-only device go to the owner as a wizard.

## Acceptance

- **Installed-runtime side of AC01 to AC06 and AC09**, per platform, with the exact version and the scope that passed. Fixture success is not this evidence.
