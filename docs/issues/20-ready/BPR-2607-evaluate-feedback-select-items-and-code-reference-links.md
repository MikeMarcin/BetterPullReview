---
schema: "implement-rfc.card.v1"
id: "BPR-2607"
title: "Evaluate feedback: select items on the Feedback page, and code references in the agent's reason and plan open the lines"
status: "Ready"
rfcs: []
depends_on: ["BPR-2108"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"follow-up","origin":"coordinator, 2026-12-10: a duplicate BPR-2108 implementation (local branch archive/bpr-2108-duplicate, Qt commit e281cb4a3) had two parts main's BPR-2108 lacks","related_cards":["BPR-2108","BPR-2571","BPR-2572"]}
acceptance: [{"criterion": "AC1. Each item on the Feedback page has a Select control; Evaluate feedback runs on the selected items when any are selected, and on the open items otherwise", "outcome": "pass", "revision": "f74032cbe", "evidence": {"kind": "command", "detail": "macOS dev tree, rebased on main 39cfb9d2b (with BPR-2571), 2026-12-10: application_feedback_evaluation_desktop_public_path passes. Its first Address feedback press, none selected, asks about all 4 open items. After every item gets something new (Feedback back at The feedback), each of 5 items has a Select box, none ticked; Space on thread:T3's card ticks its box and frames the card; ticking review:R2's box makes the press read 'Evaluate 2 selected' in the agent accent; the run says '2 items.' and quotes thread:T3 and review:R2 only, the evaluation asks about 2, and the selection is used up (no box ticked). qt_drawer_surfaces_fit_scale_{100,125,200} pass with the boxes on every card at every width."}}, {"criterion": "AC2. A path:line or path:line-line in the agent's reason or plan is a link that opens those lines of the candidate; Qt names a place in a list, not a URL", "outcome": "pass", "revision": "f74032cbe", "evidence": {"kind": "command", "detail": "core_feedback_evaluation: core::references_in finds a.txt:3 and a.txt:4-2 (end before start is its start), skips a file the candidate does not change, a URL's host:port, line 0, an overflowing line, a path with no extension, and stops at 8 per text. The public path finds the reason's and plan's links as <a href=\"0\">src/parser.cpp:\u2026</a> with no '://' and no external opening, and activating the plan's link opens src/parser.cpp on the latest candidate with lines N to N+1 selected; a reason with no reference stays plain text."}}, {"criterion": "AC3. The Evaluate feedback public-path course covers both; the documentation gate and architecture_boundaries pass", "outcome": "pass", "revision": "f74032cbe", "evidence": {"kind": "command", "detail": "application_feedback_evaluation_desktop_public_path (AC1, AC2 above); python3 scripts/verify_documentation.py --root . passes; ctest -R '^architecture_boundaries$' passes."}}, {"criterion": "AC4. A further turn that replays rather than resumes still carries the reviewers' quoted words, or the card records why not", "outcome": "pass", "revision": "f74032cbe", "evidence": {"kind": "command", "detail": "core_feedback_evaluation: compose_local_request on the feedback conversation with no session handle replays its two turns (no quoted data on them, by RFC-BPR-0123 AC02) and puts the new question's quoted data after the replay. See Resolution for Iterate."}}, {"criterion": "The owner accepts the Select box and the code-reference links on Feedback as they look", "outcome": "fail", "revision": "f74032cbe", "evidence": {"kind": "observation", "detail": "Owner rejected in attended review session 6f2afb4901df1d0f59fc957fc1b585a3 (2026-12-11): \"I don't like that at all. Put a deep worker on a better frontend design ... maybe more like the submit review window, the pull review report document, or the comments drawer.\" Redesign under way."}}]
---

# BPR-2607: Select items and code-reference links in Evaluate feedback

BPR-2108 landed on main from another lane. Its card asks for "open or
selected items" and for the agent's "reason with code refs as links". Main's
core accepts selected items, but its Feedback page offers no way to select
one, and code references in the agent's reason and plan are plain text.

A second implementation (local branch `archive/bpr-2108-duplicate`, Qt
commit `e281cb4a3`, `src/adapters/qt/src/workbench_window_address_feedback.cpp`)
had both. Port them onto main's implementation; do not merge that branch.

## Acceptance

- AC1. Each item on the Feedback page has a Select control; Evaluate
  feedback runs on the selected items when any are selected, and on the open
  items otherwise.
- AC2. A `path:line` or `path:line-line` in the agent's reason or plan is a
  link that opens those lines of the candidate; Qt names a place in a list,
  not a URL.
- AC3. The Evaluate feedback public-path course covers both; the documentation
  gate and `architecture_boundaries` pass.
- AC4. If a further turn replays rather than resumes the session, it still
  carries the reviewers' quoted words (noted on the duplicate's report), or
  the card records why not.

## Resolution (2026-12-10)

Ported, not merged. Where the duplicate found references with a
`QRegularExpression` in Qt, the core now decides: `core::references_in`
(`feedback_evaluation.hpp`) returns each `path:line` / `path:first-last` in
the agent's words that names a file the latest candidate changes and still
has, with its byte offset. Qt escapes the words and makes those spans links
whose target is their index in the label's own list; `linkActivated` opens the
lines through `local_draft_parts::reveal`, the same path as an item's "Show
lines". A reference to a file the candidate does not change stays plain text,
because nothing could open it.

Selection. While this was built, BPR-2571 (RFC-BPR-0145) landed a selection
of its own on main: a click on a card, or Space on it, selects it for
Iterate…, drawn as a heavier frame. There is one selection, not two. Each
card's title is led by a **Select** box (accessible name "Select <item>")
that is that selection's visible control, in step with the frame both ways.
When Address feedback starts Evaluate feedback and items are selected, the
press reads **Evaluate N selected** and passes the selection to
`core::brief_feedback_evaluation`, which already took one; as Iterate…
does, the press uses the selection up. With none selected it asks about
every open item. The boxes are there while an agent can be asked. Once any
item's evaluation is current Feedback is at The proposal, where Iterate…
(which already covers every item) is the press, so selecting for a first
evaluation matters at The feedback stage only.

Layout. The duplicate put a "Select" box in each card's marks row; at the
280 px drawer that row panned 62 px sideways (`qt_drawer_surfaces_fit`), so
the box leads the title, which wraps. The fit course now offers an agent in
its evaluated state, so the boxes and a long linked path are measured at
every width and scale.

The fixture agent's reasons now cite the conversation's own line
(`see src/parser.cpp:3`) and a Fix's plan a two-line range, so the course
and any look show links.

AC4: every further turn on the `feedback` conversation carries its own
quoted data: another Evaluate feedback its `brief_feedback_evaluation`
data, and Iterate… on the proposal (BPR-2571, `brief_feedback_iteration`)
that same data for every item plus the last proposal and earlier rounds.
`compose_local_request` puts a question's data after the replayed turns
whether or not the session resumes, so a replayed turn has the reviewers'
words (core test; the course's Iterate… rounds find the quoted data after
the question). The earlier turns replay without the data that went with
them, as RFC-BPR-0123 AC02 keeps it on no turn. Iterate… on the result
([[BPR-2572]], not built) is a further turn of the Changes session and must
attach the same data when its session cannot be resumed.

## Owner look (2026-12-11): rejected

The owner rejected the Select box and links as they look and asked for a
deeper frontend design of the Feedback page, open to modelling it on the
Submit review window, the pull review report document or the comments
drawer. A design pass is under way; the behaviour (AC1–AC4) stays.
