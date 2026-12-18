---
schema: "implement-rfc.card.v1"
id: "BPR-2686"
title: "Pick new lines from a stop's edit menu"
status: "Done"
rfcs: ["RFC-BPR-0106", "RFC-BPR-0133"]
depends_on: ["BPR-2679"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2686--BPR-2686--ead52eacbd0b.json","found_by":"owner, 2026-12-18, note on BPR-2679-pick-lines-ways-out","related_cards":["BPR-2679"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "8fde39091", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^qt_tour_stop_card_cleanup$|^qt_review_tour_stop_view$'", "detail": "All pass. A written stop that needs nothing (never moved) offers Pick new lines as the quiet link after Enhance, with the core's words and tooltip; More's menu lists Pick new lines first. Read, neither is offered."}}, {"criterion": "AC2", "outcome": "pass", "revision": "8fde39091", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_stop_acceptance_card$|^qt_tour_stop_card_cleanup$|^application_review_tour_composition_public_path$'", "detail": "All pass. No Use selected lines link exists; Link selected lines is not on the row and stays in More's menu (its hidden button still links lines in the composed course); Use selected lines keeps its Alt+Shift+U key while the stop is written."}}, {"criterion": "AC3", "outcome": "pass", "revision": "8fde39091", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$|^application_review_tour_publication_fixed$|^application_review_tour_publication_push$|^qt_tour_head_update_view$|^qt_tour_stop_acceptance_card$'", "detail": "All pass. In the composed window, on the stop the push left alone, written with new words, the row's Pick new lines brings its file in front under the band (\"It is at secondary.cpp:… now.\"); Cancel returns to the stop still written with its words; Cancel on the stop then puts back the words the edit began with. BPR-2679's moved-stop picking is unchanged."}}, {"criterion": "AC4", "outcome": "pass", "revision": "8fde39091", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_fix_up$|^core_review_tour_destination$|^core_tour_stop_acceptance$|^application_tour_agent_conversation$|^test_waits_contract$'", "detail": "All pass. The words are the core's (Pick new lines and its tooltip, no longer \"at the new head\"); the agent's guide and its available actions name Pick new lines and Use these lines, not the removed link."}}]
---

# BPR-2686: Pick new lines from a stop's edit menu

Owner note on BPR-2679 (`pick-lines-ways-out`, accepted): in Edit mode, a stop's "Use selected lines" / "Link selected lines" pair is "pretty useless". Put the Pick new lines action (BPR-2679's band) in the stop's edit menu for every stop, even one whose place is already good. Replace or fold away the useless pair. Screenshot: `/Users/jaeger/bpr-2686-input/edit-menu.png`.

## Cause

[[BPR-1936]] put "Use selected lines" on the written stop's row as a quiet
link, and the owner's look of 2026-11-11 put "Link selected lines" beside
it. Both act on a selection the author must already have made in the code,
behind the tour's tab, and say nothing about how. [[BPR-2679]]'s Pick new
lines, the mode that brings the stop's file in front and says what to do,
was offered only on a stop a push had changed or removed.

## Change

