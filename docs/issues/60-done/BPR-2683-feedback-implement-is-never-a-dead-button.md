---
schema: "implement-rfc.card.v1"
id: "BPR-2683"
title: "Implement on Feedback is never a dead button, and Return in an answer keeps the place"
status: "Done"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2664"]
priority: "P0"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2683--BPR-2683--afb2cc745cdf.json","found_by":"the owner, 2026-12-18, on a real pull request's feedback on another computer","frontend_design":"frontend-design:frontend-design loaded before any word or pixel was changed","renders":"/Users/jaeger/bpr-2683-renders","attended":{"session":"632d740f7b9af64c7f6659b45dca663d","state":"/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2683-feedback-implement-v001","lifecycle":"checked, initialized, prepared, three questions ready; not served; no verdict yet","frozen_root":"/Users/jaeger/bpr-2683-feedback-implement-v001.u7ldie1v","frozen_commit":"36b1312437b1"}}
acceptance: [{"criterion": "AC1: the core decides whether Implement may be pressed, what a press does, and when it may not, the reason, the items in the way and the one action that mends it; a pending refresh holds no feedback fix", "outcome": "pass", "revision": "36b131243", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_implement|core_local_draft_change_run|local_draft_change_run)$'", "detail": "Passes. Every item decided: enabled, four to fix and eight replies. All Reply only by hand: enabled, and not held by what holds a fix run. Nothing decided: undecided, naming the items, with Go to the first. Behind its pull request: the recovery's words with Fetch and Update. fix_feedback with RefreshPending is not blocked; fix_note and fix_finding still are."}}, {"criterion": "AC2: with all eight items answered and decided Fix or Reply only, and the draft's capture behind its worktree, Implement can be pressed and runs one fix run and then the replies", "outcome": "pass", "revision": "36b131243", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_feedback_implement_desktop_public_path$'", "detail": "Passes, through the real window and the real local-draft composition on a real worktree with the fixture agent: the fix run is briefed with four items and the author's answer, eight replies are drafted and kept. With the old gate put back in core::decide_change_run the same course fails at this step: \"Implement cannot start its fix run yet. Refresh first: the worktree holds changes this candidate does not.\" Run once hostile: --jitter-seed 2683 --time-scale 3 --contend 2 --font-stretch 125, 1 passed."}}, {"criterion": "AC3: whenever Implement is shown and cannot be pressed, a visible line over its row says why and what to do, names the blocking items and offers a way to them", "outcome": "pass", "revision": "36b131243", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_feedback_implement_'", "detail": "Passes (the course and its three looks). Nothing decided: the line reads \"Nothing to implement yet: 8 items have no disposition. Choose Fix, Reply only or another answer on each, in its top right corner. Undecided: @reviewer on src/parser.cpp:3; @reviewer on src/parser.cpp:1; @reviewer on src/parser.cpp:6 and 5 more.\", Go to the first scrolls to the first of them from the list's far end and puts the keyboard on its disposition, and one item decided removes the line. No agent chosen: \"Implement cannot start its fix run yet. Choose an agent that can change files with the agent picker.\", with no action. The tooltip says the same words."}}, {"criterion": "AC4: Return in an answer's field keeps the answer, the report's scroll position and the keyboard; Shift+Return does the same; an answer being typed survives a presentation made by something else and is not committed by it", "outcome": "pass", "revision": "36b131243", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_feedback_implement_desktop_public_path$'", "detail": "Passes. For each of the three yellow boxes, with real key events: the scroll bar's value and the box's place in the viewport are the same after Return, the keyboard is in the same item's box after its words, and the answer is in the draft. Before the fix the probe read 103 then 918 of 1040 with the keyboard on another widget. A proposal accepted above while an answer is being typed: the rebuilt box has the words, the selection and the keyboard, the item stays where it stood, and the draft's answer is unchanged until Return."}}, {"criterion": "AC5: the existing feedback courses, the drawer fit courses and the gates still pass", "outcome": "pass", "revision": "ca3691b15, with the course's rows again at 36b131243", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_local_draft_change_run|core_feedback_(implement|fix|workflow|report|fix_product|evaluation|replies|items|result|response)|core_address_feedback|local_draft_change_run|qt_drawer_surfaces_fit_scale_(100|125|200)|application_feedback_(evaluation|fix|result|implement|response)_desktop_public_path|application_feedback_implement_look_.*|application_composed_drawer_fit_scale_(100|200)|test_waits_contract|architecture_boundaries|architecture_boundary_contract|test_network_isolation_manifest|freeze_attended_build_contract|application_review_round_trip_composition_contract|application_address_feedback_public_path)$'", "detail": "31 of 33 pass. freeze_attended_build_contract failed once in that run inside an existing sample's stop (the iterated proposal) and passed when run again alone and directly. test_network_isolation_manifest fails for rows that are not this card's: application_review_tour_publication_moved and _fixed have no pin on main, and gh_cli_git_smart_transport was not built in this partial tree; it names none of this card's four rows. The composition contract passes with its digests untouched. clang-format 22 (coding-format-check, 2853 files) and the documentation gate pass."}}]
---

