---
schema: "implement-rfc.card.v1"
id: "BPR-2433"
title: "Go to draft opens the draft whole in the Comments drawer after a Comment made elsewhere"
status: "Done"
rfcs: []
depends_on: ["BPR-2375", "BPR-2385", "BPR-2391", "BPR-2399"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"0d57cad22","reservation":"docs/issues/_reservations/BPR-2433--BPR-2433--276fb4becd9b.json","origin":"owner, 2026-11-30: \"Goto draft from a review comment does not always scroll the comments drawer to that draft comment\"","related":["BPR-2375","BPR-2385","BPR-2391","BPR-2399","BPR-2258","BPR-1212"],"acceptance":["AC1","AC2","AC3","AC4"]}
---

# BPR-2433: Go to draft opens the draft whole in the Comments drawer after a Comment made elsewhere

## The owner's words

"Goto draft from a review comment does not always scroll the comments drawer
to that draft comment."

## What was tried

`application_report_draft_reveal_public_path` now presses Go to draft
(`workbench_window::open_roster_draft`, the route a report finding's, an Agent
answer's, Threads' and Finish your review's Go to draft all take) in every
place it can be pressed, on three drafts written for it on the inline-drawer
fixture's 1557-line `src/ui/conversation_cards_view.cpp` (line 610 near the
top of its changes, line 1140 far down, and the range 1135-1137), each a
seven-line comment, and on the report's first finding's draft:

| Case | Before | After |
|---|---|---|
| Its own file, the code at the file's top, far down and near | whole | whole |
| From another file, far down and near | whole | whole |
| The Comments drawer closed, from its own file and another | whole | whole |
| The right tray on the Agent tab, from its own file and another | whole | whole |
| Its line selected, its note closed, the code scrolled away | whole | whole |
| The draft open, the code scrolled away under it | whole | whole |
| The draft open, the drawer scrolled away by the reader's wheel | whole | whole |
| A range, from its own file and another | whole | whole |
| Pressed twice while the first settles: the same draft, another draft, and at once | whole | whole |
| Only new on, Hide resolved on | whole | whole |
| From Discuss | whole | whole |
| From the report, the tray on Agent; the report in front of the draft's file | whole | whole |
| From the report, straight after Draft comment on another finding | **no card open** | whole |
| Straight after Comment on another line | **no card open** | whole |
| A 1100x600 window, from its own file and another | whole | whole |

"Whole" is the open composer's top at or under the drawer's top and its foot
above the drawer's foot, with the draft gone to open (the review editor shows
it, the file's tab is in front and the tray shows Comments). The same cases
ran under Cocoa kept off screen (`BPR_NATIVE_LOOK=1`) with the same result.

## Cause

The drawer's composer is the window's: `WritingAnchor` names the line whose
draft it writes, and `present_inline_draft` ends the composer as soon as
another line's draft shows (`end_draft`). A Comment (a code line's, or the
report's Draft comment, which makes its draft through the same gesture) sets
it. Go to draft opens the composer through the cards view
(`finish_pending_comment_pick` to `open_thread` to `begin_draft`) and never
set or cleared it. So after a Comment on line A, Go to draft to a draft on
line B selected B, the editor showed B's draft, and the window, still judging
the composer against A, closed it: the draft was left a closed note and the
drawer had nothing to bring into view. The same stale line made
`write_inline_draft` refuse what was typed in that composer. A Comment still
waiting for its line's draft (`PendingLineComment`) could likewise open over
the draft gone to.

That is the owner's path: Draft comment on one report finding, then Go to
draft on another finding's draft. No other case of the matrix failed, offscreen
or under Cocoa.

## Change

`src/adapters/qt/src/workbench_window_drafts_and_behaviour.cpp`: a Go to draft
(`reveal_pending_comment`, which every Go to draft and pending-comment route
reaches) releases the earlier Comment's claim on the composer
(`WritingAnchor`) and drops a Comment still waiting (`PendingLineComment`), as
it already dropped a line or Local comment gone to and still waited for. The
draft gone to is where the reviewer asked to be now.

A first attempt set `WritingAnchor` from the cards view whenever its composer
opened; it closed a composer opened by Go to draft as soon as the next draft
showed, which `qt_workbench_window_scale_100`'s Shift+Return to Discuss relies
on, and was dropped.

## Acceptance

- AC1. Go to draft straight after Comment on another line, and from a report
  straight after Draft comment on another finding, opens the draft gone to
  in its composer, whole in the Comments drawer's view.
- AC2. Go to draft in each case of the table above ends with the whole draft
  open in the drawer's view.
- AC3. Nothing else that opens the drawer's composer changes: the cards view,
  inline drawer, workbench window, keep-action and follow-up courses pass.
- AC4. The format check passes on the changed C++ files and clang-tidy
  reports nothing on a changed line.

## Verification

macOS arm64, dev preset (Debug), offscreen, Fixture agent only. Lane commit
0d57cad22 on main `ec52d6811`.

| Criterion | Check | Result |
|---|---|---|
| Reproduced | `application_report_draft_reveal_public_path` with the new cases on main's source: "go to draft, from the report, after Draft comment on another finding (line 13): the draft is not open, no card open" (the editor shows draft 7 on line 13, the one wanted) and "go to draft, straight after Comment on another line (line 1140): the draft is not open, no card open" (the editor shows draft 9 on line 1140, the one wanted). Every other case whole. Under Cocoa kept off screen: the same | fail, as the owner saw |
| AC1, AC2 | `application_report_draft_reveal_public_path`: every case whole. After Draft comment on another finding: card 83 to 527 of a 565 px drawer, its line at 87; after Comment: 157 to 418, its line at 161 | pass |
| AC3 | `qt_conversation_cards_view`, `qt_composed_inline_drawer_scale_100`, `qt_workbench_window_scale_100`, `application_agent_keep_action_public_path`, `application_follow_up_public_path` | pass |
| AC1, AC2, AC3 | Again at the lane's second commit (the drawer beside a report, its own card): `application_report_draft_reveal_public_path`, `qt_conversation_cards_view`, `qt_composed_inline_drawer_scale_100`, `qt_workbench_window_scale_100`, `application_agent_keep_action_public_path`, `application_follow_up_public_path` | pass |
| AC4 | `_coding-standard/scripts/format.py` (clang-format 22.1.8) on the two changed files; `_coding-standard/scripts/tidy.py` on both translation units: no finding (one in the course, a local named `short_`, renamed) | pass |

## Limits

- No fixture has an outdated draft (its comparison an earlier head) or a
  file-level draft; neither was tried.
- Where cards above the draft's line push it down, the composer is brought
  whole into view by the notes' own scroll and its notch can stand up to
  about 30 px under its line (for example card top 188, its line at 161). It
  is whole and open; whether it should hang exactly at its line there was not
  changed.
- The reveal's 1.5 s settling bound was not exceeded in any run here; on a
  much larger file whose measurement outlasts it the reveal could still end
  early. Not reproduced.
- No owner look was prepared in this round.
