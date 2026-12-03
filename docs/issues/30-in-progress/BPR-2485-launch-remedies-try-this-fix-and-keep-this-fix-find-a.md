---
schema: "implement-rfc.card.v1"
id: "BPR-2485"
title: "Launch remedies, Try this fix and Keep this fix, Find a command line that works, the launch report"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2484"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "remedies-and-sharing", "origin": "RFC-BPR-0134 proposed card DRAFT-0007, filed 2026-12-02", "stage": "3", "criteria": ["AC09", "AC10"]}
---

# BPR-2485: Launch remedies, Try this fix and Keep this fix, Find a command line that works, the launch report

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0007, stage 3); milestone `remedies-and-sharing` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Core `launch_remedies` from typed failure facts to ordered profile edits; the failure card's Fix row, Try this fix (Ask again with one edit for one run) and Keep this fix; Find a command line that works (at most four requests); Copy launch report with placeholders only.

## Acceptance

- **AC09:** Try this fix changes one run only; Keep this fix saves the edit and the agent's conversation continues.
- **AC10:** A failure with no shape remedy offers no Fix, and the launch report it copies holds no path, prompt, instruction text or fixed argument unless the reviewer includes theirs.
