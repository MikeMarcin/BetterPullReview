---
schema: "implement-rfc.card.v1"
id: "BPR-2679"
title: "Fix a moved tour by agent or by hand, with a safe trash"
status: "Done"
rfcs: ["RFC-BPR-0042", "RFC-BPR-0106", "RFC-BPR-0133"]
depends_on: ["BPR-2676"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json","found_by":"owner, 2026-12-18, verdicts on BPR-2676's attended look","related_cards":["BPR-2676","BPR-2680","BPR-2681"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$|^qt_tour_head_update_view$'", "detail": "Both pass. In the composed window Pick new lines brings the stop's file in front under a band that names the stop, where it was, what to do and what is selected; Cancel returns to the tour with the stop unchanged; Use these lines for stop 3 returns with the stop on the selected line at the new head, saved and accepted."}}, {"criterion": "AC2", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_fix_up$|^application_review_tour_publication_fixed$|^qt_tour_head_update_view$'", "detail": "All pass. The core lists the stops to ask about and words the action; the composed window sends the question to the Fixture agent as a whole-tour turn and shows its proposal on each stop's row (old place, proposed place, the code there, the explanation before and after) with the tour unchanged."}}, {"criterion": "AC3", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_fix_up$|^application_review_tour_publication_fixed$'", "detail": "Both pass. Accept on one row and Accept all are one restore each that one Undo takes back; Discard leaves a stop to its own choices; an accepted published stop is the author's selected lines at the new head, is accepted, and the update publishes it again there (one more review, the earlier comment saying where the stop continues)."}}, {"criterion": "AC4", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_tour_agent_conversation$|^fixture_agent_answers$|^architecture_boundaries$|^architecture_boundary_contract$|^architecture_boundary_entry_contract$|^core_tour_fix_up$'", "detail": "All pass. move_stops is read by the host's bounded decoder on a whole-tour answer only; the core refuses a place outside the pull request's head files or in a file not compared, each with its reason; the boundary gates hold with the decisions and words in src/core."}}, {"criterion": "AC5", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$|^qt_tour_stop_card_cleanup$'", "detail": "Both pass. On every stop, at rest and written, at 1100 and at 2560 pixels, the trash is the first control of the stop's actions and the trashes share one column."}}, {"criterion": "AC6", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$|^qt_tour_stop_card_cleanup$|^application_review_tour_publication_moved$|^application_composed_drawer_fit_scale_100$|^application_composed_drawer_fit_cocoa$'", "detail": "All pass. A click on a trash or on Drop stop opens the question at the control pressed with Keep stop active; Keep and Escape remove nothing; Remove stop removes; a Shift-click removes with no question; the trash is the danger red while Shift is held on it; Undo restores."}}, {"criterion": "AC7", "outcome": "pass", "revision": "8e3eba812", "evidence": {"kind": "command", "command": "python3 tests/end_to_end/tour_update_live_course.py app --work <scratch> --tool build/dev/tests/end_to_end/live_second_account_course", "detail": "Passes on MikeMarcin/BPR-Test pull request 268 (closed, branch deleted): the shipped composition published three stops as one review; after the push GitHub moved the first comment one line down and left the other two outdated; the tour's tab listed stops 2 and 3 with no file opened; Keep and Pick new lines under the band; Publish update published; GitHub then held the three earlier comments, two saying where their stop continues, and two new comments in one review on lines 6-7 and 8 at the pushed head. `rehearse` passed on pull request 264. The owner's own run is the attended look's live question."}}]
---

# BPR-2679: Fix a moved tour by agent or by hand, with a safe trash

## What is wrong

The owner's verdicts on [[BPR-2676]]'s look (attended session
`3534bfdb0eb6789c06de779d9e9b2d38`, 2026-12-18):

- `stop-choices`, rejected: Pick new lines "landed on a diff with no guidance
  on what to do"; and "there is no agentic way to fix up the tour, which is
  what I want most of the time."
- `stop-actions-together`, accepted with a note: the trash "should sit in a
  consistent place so deleting several stops needs no hunting."
- `trash-plain`, rejected: "Delete should ask for confirmation, with Shift
  bypassing it; otherwise a stop is too easy to delete by accident."
- `update-publishes`, rejected as untestable: "No idea. Don't think I can
  test through the fixture."

## Cause

- **Pick new lines.** The one sentence that said what to do ("Select this
  stop's new lines in the code, then choose Use these lines for stop 3") was
  on the stop's card in the tour's tab, and the press put the file's tab in
  front of it. Nothing on the code said a stop was waiting for lines, which
  stop, or how to finish or give up; the only way to use a selection was a
  context-menu entry.
- **No agent.** A moved stop could be kept, given lines by hand or dropped.
  The whole tour's chat could rewrite a stop's text but had no way to say
  where a stop belongs now, and nothing in the notice asked it.
- **The trash moved about.** [[BPR-2676]] put it last in the stop's group,
  after Accept on one stop, after Keep, Pick new lines and Drop stop on
  another, and after Save on a stop being written, so it stood at a different
  distance from the edge on each.
- **The trash removed at once.** [[BPR-2676]] took its question away for an
  Undo the notice named. One slip removed a stop.
- **The update could only be watched against a stand-in GitHub.** The frozen
  look served a fixture; whether GitHub itself does to a tour's comments what
  the fixture says it does was not something the owner could see.

## Change

**The core decides** (`bpr/core/tour_fix_up.hpp`, new):

- `plan_tour_fix_request` lists the changed and gone stops that are the
  author's to move and words the question to the agent and the action
  ("Fix 2 stops with Fixture agent").
- `propose_tour_fix` turns the agent's `move_stops` into a
  `tour_fix_proposal`: for each stop it can place, where it was, the place
  proposed, the explanation before and after; for each it cannot, why (no
  answer, lines not in the pull request's files, a file not compared with the
  new head). `prepare_tour_fix_accept` is one undoable `restore` for one stop
  or all of them.
- A stop takes a proposed place as the author's choice of lines (`Mapped`,
  `author_selected`), so a published stop is published again there by
  RFC-BPR-0042's Retarget. The lines are lines of a comparison the
  application made (`tour_fix_ground`); the core makes none up.
- `decide_tour_remove`, `plan_tour_remove_question` and `tour_remove_hint`
  decide whether a press on a trash asks and word the question and the
  tooltip. `plan_tour_line_pick` words the picking band and says whether Use
  can be pressed.
- `tour_ask_answer::Moves` (`proposed_stop_move`) carries the decoded moves.

**The host performs:**

- `tour_agent_conversation` tells the agent it may answer `move_stops` on a
  whole-tour turn and decodes them, bounded like every other part.
- `review_tour_host::compared_files` remembers the after side of each
  comparison it was shown, in memory, so a proposed place can be grounded.
- The window (`window_tours.cpp`) sends the fix as a turn of the whole tour's
  chat (`request_tour_fix`), builds the proposal when it ends, holds it for
  one head, and hands the tab what to show (`present_tour_fix`), with a
  permalink to each proposed place at the new head.

**Qt presents:**

- The moved notice leads with **Fix N stops with <agent>**; while it runs the
  button says so; an ended run with nothing to show says why. A proposal
  shows on each stop's row: old place → proposed place, the code there, the
  explanation Before and After, **Accept** and **Discard**; **Accept all N**
  stands with the notice's own actions. A stop the agent could not place
  says why and keeps its choices.
- `tour_line_pick_band` stands over the code while a stop's new lines are
  picked: "Picking new lines for stop 3 “…”", where it was, what to do, what
  is selected, **Use these lines for stop 3** and **Cancel**. Use returns to
  the tour with the stop on its lines, saved and accepted; Cancel returns
  with the stop as it was.
- The trash is the first of every stop's actions, written or at rest. A
  click, on it or on Drop stop, asks at the control pressed ("Remove stop 3
  “…”?", **Remove stop 3**, **Keep stop**; Keep is under the keyboard and
  Escape keeps). A Shift-click removes at once, and the trash is the danger
  red while Shift is held with the pointer or the keyboard on it. Undo still
  brings a removed stop back.

**Checked against GitHub itself:**
`tests/end_to_end/tour_update_live_course.py`, run by hand on
MikeMarcin/BPR-Test only. `rehearse` opens a pull request, publishes three
stand-in line comments as one review, pushes the fixture's change and checks
what GitHub did to each comment; `open`, `push`, `check` and `close` stand
around the owner publishing and updating a real tour from a `freeze --live`
build.

**The Fixture agent** answers the fix question with `move_stops` (the place
the comparison found for a changed stop, the line above for a gone one), so a
look spends no agent usage.

Documents: RFC-BPR-0106 (owner amendment "fixed by the agent or by hand",
with the rule that an explicit Accept on a proposal row is the author's own
acceptance), RFC-BPR-0133 (picking is a mode the window says it is in),
RFC-BPR-0042 (a stop the agent placed is published as one the author placed;
the live course), `docs/architecture/review-tours.md`,
`src/adapters/qt/AGENTS.md` and `tests/AGENTS.md`. No RFC's status changed.

## Acceptance

- **AC1.** Pick new lines says what mode the window is in, over the code:
  the stop, where it was, what to do, what is selected, how to confirm and
  how to cancel. Use puts the stop on the selected lines and returns to the
  tour with it accepted; Cancel returns with the stop unchanged.
- **AC2.** The moved notice offers one prominent action that asks the agent
  to place and rewrite the stops the push moved. The answer is a proposal:
  nothing in the tour changes until the author accepts.
- **AC3.** A proposal is accepted for one stop or for all at once, each as
  one edit one Undo takes back; it can be discarded per stop. An accepted
  stop is accepted, and a published one is published again at its new place
  by the update.
- **AC4.** The agent's work goes through the application host and its
  bounded decoder; the core makes every decision and word; Qt performs no
  effect. A place outside the pull request, or in a file not compared, is
  refused with its reason.
- **AC5.** The trash is the first of a stop's actions on every stop, so the
  trashes of a tour stand in one column.
- **AC6.** A click on a trash or on Drop stop asks before removing, Keep
  being the default; a Shift-click removes at once; the trash is red while
  Shift is held on it; Undo restores a removed stop.
- **AC7.** What GitHub does to a published tour's comments after a push, and
  what an update leaves there, can be checked on GitHub itself: the `gh` half
  runs unattended on BPR-Test, and the owner has a `freeze --live` build and
  a course to publish, push and update a tour for real.

## Done

Built at `4691114a3`, with the composed course's fix at `8e3eba812`, on a lane
merged with `main` (`a0b103849`). The `frontend-design` skill was loaded
before the Qt work. Verified on macOS in the dev preset:

- The whole dev tree builds. Of the 108 focused rows (tour, staged, agent
  conversation, Fixture agent, waits ratchet, composition contracts,
  architecture boundaries, composed drawer fit, keyboard shortcuts,
  accessibility, Author's source) 106 passed on the merged tree; the two that
  did not, `application_composed_drawer_fit_scale_100` and `_200`, pass at
  `8e3eba812` (the offscreen platform left the keyboard with the closed
  menu; `_cocoa` passed without the fix). The six `qt_workbench_window_scale_*`
  rows pass on the final tree.
- `application_composition_contract` (its Release build) passed. The sealed
  source digest in `application_review_round_trip_composition_contract.cmake`
  is resealed with a note; the other two digests are unchanged.
- The core alone: `cmake --preset core-only`, build, and its 22 tour rows.
- `coding-format-check` over the tree (clang-format 22.1.8) and clang-tidy
  over the eight changed or new product translation units report nothing.
- The documentation gate and `tests/scripts/verify_documentation_tests.py`.
- Under `--jitter-seed 2679` and `41`, `--time-scale 3 --contend 2`:
  `application_review_tour_publication_fixed` passes.
- On GitHub itself: `tour_update_live_course.py rehearse` (pull request 264)
  and `app` (pull request 268) pass on MikeMarcin/BPR-Test; every pull
  request the course opened (264 to 268) is closed and no
  `bpr-tour-update-*` branch is left.

Not verified, and known:

- Windows and Linux; the whole suite.
- **`application_review_tour_publication_moved` does not pass under seeded
  jitter.** It passes plainly and under `--time-scale 3` alone. With
  `BPR_TEST_JITTER_SEED` set (2679, 1 and 7 tried) it stops in BPR-2676's
  second road, "moved: the new tour previews", with "Stop 2 is still being
  compared with the new head". The `tour-moved-v1` fixture replays recorded
  reads strictly and refuses the reread of the pull request that follows an
  update ("Refresh failed. Showing the last accepted pull request.",
  recording failure 15); a probe at the end of the `fixed` course showed that
  refusal with and without jitter. Plainly the new stop is compared before
  the refusal matters; delayed, it is not. The reread is the publication's
  own and this card does not touch it. The fixture should serve that reread;
  that needs a card of its own. On real GitHub (pull request 268) the reread
  after the update answered and the tour read Published.
- A published stop the agent places in a file that no comparison at the new
  head covers is shown as not placed ("has not been compared with the new
  head yet") and left to Pick new lines. The comparisons the window has made
  are remembered in memory only: after a restart only the files the tour's
  own stops stand in ground a fix.
- A real agent's answer to the fix question was not run: looks use the
  Fixture agent, and the live course decides its stops by hand.
- The Fixture agent's place for a gone stop (the line above) can fall on
  another stop's lines.
- On a real repository the notice and the band print the file's whole path,
  twice on a moved stop's row; in a deep tree that line is long.
- The owner's look, prepared and not served.

## Attended look

Ten questions, one Accept or Reject each, in a session of their own.

| Question | Kind | Asks |
|---|---|---|
| `BPR-2679-pick-lines-band` | build | Does Pick new lines now say what to do? |
| `BPR-2679-pick-lines-ways-out` | build | Do Use these lines and Cancel end the picking as they say? |
| `BPR-2679-agent-fix-action` | build | Is one Fix button in the notice what you wanted? |
| `BPR-2679-agent-fix-proposal` | build | Can you judge each proposed fix from its row? |
| `BPR-2679-agent-fix-accept` | build | Do Accept, Discard and Accept all do what they say? |
| `BPR-2679-accept-counts-as-yours` | design | Should Accept on a proposed fix accept the stop for you? |
| `BPR-2679-trash-first` | design | Is the trash in the right place, first on every stop? |
| `BPR-2679-trash-asks` | build | Does the trash ask before it removes a stop? |
| `BPR-2679-trash-shift` | build | Does Shift skip the question, with the trash turning red? |
| `BPR-2679-live-update` | build | Does a real tour update publish on GitHub after a push? |

- Attended session `098db4a7e758065229a6b7489ecaa468`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2679-tour-fix-v001`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  with the default registry.
- Lifecycle: checked (no violation, no waiver), initialized, prepared and all
  ten candidates marked ready on 2026-12-18. Not served, and no verdict has
  been asked for or given.
- Frozen root `/Users/jaeger/bpr-2679-tour-fix-v001.52msxaz4`, frozen from
  `4bdcfba929cd` (this lane's HEAD at the freeze: the closed card merged with
  `main`) by `scripts/freeze_attended_build.py freeze`; it opens with
  `python3 /Users/jaeger/bpr-2679-tour-fix-v001.52msxaz4/launch.py`. A
  tests-on build on the `tour-moved-v1` fixture with the Fixture agent: on
  opening it writes and publishes a tour of three stops to the stand-in
  GitHub, the push arrives, and the tour's tab is left in front with Fix 2
  stops with Fixture agent in its notice. Nine questions use it.
- Evidence for those build questions: the launcher's own `--check` reached
  `ATTENDED_TOUR_MOVED_SHOWN` offscreen and started no real agent; the frozen
  build's `tour_head_update_view` and its
  `review_tour_publication_public_path moved` and `fixed` passed; and the
  frozen executable, run offscreen, kept one stop, answered the trash's
  question on the other and published (`BPR_ATTENDED_TOUR_UPDATE`,
  `ATTENDED_TOUR_UPDATE_PUBLISHED`), and took the agent's way to the end
  (`BPR_ATTENDED_TOUR_UPDATE=fix`, `ATTENDED_TOUR_FIX_PUBLISHED`). The stills
  are the frozen build's own: its courses' window captures and
  `tour_head_update_view --render`.
- Live root `/Users/jaeger/bpr-2679-tour-update-live-v001.euz7gw_b`, frozen
  from the same commit by `freeze --live` (tests off, its own profile home
  in the root); it opens with
  `python3 /Users/jaeger/bpr-2679-tour-update-live-v001.euz7gw_b/launch.py`.
  Its `--check` passed (self-test, and a start offscreen on the root's own
  home, emptied again). The live question uses it with the course in the
  root's own source and the work directory `/Users/jaeger/bpr-2679-live-course`.
- The live question's manual course is also a wizard, definition
  `bpr-2679-live-tour-update`, session
  `14c79c21-f0c5-4562-8174-0e4b94fedfd0`, state directory
  `/Users/jaeger/.mask/wizard/owner-wizard-20261218-bpr2679-live-tour-update-v001`:
  initialized, eleven steps, none answered, not served. Its stills in the
  question are from the unattended run on pull request 268.
- In the fixture build the status bar reads "Refresh failed. Showing the
  last accepted pull request." after an update is published: the fixture
  does not serve that reread (see Done). The live build is the place to
  judge what follows a real update.
- Remove both roots with `scripts/freeze_attended_build.py remove` once the
  look is taken.

## Owner verdict

Attended session `098db4a7e758065229a6b7489ecaa468` (state `~/.mask/attended-review/owner-review-20261218-bpr2679-tour-fix-v001`), handed back 2026-12-18. All ten candidates accepted, including accept-counts-as-yours, trash-first, trash-asks, trash-shift and live-update. The live wizard was not walked. Host and wizard stopped; both frozen roots removed.

- `pick-lines-ways-out`: accepted, with a note. In Edit mode, the stop's "Use selected lines" / "Link selected lines" pair is "pretty useless". Pick new lines should also be in the stop's edit menu, even when the stop is already good. Follow-up: BPR-2686.
