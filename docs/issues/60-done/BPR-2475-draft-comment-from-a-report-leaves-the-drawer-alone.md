---
schema: "implement-rfc.card.v1"
id: "BPR-2475"
title: "Draft comment from a report leaves the drawer beside it as it was"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2475--BPR-2475--0b018bd1e697.json","origin":"owner, 2026-12-02: \"When we're in a review report and I click draft comment, it seems to do something with the drawer like it's scrolling a conversation or something. Except that conversation has nothing to do with the comment I just drafted and so is very distracting.\"","related_rfcs":["RFC-BPR-0128"],"related":["BPR-2258","BPR-2375","BPR-2434","BPR-2458"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"e83e5670f","evidence":{"kind":"command","detail":"qt_drawer_tabs_scale_100/_200 test_a_held_report_keeps_its_drawer and application_report_draft_reveal_public_path: with a report held and the finding's file active under it, the report's chat stays open on the Chats page; every visible scrolled area outside the report and the tray's tab unchanged while Draft comment drafts, the chat never hidden"}},{"criterion":"AC2","outcome":"pass","revision":"e83e5670f","evidence":{"kind":"command","detail":"application_report_draft_reveal_public_path: the draft made at the finding's lines, the finding Drafted, Go to draft opens it whole in Comments"}},{"criterion":"AC3","outcome":"pass","revision":"e83e5670f","evidence":{"kind":"command","detail":"both checks fail on the old source (the list of chats shown, the chat hidden; 'the finding's chat hidden 1 times') and pass with the fix"}},{"criterion":"AC4","outcome":"pass","revision":"e83e5670f","evidence":{"kind":"command","detail":"format_check.py (clang-format 22.1.8) on four C++ files; tidy.py on workbench_window_comments_and_threads.cpp and both tests; verify_documentation.py --root ."}}]
---

# BPR-2475: Draft comment from a report leaves the drawer beside it as it was

## The owner's words

"There's some weird behavior I can't quite put my finger on. When we're in a
review report and I click draft comment, it seems to do something with the
drawer like it's scrolling a conversation or something. Except that
conversation has nothing to do with the comment I just drafted and so is very
distracting."

## Intended behaviour

Draft comment on a report's finding makes the draft behind the report
([[BPR-2258]]); beside a report the drawer holds the report's chats, never a
file's comments ([[BPR-2434]], [[BPR-2458]],
`docs/ux/ai-experience.md`). So nothing beside the report moves, opens or
scrolls while the draft is made or after: the drawer stays as the reader left
it. Go to draft is what shows the draft.

## Acceptance

- AC1. With a report in front, Draft comment on a finding changes nothing
  outside the report at any moment while the draft is made and after: the
  drawer's tab, its page and every scrolled area keep where they were.
- AC2. The draft is still made at the finding's lines, the finding reads
  Drafted, and Go to draft shows it open in Comments.
- AC3. A composed course fails on the old behaviour and passes on the fix.
- AC4. Format and tidy on the changed units; the documentation gate.

## Cause

Draft comment on a report ([[BPR-2258]]) holds the report on screen
(`workbench_window::hold_report`), opens the finding's file in a new tab,
makes that tab active under the report, makes the draft at the line, then
makes the report active again and closes the tab. The hold kept the
report surface and the files' strip still, but not the report's chat in the
drawer: every tabs projection published meanwhile ran
`workbench_window::publish`, whose `place_item_side_chat` ([[BPR-2337]],
"the side chat belongs to its tab") saw another tab active and hid the
chat. With a finding's chat open beside the report ([[BPR-2443]],
[[BPR-2458]]: the drawer beside a report is Chats), the drawer fell back to
the list of chats and the chat came back once the report was active again,
laid out afresh: a chat, usually about another finding, jumped while the
draft was made. When the finding's file still had to load, the list stood
in the chat's place for as long as that took. Today's
placement change `e2af5e918` (a range's card at its first line) is not
involved: the Comments notes are not beside a report at all ([[BPR-2434]]).

Measured on the lane before the fix, instrumenting `place_item_side_chat` in
`application_report_draft_reveal_public_path`: held, open chat owned by the
report's tab 2, active tab 3 (the finding's file): visible 1 -> 0 for three
publishes, then active 2: visible 1. In that course the file was already
loaded, so the hide and the show fell inside one event; a Hide-event watch
counts it ("the finding's chat hidden 1 times").

## Change

- `src/adapters/qt/src/workbench_window_comments_and_threads.cpp`: `publish`
  does not place the item side chat while the report is held;
  `hold_report(false)` places it (and refreshes the report's chats) once
  the report is let go, by the tab then active.
- `workbench_window.hpp`: `hold_report`'s contract says the drawer beside
  the held report stays too.
- `docs/ux/ai-experience.md`: Draft comment from a report moves nothing
  beside it.

The least surprising behaviour, per the product contract: the drawer beside
a report holds the report's chats, never a file's comments, and the draft is
made behind the report with Go to draft the one thing that goes to it. So
the drawer stays exactly as the reader left it; it does not show the new
draft.

## Verification

macOS arm64, dev preset (Debug), offscreen, Fixture agent only. Lane
`claude/report-draft-drawer` commit `47bbff02d` on main `a10cdbda9`,
cherry-picked to main as `e83e5670f`.

| Criterion | Check | Result |
|---|---|---|
| AC1, AC3 | `qt_drawer_tabs_scale_100`, `_200` > `test_a_held_report_keeps_its_drawer` (new): a report's finding chat open beside it; held, another tab active under it, the report again, released: the chat open and the Chats page on it at each step; the file's tab then hides it and the report's shows it | fail before ("the drawer shows the list of chats, the chat hidden"), pass after |
| AC1, AC3 | `application_report_draft_reveal_public_path` (changed): Draft comment with the finding's chat open, and Draft comment on another finding with none, each sampled every event-loop turn until answered and 1.5 s after: the tray's tab and every visible scrolled area outside the report unchanged, and the chat never hidden | fail before ("the finding's chat hidden 1 times"), pass after |
| AC2 | the same course: the draft made, Drafted, Go to draft opens it whole in Comments from every place | pass |
| Not broken | `qt_chat_expansion_scale_100`, `_200` | pass |
| AC4 | `_coding-standard/scripts/format_check.py` (clang-format 22.1.8) on the four changed C++ files; `_coding-standard/scripts/tidy.py` on `workbench_window_comments_and_threads.cpp` and both tests: passed (one finding in the new course code fixed); `python3 scripts/verify_documentation.py --root .` on main | pass |

The course's existing "reader's scroll over the drawer" Go to draft case
failed once before the fix (10 -> 8 -> 8) and passed on the three other
runs; it is not touched by this change.

No owner look: the criterion, nothing beside the report changes, is
measured directly.
