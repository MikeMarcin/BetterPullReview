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
acceptance: [{"criterion": "AC1. Each item on the Feedback page has a Select control; Evaluate feedback runs on the selected items when any are selected, and on the open items otherwise", "outcome": "pass", "revision": "3bd01831c", "evidence": {"kind": "command", "detail": "macOS dev tree on main e8e0604d7, 2026-12-11, after the redesign (Design section): application_feedback_evaluation_desktop_public_path passes. Its first Address feedback press, none selected, asks about all 4 open items. After every item gets something new (Feedback back at The feedback), each of 5 items has its face as a checkable Select control (accessible name 'Select <item>'), none checked; Space on thread:T3's face checks it and lifts its card; checking review:R2's face makes the press read 'Evaluate 2 selected' in the agent accent; the run says '2 items.' and quotes thread:T3 and review:R2 only, the evaluation asks about 2, and the selection is used up (no face checked). qt_drawer_surfaces_fit_scale_{100,125,200} pass with a focusable, checkable face on every card at every width, and the page keeps RFC-BPR-0085's principles (drawer_principle_violations)."}}, {"criterion": "AC2. A path:line or path:line-line in the agent's reason or plan is a link that opens those lines of the candidate; Qt names a place in a list, not a URL", "outcome": "pass", "revision": "3bd01831c", "evidence": {"kind": "command", "detail": "core_feedback_evaluation (unchanged): core::references_in finds a.txt:3 and a.txt:4-2 (end before start is its start), skips a file the candidate does not change, a URL's host:port, line 0, an overflowing line, a path with no extension, and stops at 8 per text. The public path finds the reason's and plan's links as <a href=\"0\" ...>src/parser.cpp:…</a> (read without the zero-width breaks a path now carries so it wraps), with no '://' and no external opening, and activating the plan's link opens src/parser.cpp on the latest candidate with lines N to N+1 selected; a reason with no reference stays plain text. The fit course measures a long linked path at 280, 340 and 760 px at each scale: nothing pans or is cut."}}, {"criterion": "AC3. The Evaluate feedback public-path course covers both; the documentation gate and architecture_boundaries pass", "outcome": "pass", "revision": "3bd01831c", "evidence": {"kind": "command", "detail": "macOS dev tree on main e8e0604d7, 2026-12-11: application_feedback_evaluation_desktop_public_path (AC1, AC2 above) and application_feedback_fix_desktop_public_path pass; python3 scripts/verify_documentation.py --root . prints DOCUMENTATION_OK; ctest -R '^architecture_boundaries$' passes; coding-format-check passes."}}, {"criterion": "AC4. A further turn that replays rather than resumes still carries the reviewers' quoted words, or the card records why not", "outcome": "pass", "revision": "f74032cbe", "evidence": {"kind": "command", "detail": "core_feedback_evaluation: compose_local_request on the feedback conversation with no session handle replays its two turns (no quoted data on them, by RFC-BPR-0123 AC02) and puts the new question's quoted data after the replay. See Resolution for Iterate."}}, {"criterion": "The owner accepts the Feedback page as it looks, with its Select control and code-reference links", "outcome": "pending", "revision": "3bd01831c", "evidence": {"kind": "observation", "detail": "v001 (f74032cbe, a Select box on each card and underlined links) rejected by the owner in attended review session 6f2afb4901df1d0f59fc957fc1b585a3 (2026-12-11): \"I don't like that at all. Put a deep worker on a better frontend design ... maybe more like the submit review window, the pull review report document, or the comments drawer.\" v002 (3bd01831c): the page redrawn as the Design section says, with BPR-2110's AC09 surfaces folded in by the owner's direction. Before and after offscreen renders exist in light and dark; no build is frozen and no session is open yet: the coordinator batches the candidate. Awaiting the owner.", "path": "docs/issues/20-ready/BPR-2607-evaluate-feedback-select-items-and-code-reference-links.md#design-2026-12-11"}}]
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
drawer. The behaviour (AC1–AC4) stays; the look is redone below.

## Design (2026-12-11)

Direction: the Comments drawer, with the frame of Finish your review. The
`frontend-design` skill was loaded first.

