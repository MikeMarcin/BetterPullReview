---
schema: "implement-rfc.card.v1"
id: "BPR-2687"
title: "A stop's edit controls fit on one row, with Pick new lines in More and no link options"
status: "Done"
rfcs: []
depends_on: ["BPR-2686"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2687--BPR-2687--c76ad2a19106.json","kind":"defect","found_by":"owner, 2026-12-18, verdict on BPR-2686-pick-lines-edit-menu","related_cards":["BPR-2686"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "c867fd023", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^qt_tour_stop_card_cleanup$|^qt_review_tour_stop_view$'", "detail": "All pass. Written, the trash, Cancel, Accept, Enhance and More share one row (centres within 2 px), More after Accept and below the explanation; read, Enhance and More are not offered."}}, {"criterion": "AC2", "outcome": "pass", "revision": "c867fd023", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^application_review_tour_publication_moved$|^application_review_tour_publication_fixed$|^application_review_tour_publication_push$'", "detail": "All pass. More's menu is exactly [Pick new lines] and no button on the written stop draws those words; in the composed window More's Pick new lines brings the file in front under the band and Cancel returns to the stop still written."}}, {"criterion": "AC3", "outcome": "pass", "revision": "c867fd023", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^application_review_tour_composition_public_path$|^qt_keyboard_shortcuts_scale_100$|^command_correctness_registry_contract$|^qualification_case_inventory_contract$'; better_pull_review_qt_workbench_window_tests --dif-workshop-placement; --thread-moves", "detail": "All pass. tourEditPickLines, tourAddRelated, tourRemoveRelated, tourRelatedSources and tourRetarget are gone; no window action holds Alt+Shift+U and the key retargets nothing, written or read; the code menu's Use these lines still retargets once."}}, {"criterion": "AC4", "outcome": "pass", "revision": "c867fd023", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_fix_up$|^core_review_tour_destination$|^core_tour_stop_acceptance$|^application_tour_agent_conversation$|^test_waits_contract$'", "detail": "All pass. The model, merge, outline import, persistence and agent context keep Related unchanged; the agent's guide names Pick new lines and Use these lines and nothing removed."}}]
---

# BPR-2687: A stop's edit controls fit on one row, with Pick new lines in More and no link options

Owner verdict on BPR-2686 (rejected):
- Put Pick new lines in the More (…) menu only, not as text on the row.
- Collapse the stop's edit controls into a single row to win back screen space.
- Remove "Link selected lines" and "Unlink the chosen linked code": the owner does not know what they do. Remove the linked-code feature's UI, and decide with evidence whether its model, agent guide and shortcuts go too (Alt+Shift+U "Use selected lines" included).

Screenshots: `/Users/jaeger/bpr-2686-input/rejected.png` and `/Users/jaeger/bpr-2686-input/edit-menu.png`.

## Change

- **Qt.** A written stop's controls are one row: the trash, Cancel and
  Accept, as before, with Enhance and More (`tourStopActions`) at its end,
  under the explanation's right edge. The row of tools under the explanation
  is gone, so the card is one row shorter. More's menu holds **Pick new
  lines** alone (`tourStopMorePickLines`, through `choose_stop`); no Pick
  new lines words are drawn on the row. `stop_action_row` and the quiet-link
  `step_change`, which only that row used, are removed.
- **Linked code removed from the window.** Link selected lines
  (`tourAddRelated`), Unlink (`tourRemoveRelated`), the Linked code list
  (`tourRelatedSources`), the local preview's "Related:" lines (GitHub never
  received them), and `tour_editor_action::add_related` /
  `navigate_related` with the host's handling.
- **Use selected lines and Alt+Shift+U removed.** The `tourRetarget`
  action and `shortcut_command::tour_retarget` are gone.
  `tour_editor_action::retarget_stop` stays: it is Use these lines, pressed
  by the picking band and the code menu's "Use these lines for stop N".
- Documents: `docs/development/review-tours.md`,
  `docs/architecture/review-tours.md`, `src/adapters/qt/AGENTS.md`.
- Tests: the acceptance card checks the one row, the menu and the removed
  parts; `test_tour_retarget_key_reaches_only_the_outline` becomes
  `test_tour_stop_takes_new_lines_only_from_the_code` (the key does
  nothing; the code menu still retargets once); `tests/workbench_case_inventory.json`
  renamed and its source digest resealed. The native agent qualification
  now looks for "Use these lines", the guide's name since BPR-2686.

## What stays, and why

The card asked to decide with evidence whether the model, agent guide and
shortcut go too.

