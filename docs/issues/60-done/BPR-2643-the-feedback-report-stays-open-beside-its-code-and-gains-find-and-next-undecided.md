---
schema: "implement-rfc.card.v1"
id: "BPR-2643"
title: "The Feedback report closes for its code and leaves Author, has no Find, and gives no way to see or reach what is still undecided"
status: "Done"
rfcs: []
depends_on: ["BPR-2642"]
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2642--BPR-2645--55179efdc083.json","found_by":"owner, 2026-12-15, at the second attended look at the Feedback report (session 9f8c59baa19939056007b3a5d8230194). Candidate code-closes-report, rejected: \"Not sure why it doesn't keep my in author to click on a code link. At the very least if it moves me to review it should still keep feedback open as a tab in author. I wish cmd+f find worked on this page.\" Candidate return-after-code, rejected: \"It should not close the report it should stay open in author.\" Candidate address-all-first-stage, answered Always show: \"I wish I could jump to next not decided. Right now it seems I have no way to even know that there is one that wants my answer still unless I'm looking at it.\"","frontend_design":"frontend-design:frontend-design was loaded before the head's count, Next undecided and the Find row were designed"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_evaluation_desktop_public_path|application_address_feedback_public_path)$'", "detail": "Both pass. In the evaluation course (the window, the real local draft host and the Fixture agent) a code link in a proposal's plan opens src/parser.cpp in the active Local tab, the window is still in Author, the report's tab is still in the strip and not active, and the comparison shows; choosing the report's tab brings the report back with the file's tab beside it; an item's Show lines does the same. In the application course, on the real tab host, Show lines prints ATTENDED_ADDRESS_FEEDBACK_CODE:mode=author:report=behind:file=front."}}, {"criterion": "AC2", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_report|application_feedback_evaluation_desktop_public_path|application_address_feedback_public_path|qt_drawer_surfaces_fit_scale_100)$'", "detail": "All pass. core_feedback_report (test_report_tab_returns_where_it_stood): leaving with the report behind keeps Behind, the return opens it behind, a report left in front returns in front, and nothing is kept with no draft on GitHub. The evaluation course leaves Author with the report behind the code and finds it back behind the code; the application prints ATTENDED_ADDRESS_FEEDBACK_LEFT:mode=other:report=none:file=front then ATTENDED_ADDRESS_FEEDBACK_RETURNED:mode=author:report=behind:file=front. The fit course still finds a report left in front back in front, in every mode."}}, {"criterion": "AC3", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_evaluation_desktop_public_path|qt_drawer_surfaces_fit_scale_(100|125|200)|application_discuss_one_page_public_path_scale_100)$'", "detail": "All pass. The evaluation course triggers View > Find (whose keys are the catalogue's Find) with the report in front: the report's bar opens and the pane's does not; SRC/parser.cpp finds src/parser.cpp across its zero-width breaks, the bar reads 1 of N, the marked part is in view and outlined; Next and Previous step and wrap and the bar says wrapped; Match Case leaves No results; Whole Word narrows; Escape closes it with no selection or outline left; opened again it keeps the query; with the code's tab in front Find is the pane's. The fit course opens Find at 280 and 760 pixel drawers in four themes at three scales and finds its bar inside the page with the page whole. Discuss keeps its own Find."}}, {"criterion": "AC4", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_evaluation_desktop_public_path|application_address_feedback_public_path|qt_drawer_surfaces_fit_scale_100|qt_keyboard_shortcuts_scale_100|qt_workbench_window_scale_100)$'", "detail": "All pass. The evaluation course reads N undecided beside Next undecided, whose tooltip names its key (Alt+D); the button and the key's action go to each undecided item in the report's order, scroll it into view, and wrap to the first; deciding one takes one off the count; in Review the action is disabled and is enabled again when the report is back; with every item decided the head reads All decided, the button is not shown and the action is disabled. The application prints ATTENDED_ADDRESS_FEEDBACK_UNDECIDED:words=11 undecided:next=1. The shortcut catalogue's check (qt_workbench_window) finds feedbackNextUndecidedAction bound to the catalogue's key."}}, {"criterion": "AC5", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_report|core_discuss_layout)$'", "detail": "Both pass: test_undecided (the items in order, the next after an item, past the last, from a decided item, from an item no longer listed, the one left as its own next, none left, the words), test_find_steps (forward, back, both wraps, one match, a stale current) and test_find_key (the report owns Find while its page stands; Home and Discuss keep theirs)."}}, {"criterion": "AC6", "outcome": "pass", "revision": "9176df7fe", "evidence": {"kind": "command", "command": "PYTHONPATH=.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Prints DOCUMENTATION_OK. The BPR-2639 card has an Owner verdict table for session 9f8c59baa19939056007b3a5d8230194 (tour-tab-close, code-closes-report, return-after-code, address-all-first-stage); RFC-BPR-0122 has the correction of 2026-12-15 and marks the two sentences it replaces; the product contract, the workbench specification's key table and src/adapters/qt/AGENTS.md say the same. python3 _coding-standard/scripts/format.py --dry-run on the changed C++ exits 0 (clang-format 22) and tidy.py on the changed production sources prints clang-tidy passed."}}]
---

