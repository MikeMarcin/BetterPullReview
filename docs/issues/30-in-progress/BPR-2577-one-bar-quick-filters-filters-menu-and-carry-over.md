---
schema: "implement-rfc.card.v1"
id: "BPR-2577"
title: "One bar: quick filters, the Filters menu and carry-over"
status: "In Progress"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576"]
metadata: {"criteria":["AC06","AC07","AC10","AC11"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0002"}
---

# One bar: quick filters, the Filters menu and carry-over

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC06`, `AC07`, `AC10`, `AC11`.

Stage 2 of the RFC. The merged bar over both layouts: Find, the quick
filters, the Filters menu with pins and Edit Quick Filters…, a pill for each
filter that is on and not quick, Clear filters, the counts line and the
List | Cards switch; two rows when one does not fit. Settings › Reviews &
queue gains Quick filters, built as the Overview chips list is. One
`view_filter_choice` for Discuss (`FoldBots` and `HideBots` become one), the
quick filters decided in the core from the stored setting, and the carry-over
from an older profile. Load `frontend-design:frontend-design` before the Qt
work. The stage ends in the owner's look (AC10, Stage 2).

## Intended verification

Core tests for the merged filter choice, the carry-over and the quick-filter
setting's repair. Qt tests through the composed window for the bar at the
widths, scales and themes of AC07, the Settings list in every open window
and across a relaunch, and the pills. A frozen tests-on build for the
owner's look.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No
implementation revision or passing result has been assigned. Follow the
[plan](../../rfcs/plans/discuss-absorbs-threads-v1/MILESTONES.md).

## Checkpoint, 2026-12-09 (M2, lane `claude/threads-layout-discuss-6303be`)

Stage 2 implemented on the lane after Stage 1 landed on `main` (merge
`a130bef79`). `frontend-design:frontend-design` was loaded before the Qt
work.

- **Core.** `discuss_bar` (`src/core/{include/bpr/core,src}/discuss_bar.*`):
  the eight Discuss filters, the stored quick-filter list with its repair
  (`read_discuss_quick_filters`), pin and move, `plan_discuss_bar` (quick
  faces, pills, Clear filters) and `discuss_bar_rows` (one row or two).
  `view_filter_memory`: one Discuss choice with `HideBots`; an older
  profile's Threads values carry over into Discuss. Settings gain
  `QuickFilters` with its recovery text.
- **Storage.** Workbench settings schema 43 adds `quick_filters`; a v42
  database migrates and keeps it across a relaunch.
- **Qt.** One bar: Find, the quick filters, Filters (menu with checkable
  filters that stay open, a pin gutter and Edit Quick Filters...), a pill
  with a close button for each filter that is on and not quick, Clear
  filters, the counts and the switch. Two rows when the core says one does
  not fit: Find, counts and switch above, the filters below. Settings ›
  Comments › Discuss gains the Quick filters list (drag, Alt+Up/Down, a
  separator between quick and not quick); every open window follows it.

Deviations from the RFC text, for the owner's look and closeout:

- The File filter keeps Only this file and its chooser; Not on a file waits
  for Stage 3 ([[BPR-2578]]).
- The list lives on Settings › Comments in a Discuss group: the RFC's
  Reviews & queue page was renamed before this card.
- The Filters menu shows a count only where the face has one.
- Quick filters are not in the portable settings export.
- Hide bots writes both stored bits so an older build reads it.
- Clear filters shows only while a filter is on.
- On one row Find gives a new pill room (at 1280 wide, 44 px), so the
  Filters button may move left; it never moves right.
- The List column follows [[BPR-2597]] (no zoom).

Only new and Hide resolved keep their words on Discuss's bar (the
mockup's arrangement D); beside the code they stay two icons.

The owner's look (AC10, Stage 2) is pending: attended session
`40dd34e89b32a95a37415757d7489f46` (state
`~/.attended-review-state/bpr-2577-one-bar-v001-2026-12-09/attended-review`,
served over Tailscale), five Accept or Reject questions (one bar, Filters
menu, pills, Settings list, two rows) on the frozen build of `34ffd009a`
at `/Users/jaeger/discuss-one-bar-v002.s2dxgkp9`, fixture `bot-threads-v1`.
