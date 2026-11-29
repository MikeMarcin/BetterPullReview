---
schema: "implement-rfc.card.v1"
id: "BPR-2424"
title: "ACP driver: one supervised agy acp connection runs a review turn and stops it"
status: "Done"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2423"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC02"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"0a4455f99","evidence":{"kind":"command","detail":"Fixture side of AC02 (installed-runtime side is BPR-2429's). qt_agent_antigravity_fixture runs the real launcher, kept connection and protocol loop against the fixture `agy acp` (macOS arm64, 3 repeats): initialize offers no fs or terminal, session/new names mcpServers [], the sessionId is stored through SaveNativeHandle before session/prompt; thought (thinking, never kept), read tool call (activity and ToolActivity) and chunked text stream; the bpr-findings block decodes through decode_agent_review_findings; the turn settles on its own prompt response: end_turn, max_tokens (kept, warned), refusal (said); runtime version and the runtime-selected model are reported apart from configured and requested; cost is not reported. A non-JSON line, an undeclared notification/update and an fs/read_text_file request (refused in activity, answered -32601), and an answer past its bound are covered. Stop: a pending permission request is answered cancelled with one session/cancel and settles within 2 s keeping the connection; a slow turn cancels cooperatively within 2 s and its connection takes the next turn, the prompt never resent; a stalled server (ignores session/cancel) is ended after the 2 s grace and its child language server is gone (POSIX check). application_antigravity_acp_decoder covers request order, correlation (causal_violation), stale session, version, sign-in and the Stop writes. Steering is unavailable (steer receipt unsent/protocol). A tests-off build starts no agy until a review scope is qualified (BPR-2427/BPR-2429). 190 of 191 agent/setup/fixture/architecture tests passed; the one failure was a source-text check of the renamed cancellation probe, updated and passing."}}]
---

# BPR-2424: ACP driver: one supervised agy acp connection runs a review turn and stops it

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

The `antigravity_acp` driver in the agent adapter and application launch: negotiate ACP v1 with no filesystem or terminal capabilities, `session/new` with `mcpServers: []`, persist the opaque `sessionId` through the native-handle write before the first prompt, deliver BPR instructions and supplements as message context within the 8 MiB input limit, stream text, thinking and tool activity, decode `bpr-findings`, settle on the matching `session/prompt` response by stop reason, keep configured, runtime-selected and actual models distinct, show Not reported cost. Stop cancels pending permission requests, sends one `session/cancel`, waits two seconds, then retires the connection and terminates the process tree. Steering is unavailable; queueing follows RFC-BPR-0126.

## Acceptance

- **AC02 (fixture side):** streaming, findings, matching settlement and the three Stop paths against the fixture. The installed-runtime side is BPR-2429's.
