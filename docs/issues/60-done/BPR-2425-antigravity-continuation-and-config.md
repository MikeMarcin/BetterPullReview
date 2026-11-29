---
schema: "implement-rfc.card.v1"
id: "BPR-2425"
title: "ACP continuation and model and thinking-level options on the kept connection"
status: "Done"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2424"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC03","AC06"]}
acceptance: [{"criterion":"AC03","outcome":"pass","revision":"0a4455f99","evidence":{"kind":"command","detail":"Fixture side of AC03. qt_agent_antigravity_fixture test_continuation: a second message runs on the same process and session ('1 earlier turns'); after a restart (new launcher and process) the stored handle resumes the session with session/resume ('2 earlier turns'); where only load is advertised, session/load reopens it and its replay is in neither the transcript, the stream, the events nor the findings ('3 earlier turns'); a handle the agent no longer has fails with the recovery wording, opens no session/new and sends nothing. test_a_follow_up_queues: a follow-up during a running turn is never written to it (steer receipt unsent, support protocol), so it queues, and runs as the session's next turn on the kept connection. application_antigravity_acp_decoder test_reopening covers resume/load choice, the separate replay bound and an agent that can neither resume nor load (no new session for a kept conversation). Installed-runtime continuation is BPR-2429's."}},{"criterion":"AC06","outcome":"pass","revision":"0a4455f99","evidence":{"kind":"command","detail":"Fixture side of AC06. qt_agent_antigravity_fixture test_session_options: a configured model is set with session/set_config_option before the first session/prompt; on the kept connection (native_agent_connection::matches ignores requested settings for antigravity_acp) a requested model and effort reach the next turn, model first and then the level the refreshed configOptions offer, with requested, configured and runtime-selected kept apart; an effort the model change made unavailable is refused by name (option_unavailable, 'high is not a thinking level') and no prompt is sent; after a resume a configured model the session does not offer is refused before anything is sent. core_antigravity_agent test_session_options covers core::plan_agent_session_options (model first, refusal by name, absent option, a value that did not take is never set again) and option bounds. Account-reported catalog in the pickers is BPR-2426's; installed-runtime option IDs are BPR-2429's."}}]
---

# BPR-2425: ACP continuation and model and thinking-level options on the kept connection

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Reuse the session across turns while its BPR identity and launch restrictions match; on reconnect prefer advertised `session/resume` with the exact saved handle, else `session/load` with bounded replay kept out of the transcript, findings and usage; a missing or incompatible handle follows the existing recovery flow; opening history sends no inference and a stopped prompt is never resubmitted. `native_agent_connection::matches()` keeps an `antigravity_acp` connection across requested model and effort changes; the host applies the model option first, rereads `configOptions`, validates the effort against the new model, and refuses by name an option that is unavailable. A configured selection is applied before the first prompt and revalidated after resume.

## Acceptance

- **AC03 (fixture side):** second message, restart with the stored handle, no replay in the new turn, a missing handle attaching nothing, a mid-turn follow-up queuing.
- **AC06 (fixture side):** model and effort follow the session's configOptions on the kept connection; an effort invalidated by a model change cannot silently apply.
