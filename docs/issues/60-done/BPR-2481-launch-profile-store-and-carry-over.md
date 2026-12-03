---
schema: "implement-rfc.card.v1"
id: "BPR-2481"
title: "Launch profile store and carry-over"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2479"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-profile-store-and-quirks", "origin": "RFC-BPR-0134 proposed card DRAFT-0003, filed 2026-12-02", "stage": "1", "criteria": ["AC12"]}
acceptance: [{"criterion":"AC12","outcome":"pass","revision":"570561a98","evidence":{"kind":"command","detail":"sqlite_agent_setup_storage: a store written before agent_entry_launch_profile (table dropped) reads every agent back with no Launch, a custom Claude agent on Standard for a launcher whose Instructions-in-the-message setting is the profile's Delivery, a Codex agent with the system prompt and native skills equal to Standard (Codex JSONL), its Arguments, Check, Web search and MCP servers unchanged; two profiles (order, separate folders, comma rules, a {workspace} argument; Codex --cd=PATH) round-trip after a restart; a widening profile (-c web_search=\"live\") is refused at save with nothing changed (AC15 at save); a damaged row (forms='folders=sideways') leaves that agent on Standard and Not tested (its kept check dropped) while the list and the other agent's check are read; a row naming another Standard is refused the same way and a row left for an earlier incarnation of a reused slot is ignored. core_launch_profile: entry_launch_profile (Standard per kind, Delivery from Instructions/Skills, none for the plain-text harness), launch_profile_differs/launch_profile_differences, inspect_agent_entry's invalid_launch_profile (another Standard, Delivery held twice, widens_web_search, a popular agent not sending writing settings) and fit_entry_launch. The entry process, Check's Claude stream JSON and Codex instructions probes and the edit dialog follow the entry's profile; application_agent_launch_equivalence (118 lists from before RFC-BPR-0134) still passes, so a carried-over entry launches unchanged. core-only 417/417; focused dev run 40/41 (the one failure application_large_review_launch is the nongating Debug responsiveness budget, recorded on BPR-2479 too); architecture_boundaries pass; clang-format 22.1.8 and clang-tidy (LLVM 22) clean on changed units; DOCUMENTATION_OK. Profile Settings version 5 (writing launch beside instructions and skills) is BPR-2486's"}}]
---

# BPR-2481: Launch profile store and carry-over

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0003, stage 1); milestone `launch-profile-store-and-quirks` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

SQLite: one table of per-entry differences from the Standard; a row that cannot be read leaves the entry on Standard and marks it Not tested, never refusing the agent list. Carry-over: every entry starts on its Standard, and an entry's Instructions and Skills values move into its profile's Delivery (an entry with System prompt and native skills differs in nothing).

## Acceptance

- **AC12:** An entry carried over from the build before this RFC keeps its Arguments, Check, MCP servers, Web search, Instructions and Skills behaviour and needs no action.
