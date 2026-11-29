---
schema: "implement-rfc.card.v1"
id: "BPR-2425"
title: "ACP continuation and model and thinking-level options on the kept connection"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2424"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC03","AC06"]}
---

# BPR-2425: ACP continuation and model and thinking-level options on the kept connection

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Reuse the session across turns while its BPR identity and launch restrictions match; on reconnect prefer advertised `session/resume` with the exact saved handle, else `session/load` with bounded replay kept out of the transcript, findings and usage; a missing or incompatible handle follows the existing recovery flow; opening history sends no inference and a stopped prompt is never resubmitted. `native_agent_connection::matches()` keeps an `antigravity_acp` connection across requested model and effort changes; the host applies the model option first, rereads `configOptions`, validates the effort against the new model, and refuses by name an option that is unavailable. A configured selection is applied before the first prompt and revalidated after resume.

## Acceptance

- **AC03 (fixture side):** second message, restart with the stored handle, no replay in the new turn, a missing handle attaching nothing, a mid-turn follow-up queuing.
- **AC06 (fixture side):** model and effort follow the session's configOptions on the kept connection; an effort invalidated by a model change cannot silently apply.
