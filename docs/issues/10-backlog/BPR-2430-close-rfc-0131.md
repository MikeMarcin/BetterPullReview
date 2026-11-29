---
schema: "implement-rfc.card.v1"
id: "BPR-2430"
title: "Verify and close RFC-BPR-0131"
status: "Backlog"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2422","BPR-2423","BPR-2424","BPR-2425","BPR-2426","BPR-2427","BPR-2428","BPR-2429"]
closeout_for: ["RFC-BPR-0131"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import"}
---

# BPR-2430: Verify and close RFC-BPR-0131

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

RFC base: `d9aefa9401c49d86216c22dee7e3a59ef4d67b70`.

## Closeout checklist

| Criterion | Result | Revision |
|---|---|---|
| **AC01** · On macOS and Linux, setup discovers a supported Antigravity install without an interactive shell's PATH. Check starts no model turn, closes its probe session when supported, and distinguishes session-ready, signed-out and incompatible responses. | Pending | `d9aefa940` |
| **AC02** · An authenticated review using an available Gemini model streams text, reported thinking and tool activity, decodes findings and settles on the matching prompt response. Stop handles a pending permission request, cooperative cancellation and stalled-server process-tree termination (including any child language server). | Pending | `d9aefa940` |
| **AC03** · The same chat continues on a second message and after restart using its stored Antigravity handle. Load replay is absent from the new turn, a missing handle does not attach an unrelated session, and a mid-turn follow-up queues. | Pending | `d9aefa940` |
| **AC04** · Startup and reconnect keep repository customization and MCP startup outside the admitted profile even with a previously trusted folder and permissive user settings. A platform/version without a qualified checkout launch offers Review context only when separately qualified and shows its scope before sending. A previously bound checkout chat refuses resume if that scope becomes unavailable. With neither scope qualified, BPR sends no review content. | Pending | `d9aefa940` |
| **AC05** · Disallowed file writes, external reads, commands and tool network operations are blocked before they run, including actions Antigravity would ordinarily auto-approve. Review context only answers from admitted prompt context with repository tools unavailable. A rejected ACP request appears in activity, and the deferred run modes and grants cannot launch or apply on Antigravity. | Pending | `d9aefa940` |
| **AC06** · Model and thinking-level choices follow account-reported options on the kept connection via `session/set_config_option`. A chosen Gemini model and compatible effort reach the next turn, and an effort that becomes invalid after a model change cannot silently apply. | Pending | `d9aefa940` |
| **AC07** · Pre-change SQLite data, entry identities, settings and native sessions survive the migration. A mixed Profile Settings export imports in the new build, and the older importer skips only the unknown agent. | Pending | `d9aefa940` |
| **AC08** · A tests-on image offers fixture-backed Antigravity. The executable admission (including catalog probes) and frozen launcher checks refuse a real binary reached through discovery or a saved or custom path. | Pending | `d9aefa940` |
| **AC09** · Windows discovers the official `agy.exe` under `%LOCALAPPDATA%\\agy\\bin` with a minimal PATH. Check and review start the validated executable under the existing Windows supervisor. | Pending | `d9aefa940` |
| **AC10** · The published capability row, security overview, Settings guide and removal notices reflect the qualified controls, auth requirements and Antigravity-owned data. The documentation gate passes. | Pending | `d9aefa940` |

## Checkpoint

Kept by the implementer as work proceeds; see the latest dated entry below.
