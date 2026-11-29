---
schema: "implement-rfc.card.v1"
id: "BPR-2424"
title: "ACP driver: one supervised agy acp connection runs a review turn and stops it"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2423"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC02"]}
---

# BPR-2424: ACP driver: one supervised agy acp connection runs a review turn and stops it

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

The `antigravity_acp` driver in the agent adapter and application launch: negotiate ACP v1 with no filesystem or terminal capabilities, `session/new` with `mcpServers: []`, persist the opaque `sessionId` through the native-handle write before the first prompt, deliver BPR instructions and supplements as message context within the 8 MiB input limit, stream text, thinking and tool activity, decode `bpr-findings`, settle on the matching `session/prompt` response by stop reason, keep configured, runtime-selected and actual models distinct, show Not reported cost. Stop cancels pending permission requests, sends one `session/cancel`, waits two seconds, then retires the connection and terminates the process tree. Steering is unavailable; queueing follows RFC-BPR-0126.

## Acceptance

- **AC02 (fixture side):** streaming, findings, matching settlement and the three Stop paths against the fixture. The installed-runtime side is BPR-2429's.
