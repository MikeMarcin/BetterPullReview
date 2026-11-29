---
schema: "implement-rfc.card.v1"
id: "BPR-2422"
title: "Antigravity CLI in the core vocabulary, entry storage and Profile Settings"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-vocabulary-and-storage","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC07"]}
---

# BPR-2422: Antigravity CLI in the core vocabulary, entry storage and Profile Settings

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-vocabulary-and-storage` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Core: `agent_protocol::antigravity_acp` (4, `antigravity_acp`), `agent_program::antigravity` (2), `setup_agent::antigravity_cli` (3, `antigravity_cli`, "Antigravity CLI"), built-in profile 5 (`agy`, harness name "Antigravity"), the `unsupported_version` setup failure, `agy`/`agy.exe` as the searched program name, bounded ACP option tokens as efforts, and per-protocol capability checks so the model and effort pickers can be enabled without enabling scratch, builds, personal MCP, system-prompt delivery or the launcher sandbox (grant resolution keeps `Applies` false). Storage: one SQLite transaction widens `agent_setup.chosen` to -1..3, `agent_entries.protocol` to 0..4, `preset` to (-1, 0, 1, 3), `effort` to the ACP token bound and `agent_entry_checks.failure` to the new failure; load and validation paths follow. Profile Settings: the new protocol and preset round-trip without program paths or credentials; an importer that does not know the protocol skips only that entry. Until the driver milestone, a launch of the protocol is refused.

## Acceptance

- **AC07:** Pre-change SQLite data, entry identities, settings and native sessions survive the migration. A mixed Profile Settings export imports in the new build, and the older importer skips only the unknown agent.
- **M1 share of AC05:** the deferred grants and settings (scratch, builds, personal MCP, system-prompt delivery, launcher sandbox) cannot apply to an Antigravity entry; AC05 as a whole closes on BPR-2427.
