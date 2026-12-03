---
schema: "implement-rfc.card.v1"
id: "BPR-2480"
title: "One launch path: the builder, the entry process, Check and the agent adapter render through the profile"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2479"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-rendering", "origin": "RFC-BPR-0134 proposed card DRAFT-0002, filed 2026-12-02", "stage": "1", "criteria": ["AC03"]}
---

# BPR-2480: One launch path: the builder, the entry process, Check and the agent adapter render through the profile

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0002, stage 1); milestone `launch-rendering` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Application and agent adapter: `build_agent_launch` fills a `launch_intent` and renders through the entry's profile; `agent_entry_process` resolves the entry's profile and passes the `fixed` part in instead of editing arguments (`drop_writing_settings` becomes Standard for a launcher); Codex's `--cd` becomes a `{workspace}` placeholder the adapter binds instead of an index; Setup's Check, the model catalogue request and every run kind go through the same path with the entry's own Program; Antigravity's qualification record is placed as a part instead of searched for after `acp`.

## Acceptance

- **AC03:** Check, the test, the preview and a run of one entry start the same Program with the same fixed arguments and the same rendering for the same kind of run; the preview's list for a kind of run is the list that run is started with, placeholders aside.
