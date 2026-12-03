---
schema: "implement-rfc.card.v1"
id: "BPR-2484"
title: "Test this agent, its kept result and the version line"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2482", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-options-editor-and-test", "origin": "RFC-BPR-0134 proposed card DRAFT-0006, filed 2026-12-02", "stage": "2", "criteria": ["AC07"]}
---

# BPR-2484: Test this agent, its kept result and the version line

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0006, stage 2); milestone `launch-options-editor-and-test` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

One launch of the run's real shape (temporary workspace, scratch folder with the grant's rules, a staged marker skill, marker instructions, a nonce question) on the entry's own model; a table row per command line tried and a column per check; the kept result (profile tested, reported version, time) and the version-changed line on later failures.

## Acceptance

- **AC07:** Test this agent sends no pull request content, runs on the entry's own model, states its largest number of requests before it runs, never runs unasked, and reports each check separately with the first failure's remedy.
