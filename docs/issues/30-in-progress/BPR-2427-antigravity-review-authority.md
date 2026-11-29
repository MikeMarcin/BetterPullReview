---
schema: "implement-rfc.card.v1"
id: "BPR-2427"
title: "Antigravity review scope, MCP Off and tool authority"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2424"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-review-authority","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC04","AC05"]}
---

# BPR-2427: Antigravity review scope, MCP Off and tool authority

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-review-authority` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Private review chats with MCP Off only. A qualified read-only BPR-owned workspace bound to the review and revision, or Review context only (`core::brief_workspace`): an empty BPR-owned directory, no checkout, no added roots, the brief, selections and bounded diff hunks as text, no repository file tools. The scope shows before the first send, binds to the conversation across queued turns and exact-ID resume, and refuses with history kept when it becomes unavailable. Launch suppresses repository-controlled customization from startup through session/new, load and resume; `mcpServers: []` on every session operation. Server requests are correlated to the active session and turn; policy rejects malformed, stale and out-of-scope ones with the offered `reject_once` option, else cancels and retires the connection; refusals appear in activity. Deferred: scratch, builds, local draft checks, personal MCP, ReadOnlyTools drafting, WritingOnly. An entry using the agent's own MCP configuration must select Off first. Neither scope qualified: no review content is sent.

## Acceptance

- **AC04:** Startup and reconnect keep repository customization and MCP startup outside the admitted profile even with a previously trusted folder and permissive user settings. A platform/version without a qualified checkout launch offers Review context only when separately qualified and shows its scope before sending. A previously bound checkout chat refuses resume if that scope becomes unavailable. With neither scope qualified, BPR sends no review content.
- **AC05:** Disallowed file writes, external reads, commands and tool network operations are blocked before they run, including actions Antigravity would ordinarily auto-approve. Review context only answers from admitted prompt context with repository tools unavailable. A rejected ACP request appears in activity, and the deferred run modes and grants cannot launch or apply on Antigravity.
