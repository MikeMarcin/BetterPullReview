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
