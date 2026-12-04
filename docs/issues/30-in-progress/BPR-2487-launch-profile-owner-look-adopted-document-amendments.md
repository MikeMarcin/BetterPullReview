---
schema: "implement-rfc.card.v1"
id: "BPR-2487"
title: "Launch profile owner look, adopted-document amendments and closeout"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2485", "BPR-2486", "BPR-2488", "BPR-2495"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "owner-look-and-closeout", "origin": "RFC-BPR-0134 proposed card DRAFT-0009, filed 2026-12-02", "stage": "4", "criteria": ["AC13", "AC14"]}
---

# BPR-2487: Launch profile owner look, adopted-document amendments and closeout

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0009, stage 4); milestone `owner-look-and-closeout` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The owner's attended look on a frozen tests-on build with the fixture agent entries (one question per surface); the amendments to `ai-agent-boundary.md`, `security-threat-model.md`, RFC-BPR-0107, RFC-BPR-0092, RFC-BPR-0132, RFC-BPR-0131 and `settings.md` the RFC names; closeout.

[[BPR-2495]] (2026-12-03) added an Antigravity agent's test table (its seventh column, Restrictions, listed fact by fact) and its fix flow (the settings folder first after `acp`, the review agent last). The test-table and fix-flow looks show them too, on a frozen tests-on build with a custom Antigravity agent whose launcher is the fixture `agy` with `--fixture-quirk folder-must-follow-acp`.

## Acceptance

- **AC13:** The owner, on a frozen tests-on build with the fixture agent entries, accepts the Agent tab, the Launch Options tab, the test table and the fix flow (attended review, one question per surface).
- **AC14:** `architecture_boundaries`, the `core-only` preset and `python3 scripts/verify_documentation.py --root .` pass.
