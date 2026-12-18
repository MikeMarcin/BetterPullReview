---
schema: "implement-rfc.card.v1"
id: "BPR-2683"
title: "Implement on Feedback is never a dead button, and Return in an answer keeps the place"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2664"]
priority: "P0"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2683--BPR-2683--afb2cc745cdf.json","found_by":"the owner, 2026-12-18, on a real pull request's feedback on another computer","frontend_design":"frontend-design:frontend-design loaded before any word or pixel was changed"}
acceptance: []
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
