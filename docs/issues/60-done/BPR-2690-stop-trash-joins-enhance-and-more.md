---
schema: "implement-rfc.card.v1"
id: "BPR-2690"
title: "A stop's trash joins Enhance and More on the right, all three alike"
status: "Done"
rfcs: []
depends_on: ["BPR-2687"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2690--BPR-2690--7f0548052e8c.json","kind":"defect","found_by":"owner, 2026-12-18, note on accepting BPR-2687-one-row","related_cards":["BPR-2687","BPR-2679"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "81c48b432", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^qt_tour_stop_card_cleanup$|^qt_review_tour_stop_view$'", "detail": "All pass. Written, Cancel and Accept, then Enhance, More and the trash left to right, at most 6 px apart, the trash's right edge at the explanation's; all on Accept's row."}}, {"criterion": "AC2", "outcome": "pass", "revision": "81c48b432", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$'; better_pull_review_qt_workbench_window_tests with BPR_WORKBENCH_ONLY_CASE=test_the_tour_is_a_route_expanding_to_its_page", "detail": "Both pass. Enhance (its nib alone), More and the trash are one size, the trash's 26-pixel square, drawn by one face (paint_stop_tool); Enhance with words is still a raised chip."}}, {"criterion": "AC3", "outcome": "pass", "revision": "81c48b432", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$|^qt_tour_stop_card_cleanup$'", "detail": "Both pass. At 1100 and 2560 pixels every card's trash and the open stop's, written or at rest, end their rows with right edges within 2 px: one column."}}, {"criterion": "AC4", "outcome": "pass", "revision": "81c48b432", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$|^qt_tour_stop_card_cleanup$|^application_review_tour_publication_moved$|^application_composed_drawer_fit_scale_100$'", "detail": "All pass. A click asks at the trash (the question's right edge on the trash's), Keep keeps, Remove removes, Shift-click removes at once, the trash is red while Shift is held on it, Undo restores."}}]
---

# BPR-2690: A stop's trash joins Enhance and More on the right, all three alike

Owner note on BPR-2687 (accepted): "now the trashcan belongs in that right group. And the enhance button should get sized to match the trash button, so all 3 match style. I think they have slightly different style right now."

- Move the stop's trash into the right-hand group with Enhance and More.
- Give the three buttons one size and style, matching the trash.
- Keep the trash in the same place on every stop. Keep BPR-2679's confirm, Shift-bypass red cue and Undo.

## Cause

BPR-2687 left the trash at the row's left, where BPR-2679 had put it as the
first of every stop's actions. The three icon controls were three kinds of
button: the trash drew its own face (`trash_icon_button`, 26 px, no frame);
More was a `quiet_tool_button`, at the style's size; Enhance, its nib alone,
was a `quiet_push_button` with no words, which falls back to the platform's
native push-button bezel.

## Change

- **One face.** `paint_stop_tool` draws the trash's look (glyph on no
  frame, a quiet rounded square under the pointer or while pressed, a focus
  ring), and `stop_tool_side` is its 26-pixel square. The trash, More
  (`stop_tool_button`) and Enhance (`stop_enhance_button`) all use it.
  Enhance is that square while it is its nib alone; where it says something
  in words (Generate comment on an empty stop, Stop drafting while it runs)
  it is the raised chip, as [[BPR-1776]] asked of worded actions. It keeps
  the agent accent ([[BPR-2000]]).
- **The right group.** `tourStopActions` holds Enhance, More and the trash,
  at the end of the row after Cancel and Accept. At rest Enhance and More
  give way and the trash keeps the row's right end.
- **One column.** Each card's foot trails its trash (`wrapping_row`'s last
  item), so the trashes of a tour still stand in one column, now at the
  right. The remove question hangs under a trash with its right edge on the
  trash's, toward the stop's words. The keyboard reaches the trash last.
- Kept: the confirm (`ask_remove_stop`, Keep under the keyboard), the
  Shift-click bypass with its red cue, and Undo.
- Documents: `src/adapters/qt/AGENTS.md`, `docs/architecture/review-tours.md`,
  `docs/development/review-tours.md`.