- **Shortcut: removed.** Alt+Shift+U pointed the written stop at whatever
  was selected behind the tour's tab, with nothing on screen saying so: the
  same gesture the owner called "pretty useless" on the row. Pick new lines'
  band and the code menu both say what they do, and neither used the key.
- **Model `tour_stop::Related`: kept.** `merge_next` keeps the merged stop's
  lines there so a split is an exact inverse (`review_tour.cpp`); an agent's
  outline names related places (`tour-outline.md`, `review_tour_host.cpp`);
  the SQLite codec persists them in saved drafts. Removing it would change
  merge and the saved format for no visible gain.
- **Agent guide and context: kept.** The guide (`tour_agent_guide`) never
  named the link actions; since BPR-2686 it names Pick new lines and Use
  these lines. The context's read-only `related` ranges help the agent
  write a stop's explanation.

## Acceptance

- **AC1.** A written stop's controls are one row: trash, Cancel, Accept,
  Enhance, More.
- **AC2.** Pick new lines is in More's menu alone, not drawn on the row,
  and still starts the picking band.
- **AC3.** Link selected lines, Unlink, the Linked code list and Use
  selected lines with Alt+Shift+U are gone.
- **AC4.** The model, merge and the agent's guide are unchanged.

## Done

Built at `c867fd023` on a lane fast-forwarded to `main` (`e13262a91`). The
`frontend-design` skill was loaded before the Qt work. Verified on macOS in
the dev preset through the jobserver:

- Passed: `qt_tour_stop_acceptance_card`, `qt_tour_stop_card_cleanup`,
  `qt_review_tour_stop_view`, `qt_tour_head_update_view`,
  `core_tour_fix_up`, `core_review_tour_destination`,
  `core_tour_stop_acceptance`, `application_tour_agent_conversation`,
  `test_waits_contract`, `application_review_tour_composition_public_path`,
  `application_review_tour_publication_push`, `_moved`, `_fixed`,
  `qt_keyboard_shortcuts_scale_100`, `command_correctness_registry_contract`,
  `qualification_case_inventory_contract`; the workbench binary's
  `--dif-workshop-placement` and `--thread-moves` selections.
- `coding-format-check` over the tree (clang-format 22.1.8) and the
  documentation gate.

Not verified, and known:

- Windows and Linux; the whole suite; the full `qt_workbench_window_*` rows
  (their two changed cases ran in the selections above); the native agent
  qualification (it needs an installed agent).
- The owner's look, prepared and not served.

## Attended look

Three questions, one per criterion, Accept or Reject, in a session of
their own.

| Question | Kind | Asks |
|---|---|---|
| `BPR-2687-one-row` | build | Are a written stop's controls right on one row? |
| `BPR-2687-pick-lines-in-more` | build | Is Pick new lines right in the More menu alone? |
| `BPR-2687-link-options-gone` | build | Are the link options gone as you wanted? |

- Attended session `0623f6f8a7e6e19f2d17af4c5290fdd0`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2687-stop-one-row-v001`,
  against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  (legacy mode). Checked (no violation, no waiver), initialized, prepared
  and all three marked ready on 2026-12-18 at cursor 9. Not served; no
  verdict asked for or given. The frozen root is protected by
  `BPR-2687-one-row`.
- Frozen root `/Users/jaeger/bpr-2687-stop-one-row-v001.zebyjquw`, frozen
  from `c867fd023aa7` (this lane's HEAD at the freeze) by
  `scripts/freeze_attended_build.py freeze` on `tour-moved-v1` with
  `--attended-tour-moved-look`; it opens with
  `python3 /Users/jaeger/bpr-2687-stop-one-row-v001.zebyjquw/launch.py`, on
  the tour's tab after the push. Its `--check` reached
  `ATTENDED_TOUR_MOVED_SHOWN` with the Fixture agent and started no real
  agent. The stills are `qt_tour_stop_acceptance_card --render` at
  `017c4bd8f` (it adds More's open menu to the stills; the editor's sources
  are those of `c867fd023`); the references are the owner's screenshots.

## Owner verdict

Attended session `0623f6f8a7e6e19f2d17af4c5290fdd0` (state `~/.mask/attended-review/owner-review-20261218-bpr2687-stop-one-row-v001`), handed back 2026-12-18. Host stopped; frozen root removed.

- `BPR-2687-one-row`: accepted, with a note: "now the trashcan belongs in that right group. And the enhance button should get sized to match the trash button, so all 3 match style." Follow-up: BPR-2690.
- `BPR-2687-pick-lines-in-more`: accepted.
- `BPR-2687-link-options-gone`: accepted.
