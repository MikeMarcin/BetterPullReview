---
schema: "implement-rfc.card.v1"
id: "BPR-2579"
title: "Verify and close RFC-BPR-0146"
status: "In Progress"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576", "BPR-2577", "BPR-2578"]
closeout_for: ["RFC-BPR-0146"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12","AC13","AC14","AC15","AC16","AC17","AC18","AC19"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0004"}
---

# BPR-2579: Verify and close RFC-BPR-0146

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`, `AC13`, `AC14`, `AC15`, `AC16`, `AC17`, `AC18`, `AC19`.

Acceptance assessment for the whole RFC, and the governing text its
Amendments to adopted text names (AC09): RFC-BPR-0028, RFC-BPR-0052,
`docs/ux/workbench-specification.md`, the settings schema, RFC-BPR-0112,
RFC-BPR-0133 and `author_mode.hpp`.

## Intended verification

Judge every criterion on the composed application. AC10 is the owner's
three looks, one Accept or Reject question per stage, on frozen tests-on
builds.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No
implementation revision or passing result has been assigned. Follow the
[plan](../../rfcs/plans/discuss-absorbs-threads-v1/MILESTONES.md).

## Closeout checklist

RFC base: `fbe8fae301394779ac5e6cf92645ca492f48cd00`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** The strip and the View menu offer no Threads modality; Discuss offers List and Cards, and a restored or stored Threads modality opens Discuss in List. | Pending | Pending | Not implemented |
| **AC02:** On `conversations-v1` and `bot-threads-v1`, with any combination of the bar's filters, List and Cards list the same conversations, save the bot runs Cards folds and says it folds. | Pending | Pending | Not implemented |
| **AC03:** Switching layout keeps the selected conversation and post, in view, and the keyboard in the list. | Pending | Pending | Not implemented |
| **AC04:** ⌘J from Overview and Review opens Tree with the search focused, and Esc on an empty search returns to the modality it came from, the remembered layout unchanged; ⌘J while Discuss shows switches between Tree and Cards as AC03 and AC13 say (owner amendment, 2026-12-08). | Pending | Pending | Not implemented |
| **AC05:** In Tree, Return opens the post in Review; one click, Space and Shift+Return open that post under its line with the layout still Tree, closing any post that was open, and Resolve and Open in Review work there, Reply and Quote writing in Cards (owner amendment, 2026-12-08); no control on a line changes the layout but Reply and Quote; ⌥⌘4 and Show in Threads are gone and each key in the shortcut table is bound once. | Pending | Pending | Not implemented |
| **AC06:** A profile with remembered Discuss and Threads filters opens with the choice described under What is carried over from an older profile, and a window already open keeps its own. | Pending | Pending | Not implemented |
| **AC07:** At every page width from 640 points up, at 1.0x, 1.25x and 2.0x, in the light, dark and both high-contrast themes, the bar is one row when it fits and two when it does not, with no chip clipped, shrunk or without its words; every chip has a tooltip and an accessible name that say whether it is on. | Pending | Pending | Not implemented |
| **AC08:** Each of Find, Label, Show, Replies to you, Threads you're in and File changes what both layouts list. | Pending | Pending | Not implemented |
| **AC09:** The governing text in Amendments to adopted text describes the build, and `python3 scripts/verify_documentation.py --root .` passes. | Pending | Pending | Not implemented |
| **AC10:** The owner accepts each stage on a frozen tests-on build whose fixture holds threads, bot threads, drafts and comments not on a file: one Accept or Reject question per stage. | Pending | Pending | Not implemented |
| **AC11:** Ticking, unticking and reordering in Settings changes the quick filters on the bar of every open window, in that order, and survives a relaunch; a filter that is on and not quick shows as a pill whose × turns it off; with no quick filter the bar is Find, Filters and the pills. | Pending | Pending | Not implemented |
| **AC12:** Rewritten by the owner amendment of 2026-12-08. Opening posts never walks the list: alternating between opening two posts near the top of the list any number of times leaves the first line where it was and makes no blank space above it; with the list scrolled, the line clicked is at the same place on screen after as before, to within one pixel, and at most one post is open. | Pending | Pending | Not implemented |
| **AC13:** ⌘J while Discuss shows switches between Tree and Cards and is remembered as the layout, and ⌘3 opens Discuss in the remembered layout and does not switch it (owner amendment, 2026-12-08; it was ⌘3 that switched); ⌘4 enters Author where it is offered and does nothing where it is not; ⌘5 is unbound. | Pending | Pending | Not implemented |
| **AC14:** A fresh profile, and a profile carried over from a build with two pages, open Discuss in Cards until the reviewer switches. | Pending | Pending | Not implemented |
| **AC15:** Tree and Cards' open card draw a thread as the accepted mockup `docs/design/discuss-tree-rails-v1` does: rails with rounded elbows, a run hung as leaves of its fork's rail, the branch under the pointer lit to the first comment, a rail folding its post with a "N replies" stub and a bead, no selection fill (owner amendment, 2026-12-08). | Pending | Pending | Not implemented |
| **AC16:** Both layouts show every thread open when Discuss is first shown; Expand all and Collapse all beside the switch open and close every thread in both layouts; Cards has several threads open at once; no post's name or label is cut while its line has room for it (owner amendment, 2026-12-09). | Pending | Pending | Not implemented |
| **AC17:** A file's heading is a band with a rule above it and its thread count, taller than a post's line and spaced from the file before; a closed thread with replies shows a "⊕ N replies" stub under its line, and a press on a stub or on the rail leading to it opens those replies in both layouts (owner amendment, 2026-12-09). | Pending | Pending | Not implemented |
| **AC18:** In Cards ↑ and ↓ move post by post through open cards and over a closed card as one line; Next file and Previous file in Discuss stay in Discuss and go to the next or previous file it lists, the file chosen following while Only this file is on (owner amendment, 2026-12-09). | Pending | Pending | Not implemented |
| **AC19:** Discuss's bar is the same widget in Tree and in Cards: the same controls in the same order and places, the same styling and states, so ⌘J changes nothing on it; each filter on it filters both layouts; Collapse all and Expand all are Overview's icons and act on both; ⌘F in Discuss focuses Find a thread and is held by one action alone; Space in Cards opens and closes the current card every time. Other modes' bars are unchanged (second owner amendment, 2026-12-09; [[BPR-2598]]). | Pending | Pending | Not implemented |
