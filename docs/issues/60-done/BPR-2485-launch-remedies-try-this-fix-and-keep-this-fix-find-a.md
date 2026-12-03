---
schema: "implement-rfc.card.v1"
id: "BPR-2485"
title: "Launch remedies, Try this fix and Keep this fix, Find a command line that works, the launch report"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2484"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "remedies-and-sharing", "origin": "RFC-BPR-0134 proposed card DRAFT-0007, filed 2026-12-02", "stage": "3", "criteria": ["AC09", "AC10"]}
acceptance: [{"criterion":"AC09","outcome":"pass","revision":"deb25286b","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_turn_fix|qt_launch_quirk_courses|qt_agent_setup_view|application_agent_setup_host|core_launch_profile|core_agent_entry|application_agent_launch|application_agent_launch_equivalence)$'","detail":"qt_agent_turn_fix: a failed run of an added agent whose stderr shows the BPR-2142 open-list failure shows Fix with the setting and Try this fix; pressing it asks for one run with the edit (agent_invocation_request::TriedLaunch, never stored) and the question again; the run that answers offers Keep this fix, which saves through core::entry_with_launch_remedy and update_agent and says Kept. A launch edit leaves Protocol, Program, Arguments and Strict run checks as they were, so keeps_agent_identity holds and the conversation continues. qt_launch_quirk_courses: for 2467, 2306, 2142, 2140, 2305, 2463, 2259 and 2441 the course runs the pre-fix command line against its quirk, sees launch_failure_of name the failure, applies the first offered edit for one run and sees the run answer; Find for separate-folder-is-start passes on its first row. qt_agent_setup_view: Find a command line that works states its cost, lists the tried row with Use this, and Use this sets that command line on Launch Options. application_agent_setup_host: test_entry and find_command_line run on their lanes."}},{"criterion":"AC10","outcome":"pass","revision":"deb25286b","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_turn_fix|qt_launch_quirk_courses|core_launch_profile)$'","detail":"A failure with no shape remedy (1375, 2437, 2440 in the courses; workspace_option only in qt_agent_turn_fix) offers no Fix row and says No change to its command line is known to fix this, with the pointer's words; Open Launch Options and Copy launch report remain. application::launch_report writes the kind, outcome, failure, version, start-folder kind and the rendered arguments, fixed arguments as placeholders and the reviewer's own as placeholders unless included; no path, prompt or instruction text. Include my own arguments starts off (qt_agent_turn_fix checks the report intent receives false)."}}]
---

# BPR-2485: Launch remedies, Try this fix and Keep this fix, Find a command line that works, the launch report

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0007, stage 3); milestone `remedies-and-sharing` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Core `launch_remedies` from typed failure facts to ordered profile edits; the failure card's Fix row, Try this fix (Ask again with one edit for one run) and Keep this fix; Find a command line that works (at most four requests); Copy launch report with placeholders only.

## Acceptance

- **AC09:** Try this fix changes one run only; Keep this fix saves the edit and the agent's conversation continues.
- **AC10:** A failure with no shape remedy offers no Fix, and the launch report it copies holds no path, prompt, instruction text or fixed argument unless the reviewer includes theirs.