# BPR-2683: Implement on Feedback is never a dead button, and Return in an answer keeps the place

The owner, 2026-12-18:

> I spent the time to go through every answer on a real PR feedback. There
> were eight points by the reviewer. I addressed all of them even the ones
> that had the yellow box that says it needs my answer. Which by the way when
> I hit enter in that box it scrolled me back to the top which was annoying.
> But all eight are either fix or reply only And the implement button is
> disabled, not clickable. So I'm stuck. As far as I can tell, there's nothing
> I can do to actually address this feedback

Two defects on the Feedback report (Author, the proposal stage).

## Root cause

### Implement stayed disabled

Nothing about the eight items held it. The window worked Implement's enabled
state out itself (`present_feedback_stage`), from three things: a fix run is
offered, the host says a fix run can start, and nothing is with the agent.
The items only had to leave something to accept or fix, which eight items
decided Fix or Reply only do. So the gate that held was the host's:
`core::decide_change_run(fix_feedback, facts)`, presented through
`local_draft_desktop::present_change_state` and
`workbench_window::present_feedback_fix`, with its reason in the button's
tooltip and nowhere else.

The block that fits the owner's state is `change_run_block::refresh_pending`
(RFC-BPR-0115: a change run starts only when no refresh is pending).
`facts.RefreshPending` is the draft's `RefreshOffered`: the capture is behind
the worktree. The owner reported that state the same day ([[BPR-2674]]: a pull
request's capture did not follow its worktree before that card, and every
release up to `v0.6.0-build.181` is before it).
The report offers no Refresh, and a feedback fix does not read the capture:
it is briefed from the reviewers' words and its run records the worktree as
it is when it starts. So the block protected nothing and left nothing to do.

This is established by reading the code and by the composed course below,
which fails on exactly that state with the old gate: "Implement cannot start
its fix run yet. Refresh first: the worktree holds changes this candidate
does not." It is not observed on the owner's other computer, whose pull
request and transcripts were not read. If another host block held there (no
agent that can change files, another branch checked out, unsaved edits, the
branch behind its pull request), the owner now reads it beside the button
with what to do.

Two more dead ends were found on the way and are closed with it:

- With every item decided by hand and none of them Fix, nothing was left to
  accept or fix, so Implement was disabled, although a press drafts the
  replies and no other control drafts them at the proposal.
- What holds a fix run disabled Implement even when nothing was to fix.

### Return in the yellow box scrolled the report

Keeping an answer rebuilds every card of the report
(`build_feedback_items`). The field that had the keyboard was hidden and
deleted with its card, Qt handed the keyboard to the next control in the
window, and the scroll area scrolled to show that control. The probe before
the fix: Return in the first answer's field moved the list from 103 to 918 of
1040 and left the keyboard on another widget.

## What changed

`frontend-design:frontend-design` was loaded first.

