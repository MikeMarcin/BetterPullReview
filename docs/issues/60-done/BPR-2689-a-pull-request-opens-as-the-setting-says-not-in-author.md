---
schema: "implement-rfc.card.v1"
id: "BPR-2689"
title: "A pull request opens as the setting says, never switched to Author by its load"
status: "Done"
rfcs: ["RFC-BPR-0112"]
depends_on: ["BPR-2196"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2689--BPR-2689--3638f400c1f2.json","found_by":"owner, 2026-12-18, in chat","related_cards":["BPR-2196","BPR-0661"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "431171a09", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_workbench_window_scale_(100|100_wide|200))$'", "detail": "All pass. core_author_mode: pull_request_opening_mode answers Overview and Review for my draft, my open pull request and anyone else's under those settings; a local draft (linked or not) still opens in Author. test_my_draft_pull_request_opens_as_the_setting_says: with the default setting my draft pull request stays on Overview with Author offered, a second read leaves it there, and Author is entered when chosen, with Ready for review as its handoff; another draft of mine opens on Overview too."}}, {"criterion": "AC2", "outcome": "pass", "revision": "431171a09", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_workbench_window_scale_100|qt_settings_window|qt_agent_configuration_dialogs|core_agent_configuration)$'", "detail": "All pass. With Author set, my draft pull request opens in Author and anyone else's on Overview. Settings > Review's row offers Overview, Review, Last used and Author (openModalityAuthor) in one group; the exported Review section names open_in author."}}, {"criterion": "AC3", "outcome": "pass", "revision": "431171a09", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(sqlite_workbench_settings_storage|sqlite_agent_configuration_storage|application_workbench_preferences_consumers|settings_inventory_comparison_contract)$'", "detail": "All pass. test_open_in_author_migrates_from_forty_six: a version-46 file (old CHECK 0..2) migrates to 47 keeping Review and its flow edit; Author stores and reopens. Every older-version fixture derived from today's file carries the real old open_modality bound (legacy_open_bound) and migrates as before."}}, {"criterion": "AC4", "outcome": "pass", "revision": "431171a09", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(local_draft|local_draft_window|application_local_draft_(author|publication|tour|workflow)?_?desktop_public_path|application_review_tour_composition_public_path|application_feedback_(evaluation|fix|implement|response|result)_desktop_public_path|application_update_from_target_desktop_public_path|application_author_source_desktop_public_path|application_draft_description_public_path|application_personal_discovery_public_path|application_composed_drawer_fit_scale_100|qt_drawer_surfaces_fit_scale_100|test_waits_contract)$' && cmake --build --preset dev --target coding-format-check && PYTHONPATH=.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "24 of 24 courses pass, local drafts still opening in Author. clang-format 22.1.8: Formatting check passed. clang-tidy passed on the seven changed production sources. DOCUMENTATION_OK."}}]
---

# BPR-2689: A pull request opens as the setting says, never switched to Author by its load

The owner, 2026-12-18:

> I think we should stop automatically switching to author mode when loading a
> PR where it's available. It's fairly disruptive when I'm trying to look at
> the overview

and then:

> In fact, there's already a setting for opening in review that doesn't
> include author and is set to overview. So it's probably a bug right now and
> author probably belongs there in the settings.

## Cause

[[BPR-2196]] made the viewer's own draft pull request open in Author: when a
read showed the pull request was the viewer's,
`workbench_window::set_pull_request_author_case` asked `core::opening_mode`,
which answered Author for `author_case::draft_pull_request`, and the window
entered Author over the Overview that Settings › Review ("A pull request opens
in", [[BPR-0661]]) had chosen. It also reopened a pull request in the mode it
was last left in, so Author once chosen came back on the next load.

## Change

- **Core.** `core::pull_request_opening_mode(case, setting)`: a pull request
  read from GitHub opens in the setting's mode; Author only when the setting
  is Author and Author is offered, Overview when it is set but not offered.
  `core::opening_mode` now speaks only for a local draft, which still opens in
  Author (linked or not) and reopens where it was left.
- **Setting.** `application::review_open_modality::author` (stored 3, after
  the older values); the core's `open_in` vocabulary gains `author`, so the
  agent-configuration file carries it; Settings › Review's "A pull request
  opens in" offers Overview, Review, Last used and **Author**
  (`openModalityAuthor`); the Agent configuration dialog says it. Last used
  still never records Author.
- **Storage.** Workbench settings schema 47 widens
  `CHECK(open_modality BETWEEN 0 AND 3)`; 46 and older files are rebuilt as
  every earlier version is, version 46's flow edits left in place, and an
  older file's stored table is still compared with the text its build wrote.
- **Qt.** `set_pull_request_author_case` enters Author only when the setting
  is Author, the first time a pull request is known to be the viewer's,
  unless a mode was chosen while it loaded; the per-pull-request "mode left
  in" no longer reopens a pull request in Author. ⌘4, the switcher, Open tour,
  the Feedback report and every local-draft entry are unchanged.
- **Docs.** The product contract (Discuss section's modes paragraph) and the
  workbench specification's Modalities paragraph say so.

## Acceptance criteria

- **AC1.** With the setting at its default (Overview), loading the viewer's
  own draft pull request, and reading it again, leaves the window on
  Overview with Author offered; Author is entered only when chosen.
- **AC2.** With the setting at Author, the viewer's own pull request opens in
  Author and anyone else's on Overview.
- **AC3.** The setting is stored and read back as Author; a schema 46 file
  migrates to 47 keeping its preferences and flow edits.
- **AC4.** A local draft still opens in Author; documentation and format
  gates pass.

## Verification

`core_author_mode`, `qt_workbench_window` (the rewritten
`test_my_draft_pull_request_opens_as_the_setting_says`), the workbench
settings storage and agent-configuration courses, the local-draft public
paths, `test_waits_contract`, the format gate and the documentation gate.
