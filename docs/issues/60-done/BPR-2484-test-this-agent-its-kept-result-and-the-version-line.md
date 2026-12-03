---
schema: "implement-rfc.card.v1"
id: "BPR-2484"
title: "Test this agent, its kept result and the version line"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2482", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-options-editor-and-test", "origin": "RFC-BPR-0134 proposed card DRAFT-0006, filed 2026-12-02", "stage": "2", "criteria": ["AC07"]}
acceptance: [{"criterion":"AC07","outcome":"pass","revision":"01d2aaebb","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_launch_quirk_courses|qt_agent_setup_view|core_launch_profile|sqlite_agent_setup_storage|fixture_agent_answers)$'","detail":"build_launch_test makes one launch of a review's shape: an empty temporary workspace and scratch folder, the grant's rules, a staged marker skill, instructions asking for a marker word and a one-line question carrying a nonce, on the entry's own model and the entry's profile and arguments, with a synthetic supplement holding no pull request content; it is rendered and checked as agent_entry_process renders a run. core::decide_launch_test reports Starts, Signed in, Folder, Skills, Instructions and Question separately, later checks not reached, and the first failure's remedy. Through the fixture agent (course_test_this_agent): Claude Standard all pass in one request; drops-system-prompt fails Instructions -> instructions-in-message, which then passes; separate-folder-is-start fails Folder -> write-folders-joined; print-first fails Signed in -> print-first; drops-plugin-folder fails Skills -> skills-copied; Codex JSONL Standard passes. The tab says 'At most 1 short request, on its model…' before it runs and runs only on Test this agent; the Test window shows one row per command line and a column per check, the sentence with the remedy, the requests spent and the reported version. The kept result (profile, version, time, passed) round-trips in agent_entry_launch_test and a later failed run whose reported version differs says 'Its version changed since it was last tested (A to B).' Antigravity's test is BPR-2488's start check."}}]
---

# BPR-2484: Test this agent, its kept result and the version line

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0006, stage 2); milestone `launch-options-editor-and-test` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

One launch of the run's real shape (temporary workspace, scratch folder with the grant's rules, a staged marker skill, marker instructions, a nonce question) on the entry's own model; a table row per command line tried and a column per check; the kept result (profile tested, reported version, time) and the version-changed line on later failures.

## Acceptance

- **AC07:** Test this agent sends no pull request content, runs on the entry's own model, states its largest number of requests before it runs, never runs unasked, and reports each check separately with the first failure's remedy.