- Tests: the acceptance card checks the order, the group, the right edge
  and one size; the head-update view and card cleanup check the trash at the
  row's right end, the one column and the question's place; the route case
  of the workbench tests checks Enhance's square. The workbench case
  inventory's source digest is resealed; it was also stale on `main`, where
  [[BPR-2689]] renamed `test_my_draft_pull_request_opens_in_author` to
  `..._opens_as_the_setting_says` without it, failing
  `command_correctness_registry_contract`. The inventory now names that case
  as the source runs it (`78b016a25`).

## Acceptance

- **AC1.** The stop's trash is in the right-hand group with Enhance and More,
  last of the three.
- **AC2.** Enhance, More and the trash are one size and one style, the trash's.
- **AC3.** The trash is in the same place on every stop, written or at rest.
- **AC4.** BPR-2679's confirm, Shift-bypass red cue and Undo still hold.

## Done

Built at `81c48b432` with the inventory fix `78b016a25`, rebased on
`main` (`c75671594`; the checks ran on `5df212702`, and nothing
since touches these files). The
`frontend-design` skill was loaded before the Qt work. Verified on macOS in
the dev preset through the jobserver:

- Passed: `qt_tour_stop_acceptance_card`, `qt_tour_stop_card_cleanup`,
  `qt_review_tour_stop_view`, `qt_tour_head_update_view`,
  `qt_scoped_prose_editor`, `qt_review_tour_agent_help`,
  `qt_review_tour_agent_setup_call`, `qt_tour_side_chat`,
  `test_waits_contract`, `application_review_tour_composition_public_path`,
  `application_review_tour_publication_push`, `_moved`, `_fixed`,
  `application_composed_drawer_fit_scale_100`,
  `qualification_case_inventory_contract`,
  `command_correctness_registry_contract`; the workbench binary's
  `test_the_tour_is_a_route_expanding_to_its_page` alone.
- `coding-format-check` over the tree (clang-format 22.1.8) and the
  documentation gate.

Not verified, and known:

- `qt_review_tour_agent_failure` fails ("it sits under the helper's row")
  with or without this change, on `f3b551215` and on `5df212702`: since
  BPR-2687 the helper is on the foot's row, under the stop's failure notice,
  and the test still expects the notice below it. Left for its own card (no
  ID allocated here).
- Windows and Linux; the whole suite; the full `qt_workbench_window_*` rows.
- The owner's look, prepared and not served.

## Attended look

Two questions, one per criterion, Accept or Reject, in a session of their
own.

| Question | Kind | Asks |
|---|---|---|
| `BPR-2690-trash-right-group` | build | Is the trash right in the right group with Enhance and More? |
| `BPR-2690-three-alike` | build | Do Enhance, More and the trash now look alike? |

- Attended session `a218f4d4c2f7498b2b85f909e8775edd`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2690-stop-right-group-v001`,
  against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  (legacy mode). Checked (no violation, no waiver), initialized and both
  marked ready on 2026-12-18 at cursor 7. Not served; no verdict asked for
  or given. The frozen root is protected by `BPR-2690-trash-right-group`.
- Frozen root `/Users/jaeger/bpr-2690-stop-right-group-v001.mdu_137y`,
  frozen from `435dfdaeace7` (this lane's HEAD at the freeze, before its
  last rebase onto `main`; the editor's sources are those of `81c48b432`) by
  `scripts/freeze_attended_build.py freeze` on `tour-moved-v1` with
  `--attended-tour-moved-look`; it opens with
  `python3 /Users/jaeger/bpr-2690-stop-right-group-v001.mdu_137y/launch.py`,
  on the tour's tab after the push. Its `--check` reached
  `ATTENDED_TOUR_MOVED_SHOWN` with the Fixture agent and started no real
  agent. The stills are `qt_tour_stop_acceptance_card --render` and
  `qt_tour_head_update_view --render` from the same editor source; the
  reference is the owner's own screenshot of the trash from the BPR-2687
  verdict.

## Owner verdict

Attended session `a218f4d4c2f7498b2b85f909e8775edd` (state `~/.mask/attended-review/owner-review-20261218-bpr2690-stop-right-group-v001`), handed back 2026-12-18. Both candidates accepted: `trash-right-group`, `three-alike`. Host stopped; frozen root removed.
