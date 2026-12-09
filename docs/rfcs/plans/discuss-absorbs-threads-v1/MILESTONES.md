# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **discuss-absorbs-threads-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## one-page

Discuss is the one page for the pull request's conversation, with a List layout and a Cards layout that share one selection; Threads is no longer a modality, the keys and entries are the RFC's, and a thread reads under its row in List without moving the row pressed.

**Work:** `BPR-2576`

**Prerequisites:** None

**Completion:**

- The strip and the View menu offer Overview, Review, Discuss and Author on Command-4 where offered, with no Threads modality, and a stored or restored Threads modality opens Discuss in List (AC01, AC13, AC14).
- Switching layout keeps the selected conversation and post in view and the keyboard in the list; Command-J while Discuss shows switches layout and is remembered, and Command-3 does not (AC03, AC13, owner amendment 2026-12-08).
- Command-J, Esc on an empty search, Option-Command-3 and every entry land as the Keys and entries table says; Option-Command-4 and Show in Threads are gone and each key is bound once (AC04, AC05).
- In List one thread opens under its row by its arrow, Space or Shift+Return with Reply and Resolve, no control on a row changes the layout, and the row acted on does not move (AC05, AC12).
- Both layouts start with every thread open, Expand all and Collapse all act on both, Cards keeps several threads open and its arrows move post by post, file headings read as headings, a closed thread shows its replies stub, Next and Previous file stay in Discuss, and Review and Discuss share the one bar (AC16 to AC19, owner amendment 2026-12-09).
- The owner accepts Stage 1 on a frozen tests-on build whose fixture holds threads, bot threads, drafts and comments not on a file (AC10, Stage 1).

**Boundary:** Each layout keeps the filters it has today, now in the one bar's Discuss slot (owner amendment 2026-12-09); no quick filters, Filters menu or filter carry-over. The layout memory and the Threads-modality carry-over are in scope.

## one-bar

Both layouts sit under one bar of quick filters, a Filters menu and pills, chosen in Settings and in two rows when one does not fit, over one filter state carried over from an older profile.

**Work:** `BPR-2577`, `BPR-2598`

**Prerequisites:** one-page

**Completion:**

- A profile with remembered Discuss and Threads filters opens with the carried-over choice, and an open window keeps its own (AC06).
- The bar is one row when it fits and two when it does not at every width, scale and theme of AC07, with no chip clipped, shrunk or without its words, and accessible names that say whether a chip is on (AC07).
- Settings changes the quick filters of every open window in order and survives a relaunch; a filter on and not quick is a pill whose × turns it off (AC11).
- Overview and Author have the bar's one layout, the mode's controls in its slot and no second band (AC19, BPR-2598).
- The owner accepts Stage 2 on a frozen tests-on build (AC10, Stage 2).

**Boundary:** The bar, the Settings list and one filter state. Filters a layout does not yet decide are Stage 3.

## every-filter

Every filter on the bar changes what both layouts list, and both list the same conversations save the bot runs Cards folds; the governing text describes the build and the RFC closes.

**Work:** `BPR-2578`, `BPR-2579`

**Prerequisites:** one-bar

**Completion:**

- On conversations-v1 and bot-threads-v1, under any combination of the bar's filters, List and Cards list the same conversations save the bot runs Cards folds and says it folds (AC02).
- Find, Label, Show, Replies to you, Threads you're in and File each change what both layouts list (AC08).
- The amended governing text describes the build and the documentation gate passes (AC09).
- The owner accepts Stage 3 on a frozen tests-on build (AC10, Stage 3), and every criterion is judged on the closeout card.

**Boundary:** Closes the RFC. Review's Comments drawer, Overview's Comments and what a row or card draws are unchanged.
