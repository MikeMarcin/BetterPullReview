---
schema: "implement-rfc.card.v1"
id: "BPR-2486"
title: "Sharing launch profiles: Profile Settings version 5, profiles on their own, the import preview"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2481", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "remedies-and-sharing", "origin": "RFC-BPR-0134 proposed card DRAFT-0008, filed 2026-12-02", "stage": "3", "criteria": ["AC06", "AC11"]}
acceptance: [{"criterion":"AC06","outcome":"pass","revision":"fef2ca5f5","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(core_agent_configuration|core_launch_profile|qt_agent_configuration_dialogs|sqlite_agent_configuration_storage)$'","detail":"An imported profile's own arguments meet the same checks as the application's: decode_launch runs inspect_launch_profile, so an argument that would allow a web tool is refused (widens_web_search) and a {workspace} not at an argument's end is refused (placeholder), each naming the rule; application::check_imported_launches then renders every agent's profile and every profile on its own for each kind of run and Web search value through inspect_entry_launches, and apply renders each entry whose launch changed with its own fixed arguments before anything is written (launch_breaks_checks). {workspace} and {scratch} stay placeholders in the file and the stored profile and are bound only by the agent adapter to folders the host made (BPR-2481/2482 evidence, unchanged: agent_launch_tests, launch_quirk_courses)."}},{"criterion":"AC11","outcome":"pass","revision":"fef2ca5f5","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(core_agent_configuration|core_prompt_pack|core_workflow|sqlite_agent_configuration_storage|sqlite_prompt_pack_storage|qt_agent_configuration_dialogs)$'","detail":"sqlite_agent_configuration_storage: a custom Claude agent whose launch profile writes folders apart, rules joined by commas and an own argument after print is exported from one profile's stores, written, read and imported into another's with its tick; stored and read back it has the same launch and preview_entry_launch gives the sender's arguments for question, review, writing and drafting runs. core_agent_configuration: version 5 writes launch beside instructions and skills; a version 4 file reads as before (no launch; a launch or launch_profiles in one is malformed; version 6 is refused as newer); an unknown form, part, member, a higher schema or a later Standard revision refuses the agent or profile whole as newer_launch_profile, and a rule it breaks as refused_launch_profile with the rule; the eighth section round-trips and applies to an agent of its protocol only, bringing order, spelling, delivery and own arguments while fixed arguments, capabilities and identity stay. qt_agent_configuration_dialogs: Export lists each differing agent's profile on its own, unticked; the import preview lists the profile's changes in words with the own arguments in full and an unticked hardening tick (AC05), and a profile on its own offers Apply to an agent of its kind."}}]
---

# BPR-2486: Sharing launch profiles: Profile Settings version 5, profiles on their own, the import preview

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0008, stage 3); milestone `remedies-and-sharing` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

An agent item's `launch`, the launch profiles section, file version 5 (a version 4 file reads as before; an older application refuses version 5 as newer), validation of an imported profile against the catalogue for every run kind and Web search value, the hardening tick, and the import preview in words.

## Acceptance

- **AC06:** A profile's own arguments are covered by the same checks as the application's; `{workspace}` and `{scratch}` are replaced only by folders the host made for that launch.
- **AC11:** A profile exported from one profile and imported into another renders the same arguments; a version 4 Profile Settings file imports as before; a profile naming something the catalogue lacks is refused whole with the reason.
