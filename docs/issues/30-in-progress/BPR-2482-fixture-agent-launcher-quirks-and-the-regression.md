---
schema: "implement-rfc.card.v1"
id: "BPR-2482"
title: "Fixture agent launcher quirks and the regression courses"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-profile-store-and-quirks", "origin": "RFC-BPR-0134 proposed card DRAFT-0004, filed 2026-12-02", "stage": "1", "criteria": ["AC08"]}
---

# BPR-2482: Fixture agent launcher quirks and the regression courses

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0004, stage 1); milestone `launch-profile-store-and-quirks` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The fixture agent gains named quirks chosen by its own leading `--fixture-quirk NAME` (folding in `BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER` and the sandbox wrapper stub variants), one per Shape row of the RFC's inventory, and a course per Shape card runs the command line that shipped before its fix against the quirk. The courses that need remedies and Try this fix (BPR-2485) assert the failure here and gain the edit step there.

## Acceptance

- **AC08:** For each Shape card of the inventory, a fixture course runs the command line that shipped before its fix against the matching quirk, sees the failure name the setting, applies the offered edit and sees the run answer. For [[BPR-2437]]'s Codex half the edit is the reviewer's own tightening argument; for [[BPR-2429]] the course shows the launch refused before a session, since no edit is offered.
