---
schema: "implement-rfc.card.v1"
id: "BPR-2481"
title: "Launch profile store and carry-over"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2479"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-profile-store-and-quirks", "origin": "RFC-BPR-0134 proposed card DRAFT-0003, filed 2026-12-02", "stage": "1", "criteria": ["AC12"]}
---

# BPR-2481: Launch profile store and carry-over

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0003, stage 1); milestone `launch-profile-store-and-quirks` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

SQLite: one table of per-entry differences from the Standard; a row that cannot be read leaves the entry on Standard and marks it Not tested, never refusing the agent list. Carry-over: every entry starts on its Standard, and an entry's Instructions and Skills values move into its profile's Delivery (an entry with System prompt and native skills differs in nothing).

## Acceptance

- **AC12:** An entry carried over from the build before this RFC keeps its Arguments, Check, MCP servers, Web search, Instructions and Skills behaviour and needs no action.
