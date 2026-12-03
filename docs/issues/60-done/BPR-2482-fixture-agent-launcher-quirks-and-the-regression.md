---
schema: "implement-rfc.card.v1"
id: "BPR-2482"
title: "Fixture agent launcher quirks and the regression courses"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-profile-store-and-quirks", "origin": "RFC-BPR-0134 proposed card DRAFT-0004, filed 2026-12-02", "stage": "1", "criteria": ["AC08"]}
acceptance: [{"criterion":"AC08","outcome":"pass","revision":"570561a98","evidence":{"kind":"command","detail":"This card's part of AC08 (the milestone's exit: the quirks and a course per Shape card that runs the pre-fix command line and sees the failure; naming the setting and applying the offered edit complete with BPR-2485's remedies and Try this fix). Fixture agent: leading --fixture-quirk NAME pairs (refused anywhere else) for separate-folder-is-start (replacing BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER), print-first, always-print, appends-argument, drops-system-prompt, drops-plugin-folder, last-settings-win, sign-in-in-user-settings, bare-needs-a-key, own-option-first, enters-its-own-folder, and in Codex mode drops-developer-instructions, refuses-cd, user-web-search-live; fixture_agent_tests.py checks each on the binary, both ways. qt_launch_quirk_courses, through application::agent_entry_process over the real agent_process_launcher with an added agent whose own arguments choose the quirk: BPR-2467 Folders=separate ends working_directory_mismatch in the scratch folder, Standard answers; BPR-2306/2178 print mode after the model is not_signed_in, print first answers; BPR-2142 the rules last are refused before start (agent_launch_unsafe_message) and started by hand fail 'Input must be provided', Standard answers; BPR-2140 and BPR-2305 the system prompt / developer_instructions never arrive (marker missing), Delivery in the message arrives; BPR-1916/2463 native skills end skills_not_loaded, copied answers; BPR-2259/1896 a launcher profile sending the writing settings is not_signed_in on a writing run, Standard for a launcher answers; BPR-2242 the core refuses --setting-sources \"\" (settings_not_user_only) and by hand it is not_signed_in, Standard answers; BPR-1375 --bare as the reviewer's own argument is not signed in, Standard answers; BPR-2441 --cd PATH exits naming --cd, --cd=PATH answers; BPR-2437 Codex: one override alone is refused by inspect_codex_web_search_arguments and by hand searches, Standard and the reviewer's own tightening argument do not; BPR-2440 the launcher's own folder is refused, --workdir={workspace} answers in the workspace; BPR-2348 own option first once answers; BPR-2429 a relative settings folder is refused by inspect_antigravity_arguments before a session. Not here: the Antigravity start-log quirks (relative-settings-folder-falls-back, unknown-agent-falls-back, drops-agent-option, starts-in-auto) are BPR-2488's check at start; ignores-cd is not emulated, since Codex JSONL reports no working folder to the decoder; the sandbox wrapper stub keeps its non-Shape variants (signed-out, no-status, silent), its Shape rules (print-first, always-print, wrong-cwd as enters-its-own-folder) now being fixture quirks"}}]
---

# BPR-2482: Fixture agent launcher quirks and the regression courses

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0004, stage 1); milestone `launch-profile-store-and-quirks` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The fixture agent gains named quirks chosen by its own leading `--fixture-quirk NAME` (folding in `BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER` and the sandbox wrapper stub variants), one per Shape row of the RFC's inventory, and a course per Shape card runs the command line that shipped before its fix against the quirk. The courses that need remedies and Try this fix (BPR-2485) assert the failure here and gain the edit step there.

## Acceptance

- **AC08:** For each Shape card of the inventory, a fixture course runs the command line that shipped before its fix against the matching quirk, sees the failure name the setting, applies the offered edit and sees the run answer. For [[BPR-2437]]'s Codex half the edit is the reviewer's own tightening argument; for [[BPR-2429]] the course shows the launch refused before a session, since no edit is offered.