# BPR-2643: The Feedback report stays open beside its code, and gains Find and Next undecided

## What is wrong

[[BPR-2634]] made Feedback a report in a document tab and [[BPR-2639]] made
that tab Author's. The owner's second look (attended session
`9f8c59baa19939056007b3a5d8230194`, a pull request opened as a local draft
with a worktree), 2026-12-15, rejected two candidates and added a wish to a
third.

`code-closes-report`, rejected:

> Not sure why it doesn't keep my in author to click on a code link. At the
> very least if it moves me to review it should still keep feedback open as
> a tab in author. I wish cmd+f find worked on this page.

`return-after-code`, rejected:

> It should not close the report it should stay open in author.

`address-all-first-stage`, answered **Always show** (Address all stays in
the head at the first stage, as built; nothing changes), with this note:

> I wish I could jump to next not decided. Right now it seems I have no way
> to even know that there is one that wants my answer still unless I'm
> looking at it.

A code link or Show lines closed the report's tab and put the window in
Review, because a local draft's file had no tab to open beside it. The
report page had no Find: Command-F was the source pane's, which the report
covers. And nothing on the page said how many items still had no
disposition, or went to one.

## Change

- **Code opens beside the report, in Author.** With [[BPR-2642]]'s file tab,
  a cited line, Show lines and a file chosen while the report is in front
  open the file's tab in front of the report's. The mode is the one
  `core::local_code_mode` names, so Author stays Author. The report's tab
  stays in the strip. `close_local_tour_tab` closes the tour's tab alone;
  the "left for its code, so stays closed" clearing of
  `FeedbackReportKeptFor` is removed.
- **A report left behind the code returns behind it.**
  `core::decide_feedback_report_tab` gains `Behind` and `KeptBehind`: the
  tab still closes when Author is left and opens when it is entered again,
  and opens behind the tab in front (`open_report_tab_intent::Front` false)
  when it stood behind the code. Open Feedback Report always brings it in
  front.
- **Find on the page.** No report page had a find, so the pane's Find bar is
  reused: `source_find_bar::set_page_scope` hides the regular expression
  and selection toggles and names the bar for the page, and
  `report_page_find` finds a query in the words the page shows (labels,
  rendered bodies, buttons), in reading order, counts the matches, marks the
  one in front, outlines its part and scrolls it into view. A path is found
  across the zero-width breaks it wraps at. `core::decide_find_key` gains
  the report as an owner: while the report's page stands, View > Find and
  Find Next and Find Previous are the report's. `core::step_report_find`
  decides a step and its wrap. Escape and the bar's Close close it, and it
  closes with the page.
- **The undecided count and Next undecided.** The counts' row says
  `core::undecided_feedback_words` (**3 undecided**, **1 undecided**, **All
  decided**, nothing for a report with no items). **Next undecided**, a
  quiet button beside it, and Option-D (Alt+D,
  `shortcut_command::feedback_next_undecided`) go to
  `core::next_undecided_feedback_item`: the next item with no disposition
  in the report's order after the one last gone to, the first again after
  the last. The page scrolls its card to the top of the list and puts the
  keyboard on its disposition. With none left the button is not shown and
  the key does nothing; the key is also left to a field being typed in.
- **Address all at the first stage.** Recorded as answered (**Always
  show**); no change.

Not changed: the tour's tab still closes for a draft's code (RFC-BPR-0133,
as built); its lifetime is a later card's.

## Acceptance

- AC1. A code link or Show lines on the report opens the lines in the file's
  document tab, in front; the window stays in Author and the report's tab
  stays in the strip. Choosing the report's tab brings the report back with
  the file's tab beside it.
