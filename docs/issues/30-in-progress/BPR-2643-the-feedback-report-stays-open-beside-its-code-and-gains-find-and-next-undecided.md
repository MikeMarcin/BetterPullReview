---
schema: "implement-rfc.card.v1"
id: "BPR-2643"
title: "The Feedback report closes for its code and leaves Author, has no Find, and gives no way to see or reach what is still undecided"
status: "In Progress"
rfcs: []
depends_on: ["BPR-2642"]
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2642--BPR-2645--55179efdc083.json","found_by":"owner, 2026-12-15, at the second attended look at the Feedback report (session 9f8c59baa19939056007b3a5d8230194). Candidate code-closes-report, rejected: \"Not sure why it doesn't keep my in author to click on a code link. At the very least if it moves me to review it should still keep feedback open as a tab in author. I wish cmd+f find worked on this page.\" Candidate return-after-code, rejected: \"It should not close the report it should stay open in author.\" Candidate address-all-first-stage, answered Always show: \"I wish I could jump to next not decided. Right now it seems I have no way to even know that there is one that wants my answer still unless I'm looking at it.\"","frontend_design":"frontend-design:frontend-design was loaded before the head's count, Next undecided and the Find row were designed"}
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
