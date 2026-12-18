---
schema: "implement-rfc.card.v1"
id: "BPR-2689"
title: "A pull request opens as the setting says, never switched to Author by its load"
status: "In Progress"
rfcs: ["RFC-BPR-0112"]
depends_on: ["BPR-2196"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2689--BPR-2689--3638f400c1f2.json","found_by":"owner, 2026-12-18, in chat","related_cards":["BPR-2196","BPR-0661"]}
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

## Intended verification

`core_author_mode`, `qt_workbench_window` (the rewritten
`test_my_draft_pull_request_opens_as_the_setting_says`), the workbench
settings storage and agent-configuration courses, the local-draft public
paths, `test_waits_contract`, the format gate and the documentation gate.