- **Qt.** The written stop's row is Enhance, **Pick new lines**, More. Pick
  new lines (`tourEditPickLines`, the core's words and tooltip) is offered on
  every stop being written, moved or not, and is first in More's menu
  (`tourStopMorePickLines`); in a narrow card the row's link waits behind
  More. It goes through `choose_stop`; from the stop already written it does
  not reopen it, so what is being written stays. **Link selected lines** is
  More's alone (`tourAddRelated` is the hidden button its item presses).
  **Use selected lines** has no link; its action and Alt+Shift+U key
  (`tourRetarget`) stay while the stop is written.
- **Cancel after a pick.** Leaving the tab for the code reset what Cancel
  puts back to the words on screen when the tab came back. The editor keeps
  the edit's origin across that trip (`OriginWhenLeft`), so Cancel on the
  stop still puts back the words the edit began with.
- **Core.** `tour_stop_choice_detail(pick_lines)` no longer says "at the new
  head": "Opens this stop's file and asks for its new lines there. The stop
  keeps its words; Cancel leaves it as it is." The destination status offers
  "Use these lines" (the band's and the code menu's name) where it offered
  "Use selected lines".
- **Host.** The tour guide's bootstrap tells the agent the path is: edit the
  stop, Pick new lines, select the lines, Use these lines.
- Documents: `docs/development/review-tours.md`,
  `docs/architecture/review-tours.md`, `src/adapters/qt/AGENTS.md`.

## Acceptance

- **AC1.** A stop being written offers Pick new lines on its row and first in
  its edit menu (More), on every stop, including one whose place is good.
- **AC2.** The Use selected lines / Link selected lines pair is gone from the
  row: Link selected lines is in More, Use selected lines only a key.
- **AC3.** Pick new lines from a written stop shows the picking band, which
  says where the stop is; Cancel returns to the stop still written, with its
  words, and the stop's own Cancel still restores the edit's origin.
- **AC4.** The words are the core's, and the agent is not told to press a
  link that no longer exists.

## Done

Built at `8fde39091` on a lane fast-forwarded to `main` (`a194a6ecb`). The
`frontend-design` skill was loaded before the Qt work. Verified on macOS in
the dev preset (through the jobserver, targeted builds):

- Passed: `qt_tour_stop_acceptance_card`, `qt_tour_stop_card_cleanup`,
  `qt_review_tour_stop_view`, `qt_tour_head_update_view`,
  `application_review_tour_publication_push`, `_moved`, `_fixed`,
  `application_review_tour_composition_public_path`, `core_tour_fix_up`,
  `core_review_tour_destination`, `core_tour_stop_acceptance`,
  `application_tour_agent_conversation`, `test_waits_contract`.
- `coding-format-check` over the tree (clang-format 22.1.8) and the
  documentation gate.

Not verified, and known:

- Windows and Linux; the whole suite; `tests/adapters_qt/workbench_window_tests.cpp` (its one change
  is a comment).
- Typing in a written stop already saves to the private draft, and the
  stop's Cancel puts back its title and explanation but not its preparation
  state; that is as before this card.
- The owner's look, prepared and not served.

## Attended look

One question, Accept or Reject, in a session of its own.

| Question | Kind | Asks |
|---|---|---|
| `BPR-2686-pick-lines-edit-menu` | build | Is Pick new lines in a stop's edit menu what you wanted? |

- Attended session `1d372b28e8fc3fc3be89064a8418e9c9`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2686-pick-lines-menu-v001`,
  against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  (legacy mode, the project's default). Checked (no violation, no waiver),
  initialized, prepared and marked ready on 2026-12-18. Not served; no
  verdict asked for or given.
- Frozen root `/Users/jaeger/bpr-2686-pick-lines-menu-v001.em38mov6`, frozen
  from `8fde39091972` (this lane's HEAD at the freeze) by
  `scripts/freeze_attended_build.py freeze` on `tour-moved-v1` with
  `--attended-tour-moved-look`; it opens with
  `python3 /Users/jaeger/bpr-2686-pick-lines-menu-v001.em38mov6/launch.py`, on
  the tour's tab after the push. Its `--check` reached
  `ATTENDED_TOUR_MOVED_SHOWN` with the Fixture agent and started no real
  agent. The question's still is `qt_tour_stop_acceptance_card --render` at
  the same commit; its reference is the owner's screenshot.

## Owner verdict

Attended session `1d372b28e8fc3fc3be89064a8418e9c9` (state `~/.mask/attended-review/owner-review-20261218-bpr2686-pick-lines-menu-v001`), handed back 2026-12-18. Host stopped; frozen root removed.

- `BPR-2686-pick-lines-edit-menu`: rejected. "I would just put it in the ... menu alone i dont think the text needs to draw there. I also think we can probably collapse this to 1 row of controls at that point and gain some screen space back. I also dont know how to use or what these link options would even do anymore so they should probably just be removed." The attached screenshot shows the More menu's "Link selected lines" and "Unlink the chosen linked code". Follow-up: BPR-2687.
