---
schema: "implement-rfc.card.v1"
id: "BPR-2489"
title: "Fold bots folds whenever its chip is on"
status: "Done"
rfcs: ["RFC-BPR-0028"]
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2489--BPR-2489--6e75dfba1a33.json","origin":"owner, 2026-12-02: \"When I'm opening a PR and going into discuss (i happened to do it by clicking on the new replies from overview status) with fold bots already on it doesnt seem to apply properly until i toggle it off and on again. Like maybe because the PR was loading still? Not sure.\"","related":["BPR-2171","BPR-2471","BPR-1808"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"78e2fe0b2","evidence":{"kind":"command","detail":"application_discuss_busy_public_path: Fold bots on, Overview, Discuss through the strip: three bot rows with the chip untouched (FOLD_BOTS_FROM_OVERVIEW checked=1 rows=3); through panel show_replies_to_me with Replies to you then off: three rows. qt_github_conversation_panel test_fold_bots_folds_whenever_its_chip_is_on: back from Overview's Comments the list's FoldBots and two folded comments match the chip"}},{"criterion":"AC2","outcome":"pass","revision":"78e2fe0b2","evidence":{"kind":"command","detail":"qt_github_conversation_panel test_fold_bots_folds_whenever_its_chip_is_on: after clear() for the next pull request, Discuss entered before adopt, the chip is off and nothing folds; turned on, two fold"}},{"criterion":"AC3","outcome":"pass","revision":"78e2fe0b2","evidence":{"kind":"command","detail":"On the old source both fail: panel 'FAILED: back from Overview's Comments, Discuss folds the bots its chip says it folds'; composed 'FOLD_BOTS_FROM_OVERVIEW checked=1 rows=0'. With the fix core_conversation_timeline, qt_github_conversation_panel, qt_composed_github_scale_100/125/200, application_conversation_read_public_path, application_discuss_busy_public_path and application_replies_to_me_public_path pass"}},{"criterion":"AC4","outcome":"pass","revision":"78e2fe0b2","evidence":{"kind":"command","detail":"format_check.py (clang-format 22.1.8) and tidy.py --warnings-as-errors on github_conversation_panel.cpp and both tests; verify_documentation.py --root . DOCUMENTATION_OK"}}]
---

# BPR-2489: Fold bots folds whenever its chip is on

## The owner's words

"When I'm opening a PR and going into discuss (i happened to do it by clicking
on the new replies from overview status) with fold bots already on it doesnt
seem to apply properly until i toggle it off and on again. Like maybe because
the PR was loading still? Not sure."

## Intended behaviour

Discuss folds the bots exactly when its Fold bots chip is on, however Discuss
was reached: from Overview (its Comments or its replies-to-you row), from
Review, or while the pull request is still loading. As [[BPR-2171]] and the
workbench specification ("It is off when a pull request opens and is not
remembered for the next one, as Fold bots and Replies to you are not") say,
the chip is off when a pull request opens; within one pull request it stays as
the reviewer left it.

A reply to me from a bot: the replies-to-you row turns on Replies to you, and
while that is on no fold holds a listed conversation (the core's
`never_folds`, [[BPR-2171]]/[[BPR-2471]]), so a bot's waiting reply is listed
and readable, and nothing else is listed to fold. Folding it would hide
exactly what the reviewer asked to see, as a thread asked for by name opens
its fold. With Replies to you off again the bots fold, that reply among them.
This was already the core's decision and its test
(`conversation_timeline_tests`: "Replies to you lists a waiting reply a bots
row would hold"); it is unchanged.

## Acceptance

- AC1. With Fold bots on, leaving Discuss for Overview (or Review) and coming
  back folds the bots without the chip being touched, through the strip and
  through the Overview's replies row with Replies to you turned off after.
- AC2. A pull request opened after another opens with Fold bots off, the chip
  and the list agreeing, even when Discuss is entered before its conversation
  arrives; turned on there, it folds.
- AC3. A panel test and the composed busy-Discuss course fail on the old
  source and pass with the fix.
- AC4. Format and tidy on the changed units; the documentation gate.

## Cause

Not the loading. The list's filters live in `conversation_cards_view`; the
chips are `github_conversation_panel`'s, and `apply_filters` copies the chips
into the list, with Fold bots only while the panel is Discuss's. Two things
let them disagree:

1. Entering Discuss from Overview's Comments, the window first calls
   `set_pull_request_conversation(false)`, whose `apply_filters` runs while the
   panel is not yet Discuss's and so drops Fold bots from the list. Then
   `set_discuss(true)` restored each chip with `setChecked`; a chip set to what
   it already showed sends no toggle, so nothing applied the filters again.
   The chip read on, the list folded nothing, and a toggle off and on (each a
   real toggle) applied them. Composed course on the old source:
   `FOLD_BOTS_FROM_OVERVIEW checked=1 rows=0`.
2. `clear()`, run when another pull request takes the window, reset Replies
   to you, Threads you're in and the remembered Discuss filters, but not the
   Fold bots chip. A newly opened pull request, which opens on Overview,
   therefore showed Fold bots "already on" with the list not folding, and
   cause 1 kept it so on the way into Discuss.

The replies-to-you row happened to be the way in: it turns Replies to you on,
which is a real toggle and so applies the filters, but while Replies to you is
on nothing listed folds by design, so the bots only "did not fold" visibly
once it was off, or on any other way in.

## Fix

`github_conversation_panel::set_discuss` applies the filters after restoring
the chips, so the list always takes what the chips say; `clear()` turns Fold
bots off with the other per-pull-request chips. The decision of what folds is
still the core's `arrange_conversation_timeline`; nothing in core changed.

## Evidence

- `src/adapters/qt/src/github_conversation_panel.cpp`
- `tests/adapters_qt/github_conversation_panel_tests.cpp`
  (`test_fold_bots_folds_whenever_its_chip_is_on`)
- `tests/end_to_end/discuss_busy_public_path.cpp`
  (`application_discuss_busy_public_path`)