Why it was rejected, as the renders show it. The page was built from stock
widgets (framed boxes, a check box, a combo box, native buttons) inside a
drawer whose other tabs follow RFC-BPR-0085. Seven lines of status and
buttons stood above the first item. Each card put its controls and the
agent's proposal above the reviewer's own words, and showed a selection three
ways. The page counted things there were none of, and the agent's buttons
stood in a column.

What it is now. One page in three parts:

- **Head.** Where things stand: a four-segment rail and the stage's name, one
  counts line that leaves out what there is none of ("4 to answer, 1 waiting
  on the reviewer."), what the evaluation did, and the branch's state (quiet
  as a label, the danger ink as a recovery task). No caption or purpose
  paragraph (principle 1).
- **List.** Each item is the Comments drawer's card, flat until it is
  selected, read downward as it happened:
  1. who raised it, with their **face as the Select control** (it turns to a
     tick, and the card lifts with the writing blue edge: one sign of
     selection, not three); under the name its place, which is itself the way
     to its lines in the candidate; at the row's end the **disposition as the
     replies sheet's pill**, pressed to choose another;
  2. the reviewer's words;
  3. the agent's proposal in a **dashed box in the agent accent** until it is
     taken (principle 3), then beside a quiet rule; Needs your answer in the
     attention amber with its field;
  4. what a fix run says it did, beside a rule, with Fix again and Check the
     fix;
  5. the **reply, unsent**, in the dashed box a draft comment wears, in its
     own words, with Edit opening Replies; a review's reply says it waits in
     the comment box.
  The fix run's card (request, the agent's answer, changed files with Keep
  and Revert, and which items each file is for) leads the list at Changes and
  replies and scrolls with it.
- **Foot.** One line of promise and one row of what can be done now, ending
  in the stage's one filled decision (Address feedback, Evaluate N selected,
  Implement, Stop). Accept all, Fix accepted items, Check all fixes, Draft
  replies, Iterate… and Replies are quiet chips in that row and wrap with it;
  each shows only when it has something to do.

Code references in a reason or plan are set as code in the link's ink with no
underline, so a sentence is not cut in two by a blue rule. The link's ink is
moved toward the text's only as far as it must to read on the window, so a
dark palette that leaves Qt's own blue still shows it.

At the drawer's narrowest (280 px) nothing pans or is cut: the agent's words
break at path separators, as the head's branch names already did, and a post's
body takes its height from the layout for the width it is given, so the list
has its true height in the pass that shows its scroll bar.

Why this one. Feedback is a drawer tab about conversations, so the drawer's
own card is what an item already is, and the replies sheet already draws the
same item with the same pill. Finish your review gives the head, list and
foot. The report document was not used: it is a page read once, and Feedback
is a list worked through item by item.

The three BPR-2110 AC09 surfaces are part of this page, not separate ones:
the evaluated items with Accept and Accept all (list step 3 and the foot),
the run after Fix accepted items (the run card and list step 4), and a drafted
reply per item (list step 5). Their known faults are fixed here:

- The stage moves to Changes and replies when a fix run reports a change for
  a listed item (`core::fix_reported`, a new fact of
  `decide_feedback_stage`), not only once a reply exists.
- Counts are said as they are: "2 replies drafted. They wait unsent in
  Replies.", "The run changed 2 files", and, with a review's reply, how many
  are in Replies and how many in the comment box.
- The agent's buttons are a row in the foot.

Behaviour kept: AC1 (the face is the Select; with any selected the press
reads Evaluate N selected), AC2 (links open the candidate's lines), AC3 and
AC4. `application_feedback_evaluation_desktop_public_path`,
`application_feedback_fix_desktop_public_path` and
`qt_drawer_surfaces_fit_scale_{100,125,200}` check the new parts; the fit
course also runs `drawer_principle_violations` over the page and measures a
state with a fix reported.

The owner's look is pending. BPR-2110's AC09 build (`f2ce697af`) shows the
old layout and no longer shows what would be judged, so a look at this page,
or at BPR-2110's AC09, needs a build frozen from `3bd01831c` or later.