- AC2. Leaving Author with the report behind the code closes its tab;
  returning opens it behind the code. A report left in front returns in
  front. The core decides both.
- AC3. With the report's page in front, View > Find opens the report's Find
  bar (not the pane's). A query finds the page's words whatever their case,
  the bar counts them, the match in front is marked and in view, Next and
  Previous step and wrap, Match Case and Whole Word apply, Escape closes it
  and leaves no mark. With the code in front, Find is the pane's.
- AC4. The head shows the number of items with no disposition, and All
  decided when there is none. Next undecided and Option-D go to each
  undecided item in order and wrap to the first; a decision takes one off
  the count; away from the report's page the key does nothing.
- AC5. The core decides the undecided items, the next one, the words, the
  Find key's owner and a Find step, with tests.
- AC6. The verdicts are on the [[BPR-2639]] card; RFC-BPR-0122 and the
  product contract carry the owner's correction.

## Done

- Core: `feedback_report.hpp` gains `Behind` and `KeptBehind` on
  `decide_feedback_report_tab`, `undecided_feedback_items`,
  `next_undecided_feedback_item`, `undecided_feedback_words`,
  `next_undecided_words` and `step_report_find`; `discuss_layout.hpp`'s
  `decide_find_key` gains the report as an owner. Tested by
  `core_feedback_report` and `core_discuss_layout`.
- Qt: the reveal callback of `workbench_window_local_draft.cpp` opens code
  through `show_local_code` in `local_code_modality()` and no longer closes
  the report or clears what was kept; `close_local_tour_tab` is the tour's
  alone; `settle_feedback_report_tab` passes and keeps where the report
  stood. `report_page_find` (new, `src/adapters/qt/src/`) over
  `source_find_bar::set_page_scope`; View > Find and its Next and Previous
  go to it while `find_key_owner()` is the report. The head has
  `workbenchFeedbackUndecided` and `workbenchFeedbackNextUndecided`, and the
  window `feedbackNextUndecidedAction`
  (`shortcut_command::feedback_next_undecided`, Alt+D).
- App: the attended address-feedback course presses Show lines and leaves
  and re-enters Author on the real tab host
  (`ATTENDED_ADDRESS_FEEDBACK_UNDECIDED`, `_CODE`, `_LEFT`, `_RETURNED`).
- Tests: `tests/core/feedback_report_tests.cpp`,
  `tests/core/discuss_layout_tests.cpp`,
  `tests/end_to_end/feedback_evaluation_desktop_public_path.cpp` (the code
  link, Find, Next undecided), `tests/adapters_qt/drawer_surfaces_fit_tests.cpp`
  (the head and the Find bar whole at every width, theme and scale) and
  `tests/end_to_end/address_feedback_public_path.py`.
- Docs: RFC-BPR-0122 (the correction), the product contract, the workbench
  specification's keys, `src/adapters/qt/AGENTS.md` and the verdicts on the
  [[BPR-2639]] card.

## Owner verdict

Attended session `29993bc4f280f1f875d47937854b3b35`, 2026-12-16. The owner
accepted all seven of its candidates.

| Candidate | Outcome | The owner |
|---|---|---|
| `report-beside-code` | Accepted | No note passed on. |
| `report-find` | Accepted | No note passed on. |
| `next-undecided` | Accepted | No note passed on. |

The look under "Left for the owner" below is taken.

## Left for the owner

A re-look, on a frozen tests-on build with the Fixture agent, at a pull
request opened as a local draft with a worktree, in Author with the Feedback
report open:

- A code link or an item's place opens the lines in the file's tab beside
  **Feedback on #N**; the window stays in Author and the report's tab stays.
- Leaving for Review and coming back finds the report in the strip, behind
  the code if it was behind the code.
- Command-F opens Find on the report; it counts, marks and steps through
  the matches, and Escape closes it.
- The head reads **N undecided** with **Next undecided** beside it;
  Option-D steps through them and round again; **All decided** when none
  is left.

No attended session was prepared by this card.

For that look:

- The key is Option-D (Alt+D). Alt+U, the nearer letter, opens the Pull
  Request menu off macOS.
- Next undecided goes forward only. A Previous was not asked for.
- Find marks the words where the part can select them (labels and rendered
  bodies); a match in a button's text is shown by the outline alone.
- The `ATTENDED_ADDRESS_FEEDBACK_*` course covers Show lines and the
  leave-and-return on the application's own tab host. Find and Next
  undecided are covered at the window with the stand-in tab host, where the
  tab host plays no part in them.