- **The core decides Implement.** `core::decide_feedback_implement`
  (`src/core/include/bpr/core/feedback_implement.hpp`) returns whether a
  press may be made, what it would accept, fix and reply to, and when it may
  not: the reason in plain words, the items in the way and the one action
  that mends it. `core::feedback_implement_press_words` says what a press
  does. The window shows these (`present_feedback_implement`) and decides
  nothing; `implement_feedback` acts only on the same decision.
- **A pending refresh holds no feedback fix.** `core::decide_change_run` no
  longer returns `refresh_pending` for `fix_feedback`. Every other kind of
  change run still waits for the refresh.
- **Nothing to fix is not nothing to do.** With no item to fix, Implement
  drafts the replies and is not held by what holds a fix run.
- **A line over Implement's row whenever it cannot be pressed.**
  `workbenchFeedbackImplementWhy`, in the attention amber an item wears while
  it waits for the author, with one action (`workbenchFeedbackImplementGo`):

| Held by | The line | Its action |
|---|---|---|
| Nothing decided | Nothing to implement yet: 8 items have no disposition. Choose Fix, Reply only or another answer on each, in its top right corner. Undecided: @reviewer on src/parser.cpp:3; @reviewer on src/parser.cpp:1; @reviewer on src/parser.cpp:6 and 5 more. | **Go to the first**: scrolls to it, keyboard on its disposition |
| Every item decided and replied to | Nothing is left to implement: every item is decided and has its reply. | none |
| The agent is busy | Implement is available once the agent finishes what it is doing in this draft. | none |
| The branch is behind its pull request | Implement cannot start its fix run yet. (the recovery's words) | **Fetch and Update**, where it can run |
| The host cannot start a fix run | Implement cannot start its fix run yet. (the host's words, for example "Choose an agent that can change files with the agent picker.") | none |
| No agent for replies, nothing to fix | Nothing is to fix, so Implement drafts the replies, and no agent is set up for that. Choose an agent in the status bar. | none |

- **Return in an answer's field.** The field stays one line, as Iterate…'s
  is: Return keeps the answer, and so does Shift+Return, since one line has
  no line to break. Its placeholder and tooltip say so. Under a kept answer a
  quiet line says "Answer kept. The agent reads it when it fixes this item or
  drafts its reply.", and while the item has no disposition, "Answer kept.
  This item still has no disposition: choose one in its top right corner, and
  Implement acts on it."
- **The rebuild carries what I hold (RFC-BPR-0136).** The card I am in stays
  where it stood on the page (`detail::kept_scroll_place`, a card's place
  rather than the scroll bar's number, put back as the rebuilt cards are laid
  out and let go when anything else scrolls the list); the keyboard returns
  to the same control of the same item; an answer being typed keeps its
  words, cursor and selection and is not committed by the rebuild. The
  keyboard is taken from a card's control before the card is hidden, so Qt
  hands it to nothing.
- **Freeze tool.** `scripts/freeze_attended_build.py freeze
  --also-feedback-implement` builds the course and writes
  `launch-implement-answer.py`, `-answered.py` and `-undecided.py`.

## Files

- `src/core/include/bpr/core/feedback_implement.hpp`,
  `src/core/src/feedback_implement.cpp`, `src/core/CMakeLists.txt`: the
  decision and its words.
- `src/core/src/local_draft_change_run.cpp`,
  `src/core/include/bpr/core/local_draft_change_run.hpp`: the refresh rule.
- `src/adapters/qt/src/workbench_window_address_feedback.cpp`,
  `src/adapters/qt/include/bpr/qt/workbench_window.hpp`,
  `src/adapters/qt/src/kept_scroll_place.hpp`: the line, the answer's field
  and the rebuild.
- `tests/core/feedback_implement_tests.cpp`,
  `tests/core/local_draft_change_run_tests.cpp`,
  `tests/end_to_end/feedback_implement_desktop_public_path.cpp`, their CMake
  rows and `scripts/verify_test_network_isolation.py`.
- `scripts/freeze_attended_build.py`,
  `tests/scripts/freeze_attended_build_tests.py`.
- RFC-BPR-0145 (owner correction), RFC-BPR-0115 (the refresh rule),
  `docs/architecture/product-contract.md`, `src/adapters/qt/AGENTS.md`.

No `src/app` source changed, so the composition digest is not resealed.

## Verification

Built with the dev preset through the jobserver on macOS, after merging main
(`ca3691b15`), with the course's rows run again at `36b131243`:

- The focused rows named in AC5: 31 of 33 pass. The two that do not are
  described there; neither is caused by this card.
- Failing first. Return in the yellow box was probed before any fix (103 to
  918 of 1040, the keyboard elsewhere). The course's Implement step fails
  with the old refresh gate put back and passes with it lifted.
- Hostile: `python3 scripts/run_test_suite.py --preset dev --tests-regex
  '^application_feedback_implement_desktop_public_path$' --jitter-seed 2683
  --time-scale 3 --contend 2 --font-stretch 125`, 1 passed.
- `cmake --build --preset dev --target coding-format-check`: passes with
  clang-format 22.1.8.
- `python3 scripts/verify_documentation.py --root .` and
  `python3 tests/scripts/verify_documentation_tests.py`: pass.
- Both boundary gates: 0 violations.

## Attended look

- Session `632d740f7b9af64c7f6659b45dca663d`, a new short session in
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2683-feedback-implement-v001`
  (manifest version 3, built by `/Users/jaeger/bpr-2683-renders/build_manifest.py`).
  Three Accept/Reject questions, one criterion each:
  `implement-1-enabled` (Implement can be pressed once every item is answered
  and decided), `implement-2-reason` (a disabled Implement says why and takes
  you to the items) and `implement-3-return` (Return in an answer's box keeps
  your place). Each note carries the session line. Checked, initialized,
  prepared; all three marked ready with their launcher's own `--check` as
  evidence. Not served; no verdict yet.
- Frozen root `/Users/jaeger/bpr-2683-feedback-implement-v001.u7ldie1v`,
  frozen from `36b1312437b1` by `scripts/freeze_attended_build.py freeze
  --name bpr-2683-feedback-implement-v001 --fixture bot-threads-v1
  --open-file src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --also-feedback-implement`. Tests on, the Fixture agent, no real agent
  program started. The launchers are `launch-implement-answered.py`,
  `launch-implement-undecided.py` and `launch-implement-answer.py` in the
  root. Remove the root with `scripts/freeze_attended_build.py remove` once
  the look is taken.
- A launcher's `--check` reaches its state with the course's window not the
  active one, as it may be on a desktop. No launcher was opened on the
  owner's desktop.
- The Now pictures are the course's own off-screen renders, kept in
  `/Users/jaeger/bpr-2683-renders/now`.

## Not verified

- The owner's judgement: the three questions above.
- The owner's own pull request. The root cause is read from the code and
  reproduced in the course, not observed on the other computer.
- The looks opened as real windows. Their checks run off-screen.
- Windows and Linux: nothing was built or run there. The four new rows are
  registered `unmeasured (registered on macOS)`.
- clang-tidy was not run on the changed sources.

## Left as it was

- Iterate…, Fix accepted items and Draft replies still say why they are
  unavailable in a tooltip only.
- A note fix, a finding fix and Ask for a change still wait for a pending
  refresh.
- What the host says of a fix run reaches the report when the draft or a
  change run is presented, not on every change to the worktree's status, so
  the line can be one presentation behind.

## Owner verdict

Attended session `632d740f7b9af64c7f6659b45dca663d` (state `~/.mask/attended-review/owner-review-20261218-bpr2683-feedback-implement-v001`), handed back 2026-12-18. All three questions were accepted: `implement-1-enabled`, `implement-2-reason` and `implement-3-return`. The host is stopped and the frozen root removed.

The owner added a note on `implement-3-return`: "May just be a frozen build quirk but cmd+q wasnt closing the app anymore." Follow-up: BPR-2688.
