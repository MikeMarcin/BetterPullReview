---
schema: "implement-rfc.card.v1"
id: "BPR-2486"
title: "Sharing launch profiles: Profile Settings version 5, profiles on their own, the import preview"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2481", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "remedies-and-sharing", "origin": "RFC-BPR-0134 proposed card DRAFT-0008, filed 2026-12-02", "stage": "3", "criteria": ["AC06", "AC11"]}
---

# BPR-2486: Sharing launch profiles: Profile Settings version 5, profiles on their own, the import preview

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0008, stage 3); milestone `remedies-and-sharing` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

An agent item's `launch`, the launch profiles section, file version 5 (a version 4 file reads as before; an older application refuses version 5 as newer), validation of an imported profile against the catalogue for every run kind and Web search value, the hardening tick, and the import preview in words.

## Acceptance

- **AC06:** A profile's own arguments are covered by the same checks as the application's; `{workspace}` and `{scratch}` are replaced only by folders the host made for that launch.
- **AC11:** A profile exported from one profile and imported into another renders the same arguments; a version 4 Profile Settings file imports as before; a profile naming something the catalogue lacks is refused whole with the reason.
