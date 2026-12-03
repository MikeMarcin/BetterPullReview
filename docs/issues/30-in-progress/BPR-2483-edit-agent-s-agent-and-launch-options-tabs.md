---
schema: "implement-rfc.card.v1"
id: "BPR-2483"
title: "Edit agent's Agent and Launch Options tabs"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480", "BPR-2481"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-options-editor-and-test", "origin": "RFC-BPR-0134 proposed card DRAFT-0005, filed 2026-12-02", "stage": "2", "criteria": ["AC02", "AC04", "AC05", "AC17"]}
---

# BPR-2483: Edit agent's Agent and Launch Options tabs

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0005, stage 2); milestone `launch-options-editor-and-test` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Qt: Edit agent's two tabs built from the Settings pages' rows, switches and segmented choices; the Launch Options parts editor with the live argument list, Your arguments, Add arguments between, How options are written, What is sent, The agent's own tools (MCP servers, Web search) and The launcher itself; refusals named beside the offending line. Loads `frontend-design:frontend-design`.

## Acceptance

- **AC02:** An entry's order, an option's spelling, a list's form, a delivery and a hardening part's sending can each be changed on Launch Options, and the next launch of that entry is written that way without a restart.
- **AC04:** No profile, edited, imported or damaged on disk, starts a launch the core's argument checks refuse today; such a profile cannot be saved or applied, and the editor names the rule and the argument.
- **AC05:** A required part is rendered whatever a profile says; a hardening part can be not sent only by a custom agent, and that is shown on the Launch Options tab, in the argument list and in an import's preview.
- **AC17:** The Agent tab holds Name, Speaks, Program, Model, Effort, Scratch folder starts and Build and run tests, and shows the entry's arguments and its profile's name read-only under Program. Arguments, Check, MCP servers, Web search, Instructions, Skills, Strict run checks and Rely on the launcher's sandbox are on Launch Options with the values and the warnings they have today. On both tabs an on/off setting is the Settings pages' switch row and a choice among named values is their segmented choice.
