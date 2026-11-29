---
schema: "implement-rfc.card.v1"
id: "BPR-2422"
title: "Antigravity CLI in the core vocabulary, entry storage and Profile Settings"
status: "Done"
rfcs: ["RFC-BPR-0131"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-vocabulary-and-storage","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC07"]}
acceptance: [{"criterion":"AC07","outcome":"pass","revision":"72c1b34f7","evidence":{"kind":"command","detail":"sqlite_agent_setup_storage (pre-RFC-BPR-0131 store widened in one transaction; settings, identities, kept checks, native session and queue intact; Antigravity entry, choice and check round-trip), core_agent_configuration test_antigravity_shares (mixed export imports; unknown-protocol importer skips only that agent)"}},{"criterion":"M1 share of AC05","outcome":"pass","revision":"72c1b34f7","evidence":{"kind":"command","detail":"core_antigravity_agent test_deferred_settings_never_apply (Applies false, no scratch/builds/personal MCP/system prompt/launcher sandbox, steering unavailable), qt_agent_setup_view (dialog disables deferred settings); remaining AC05 on BPR-2427"}}]
---

# BPR-2422: Antigravity CLI in the core vocabulary, entry storage and Profile Settings

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-vocabulary-and-storage` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Core: `agent_protocol::antigravity_acp` (4, `antigravity_acp`), `agent_program::antigravity` (2), `setup_agent::antigravity_cli` (3, `antigravity_cli`, "Antigravity CLI"), built-in profile 5 (`agy`, harness name "Antigravity"), the `unsupported_version` setup failure, `agy`/`agy.exe` as the searched program name, bounded ACP option tokens as efforts, and per-protocol capability checks so the model and effort pickers can be enabled without enabling scratch, builds, personal MCP, system-prompt delivery or the launcher sandbox (grant resolution keeps `Applies` false). Storage: one SQLite transaction widens `agent_setup.chosen` to -1..3, `agent_entries.protocol` to 0..4, `preset` to (-1, 0, 1, 3), `effort` to the ACP token bound and `agent_entry_checks.failure` to the new failure; load and validation paths follow. Profile Settings: the new protocol and preset round-trip without program paths or credentials; an importer that does not know the protocol skips only that entry. Until the driver milestone, a launch of the protocol is refused.

## Acceptance

- **AC07:** Pre-change SQLite data, entry identities, settings and native sessions survive the migration. A mixed Profile Settings export imports in the new build, and the older importer skips only the unknown agent.
- **M1 share of AC05:** the deferred grants and settings (scratch, builds, personal MCP, system-prompt delivery, launcher sandbox) cannot apply to an Antigravity entry; AC05 as a whole closes on BPR-2427.

## Evidence (2026-11-29, `72c1b34f7`)

- **AC07, SQLite:** `sqlite_agent_setup_storage` ("store from before RFC-BPR-0131"): a profile with a Claude stream JSON custom entry (identity kept), the popular Codex, a chosen agent, two kept checks, a native conversation and a queue has its `agent_setup`, `agent_entries` and `agent_entry_checks` put back in their pre-change form; the new store widens all three in one transaction (`widen_agent_tables`), leaves no `widened_` table, and every setting, identity, kept check, the native conversation and the queue read back unchanged. The widened tables then hold an Antigravity entry (protocol 4, preset 3) with a 64-byte ACP thinking level, choice 3 and an `unsupported_version` check, which survive a restart; the schema refuses preset 2 and protocol 5. The existing rollback case still leaves a failed rebuild's file byte-identical.
- **AC07, Profile Settings:** `core_agent_configuration` (`test_antigravity_shares`): a mixed export (custom Claude + Antigravity CLI) writes `antigravity_acp`/`antigravity_cli`, no discovered program path, program name or identity; the new build decodes and applies both into a valid list. With both names replaced by names no build knows (what an older importer's `protocol_of` sees), only that agent is `unsupported_protocol` and the known agent imports as before. The older importer's skip rule itself is unchanged code (`protocol_of`/`preset_of` loop the enums it knows; `test_item_problems` covers it at the old revision too).
- **M1 share of AC05:** `core_antigravity_agent` (`test_deferred_settings_never_apply`): `protocol_capabilities(antigravity_acp)` enables only the model and effort; with `ScratchStarts` on, a scratch choice, builds and a build answer, `resolve_agent_grant` keeps `Applies` false and grants neither; launcher sandbox refused for preset and custom entries; steering reports `protocol`. Host and Qt call sites (`window_agent_setup.cpp`, `agent_entry_dialog.cpp`) use the capability, not `entry_settings_program`; `qt_agent_setup_view` shows the dialog with model enabled and scratch, builds, MCP and instructions disabled, keeping protocol and reported effort on edit.
- **Vocabulary and identities:** `core_antigravity_agent`, `core_agent_profile` (five built-in profiles, the first four unchanged), `core_agent_setup`, `core_agent_entry` (existing slots 1001..1364 unchanged; Antigravity 1401..1464).
- **Nothing reaches agy before milestone 2:** `build_agent_launch` refuses the protocol (`invalid_profile`), `build_agent_status_launches` and the catalog probe run nothing for it, and the tests-on built-in offer leaves its profile out.
- Broad run: `ctest --preset dev -R "agent|architecture_boundar|configuration|setup|profile_settings|qt_composed"` 168/168 passed (full dev build at `72c1b34f7`'s tree); `core-only` preset build and 53 agent/configuration tests passed; `coding-format-check` and `tidy.py --changed --warnings-as-errors` passed; documentation gate `DOCUMENTATION_OK`.

## Notes

- The effort column and validation were widened to a 64-byte ACP token now, so the RFC's single migration also covers whatever thinking-level IDs qualification reports (BPR-2429 records the wire IDs).
- The failure check's widening also fixes a latent refusal: the previous `-1..7` check rejected BPR-2305's kept failures 9 to 11, failing the whole agent-list write.
- A build before this one that opens a migrated file clamps protocol 4 to 3 and would refuse the list holding an Antigravity entry; downgrading a profile is outside the RFC, which covers older importers of Profile Settings only.
