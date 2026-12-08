---
schema: "implement-rfc.card.v1"
id: "BPR-2579"
title: "Verify and close RFC-BPR-0146"
status: "Backlog"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576", "BPR-2577", "BPR-2578"]
closeout_for: ["RFC-BPR-0146"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12","AC13","AC14"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0004"}
---

# BPR-2579: Verify and close RFC-BPR-0146

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`, `AC13`, `AC14`.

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
| **AC04:** ⌘J from Overview and Review opens List with the search focused, and Esc on an empty search returns to the modality it came from, the remembered layout unchanged; ⌘J while Discuss shows switches between List and Cards as AC03 and AC13 say (owner amendment, 2026-12-08). | Pending | Pending | Not implemented |
| **AC05:** In List, Return opens the thread in Review; Space, Shift+Return and the row's arrow open that thread under its row with the layout still List and every other thread still a row, closing any thread that was open, and Reply and Resolve work there; no control on a row changes the layout; ⌥⌘4 and Show in Threads are gone and each key in the shortcut table is bound once. | Pending | Pending | Not implemented |
| **AC06:** A profile with remembered Discuss and Threads filters opens with the choice described under What is carried over from an older profile, and a window already open keeps its own. | Pending | Pending | Not implemented |
| **AC07:** At every page width from 640 points up, at 1.0x, 1.25x and 2.0x, in the light, dark and both high-contrast themes, the bar is one row when it fits and two when it does not, with no chip clipped, shrunk or without its words; every chip has a tooltip and an accessible name that say whether it is on. | Pending | Pending | Not implemented |
| **AC08:** Each of Find, Label, Show, Replies to you, Threads you're in and File changes what both layouts list. | Pending | Pending | Not implemented |
| **AC09:** The governing text in Amendments to adopted text describes the build, and `python3 scripts/verify_documentation.py --root .` passes. | Pending | Pending | Not implemented |
| **AC10:** The owner accepts each stage on a frozen tests-on build whose fixture holds threads, bot threads, drafts and comments not on a file: one Accept or Reject question per stage. | Pending | Pending | Not implemented |
| **AC11:** Ticking, unticking and reordering in Settings changes the quick filters on the bar of every open window, in that order, and survives a relaunch; a filter that is on and not quick shows as a pill whose × turns it off; with no quick filter the bar is Find, Filters and the pills. | Pending | Pending | Not implemented |
| **AC12:** For a pointer press and for Space, with another thread open above and room to scroll, above and no room to scroll, below, and at the end of the list: the row acted on is at the same place on screen after as before, to within one pixel, nothing but the list has scrolled, and at most one thread is open. Where there was no room to scroll, scrolling the list down then shrinks the space above the first row by what was scrolled with no row moving until it is gone, and scrolling back up does not bring it back. | Pending | Pending | Not implemented |
| **AC13:** ⌘J while Discuss shows switches between List and Cards and is remembered as the layout, and ⌘3 opens Discuss in the remembered layout and does not switch it (owner amendment, 2026-12-08; it was ⌘3 that switched); ⌘4 enters Author where it is offered and does nothing where it is not; ⌘5 is unbound. | Pending | Pending | Not implemented |
| **AC14:** A fresh profile, and a profile carried over from a build with two pages, open Discuss in Cards until the reviewer switches. | Pending | Pending | Not implemented |
