---
schema: "implement-rfc.card.v1"
id: "BPR-2495"
title: "Antigravity: the remedies for a folder or agent start failure, Test this agent's Restrictions column, and a question asked through the app"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2484", "BPR-2485"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2495--BPR-2495--2f64592ed131.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "antigravity-start-check", "origin": "owner decision 2026-12-03: build the three RFC-BPR-0134 Antigravity pieces BPR-2488 left unbuilt, without waiting on its measurements", "stage": "3", "criteria": ["AC07", "AC09", "AC10", "AC18"]}
acceptance: [{"criterion":"AC09","outcome":"pass","revision":"20e9bc0bf22d7e0fc0d663b92222a9f29787a5fd","evidence":{"kind":"command","detail":"core_launch_profile (test_antigravity_remedies_and_the_restrictions_check), qt_launch_quirk_courses (course_bpr_2495: folder late + folder-must-follow-acp offers settings_folder_first, agent early + agent-must-be-last offers review_agent_last, Standard offers none), qt_agent_turn_fix (no-fix words), application_agent_antigravity_question_public_path (Try this fix one run, nothing saved; Keep this fix saves Standard) pass"}},{"criterion":"AC10","outcome":"pass","revision":"20e9bc0bf22d7e0fc0d663b92222a9f29787a5fd","evidence":{"kind":"command","detail":"core_launch_profile (settings_not_applied offers nothing), qt_launch_quirk_courses (settings-fail-to-load offers no Fix, report names the fact) pass"}},{"criterion":"AC07","outcome":"pass","revision":"20e9bc0bf22d7e0fc0d663b92222a9f29787a5fd","evidence":{"kind":"command","detail":"qt_agent_setup_view (Antigravity Restrictions column shown, facts line by line, cost stated, Find row offers settings folder first), qt_launch_quirk_courses (Test this agent fails Restrictions, Find passes in one row, Standard passes with Folder/Skills dashes) pass"}},{"criterion":"AC18","outcome":"pass","revision":"20e9bc0bf22d7e0fc0d663b92222a9f29787a5fd","evidence":{"kind":"command","detail":"application_agent_antigravity_question_public_path: fixture agy question checked at start and answered; refused start sends no prompt; 6 consecutive passes"}}]
---

# BPR-2495: Antigravity: the remedies for a folder or agent start failure, Test this agent's Restrictions column, and a question asked through the app

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md); milestone `antigravity-start-check` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md). The owner, 2026-12-03, asked for the three pieces [[BPR-2488]] left unbuilt while that card waits on the real-`agy` measurements. [[BPR-2488]]'s parked state is not changed here, and no real `agy` or other agent is run.

## Scope

1. **Remedies** (RFC "Diagnostics that name the setting", the Antigravity rows). "Antigravity did not use BetterPullReview's settings folder": each other spelling the catalogue has for the folder option, then the folder first after `acp`; with none left, not an edit: "Its launcher does not pass the folder on, or cannot reach it." "Antigravity did not load BetterPullReview's review agent": each other spelling, then the agent last; with none left, not an edit. Settings that did not load, or `auto` mode: not an edit, the launch report says which. The catalogue has no other spelling yet ([[BPR-2488]] measurement 2), so the edits are the two moves. Wired into the failure card's Fix / Try this fix / Keep this fix and Find a command line that works ([[BPR-2485]]).
2. **Test this agent for Antigravity** with the seventh column, **Restrictions**: the check made at every start (`core::admit_antigravity_start`), reported fact by fact.
3. **A question through the composed application** with the Antigravity fixture agent: asked on the Agent tab, checked at start, answered; and a custom Antigravity agent whose launcher needs the folder first is refused at start, offered the fix, tries it and keeps it.

## Acceptance

- **AC09 (Antigravity rows):** A start refused because the folder was not used or the review agent did not load offers the RFC's edit when the profile has not already made it; Try this fix changes one run only and Keep this fix saves it with the agent's identity. On Standard no edit is offered and the card says why.
- **AC10 (Antigravity rows):** Settings that did not load and `auto` mode offer no Fix; the launch report says which fact.
- **AC07 (Antigravity):** Test this agent runs one launch of a review's shape for an Antigravity agent under its record and BetterPullReview's own settings folder, states its cost before it runs, and reports the Restrictions check fact by fact beside the other checks; Find a command line that works tries the Antigravity edits.
- **AC18 (public path):** A question asked through the composed application to an Antigravity agent (the fixture) is checked at start and answered; a start the check refuses sends nothing.
