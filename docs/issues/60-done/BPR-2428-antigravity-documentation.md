---
schema: "implement-rfc.card.v1"
id: "BPR-2428"
title: "Document Antigravity CLI's qualified controls and owned data"
status: "Done"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2425","BPR-2426","BPR-2427"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC10"]}
acceptance: [{"criterion":"AC10","outcome":"pass","revision":"92bcf3233","evidence":{"kind":"command","detail":"python3 scripts/verify_documentation.py --root . -> DOCUMENTATION_OK; ctest -R 'antigravity|profile_data_reset|agent_session_menu|agent_session_manage|architecture_boundar|fixture_agent_answers' 17/17 on the dev build; the capability row, security overview, Settings guide, storage notes and the Clear local data and session-deletion copy state the qualified-only launch, sign-in outside the app, MCP Off, refusals, Antigravity-owned data and that no version is qualified in this release"}}]
---

# BPR-2428: Document Antigravity CLI's qualified controls and owned data

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Update the published capability row, the security overview, the Settings guide and the Clear local data and session-deletion copy so they reflect the qualified scope and controls, the sign-in requirement (outside BPR) and the history, logs and sign-in Antigravity owns. Run the documentation gate.

## Acceptance

- **AC10:** The published capability row, security overview, Settings guide and removal notices reflect the qualified controls, auth requirements and Antigravity-owned data. The documentation gate passes.

## Evidence (2026-11-29)

What ships now, stated in each published place: Antigravity CLI is found, offered and listed; it signs in outside BetterPullReview; it runs only under a recorded qualification of the platform and exact version, in that record's scope (read-only checkout or Review context only); MCP must be Off and the deferred modes do not apply; every permission request is refused with the agent's own `reject_once`; and no version is qualified on any platform in this release, so Check says the version isn't qualified, the Agent tab says it isn't qualified, and nothing of a review is sent.

- **Capability row:** [AI agent boundary](../../architecture/ai-agent-boundary.md), the Antigravity ACP row of "Tested protocol capability boundary" (settings sent as `session/set_config_option` by reported option IDs, facts admitted, cost Not reported, launch only under a recorded qualification), the registry paragraph (five profiles), and the new section "Antigravity CLI (RFC-BPR-0131)" (authority, qualification and recorder, what ships now).
- **Security overview:** [corporate security overview](../../security/corporate-security-overview.md): `agy` in the program list and an Antigravity CLI bullet under AI agents (sign-in outside the app, Antigravity-owned data left by Clear local data, qualified launch and scope, no client fs or terminal, no MCP server, refusals, nothing qualified in this release).
- **Settings guide:** [Settings](../../development/settings.md): Add agent… lists Antigravity CLI; Check bullet; new "Antigravity CLI" subsection (finding it, Install, signing in with `agy` or `agy acp --login`, qualified versions and scopes, the not-qualified state, Check, model and thinking level, MCP Off and the modes that do not apply, what Antigravity keeps). A custom agent cannot be made to speak Antigravity's protocol, as `agent_entry_dialog` offers it only to an imported entry.
- **Removal notices:** Clear local data's Agent sessions line and its "stays" list now name "Claude Code’s, Codex’s and Antigravity CLI’s own sessions, logs and sign-ins" (`profile_data_reset_views.cpp`), the session-deletion confirmation names Antigravity CLI's session files (`agent_session_menu.cpp`), and [storage and removal](../../development/storage-and-diagnostics.md) says the same; the core and application headers' comments follow.
- **Verified on `92bcf3233`** (macOS arm64): documentation gate `DOCUMENTATION_OK`; full dev build; 17 of 17 of `antigravity|profile_data_reset|agent_session_menu|agent_session_manage|architecture_boundar|fixture_agent_answers` (`qt_profile_data_reset_views` and `qt_agent_session_menu` assert the new words; `qt_agent_session_menu` first failed on its old wording, then was updated); core-only 11 of 11 of the same selector; clang-format 22 and clang-tidy clean on the changed files.
