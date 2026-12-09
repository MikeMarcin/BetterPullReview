---
schema: "implement-rfc.card.v1"
id: "BPR-2577"
title: "One bar: quick filters, the Filters menu and carry-over"
status: "Done"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576"]
metadata: {"criteria":["AC06","AC07","AC10","AC11"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0002"}
acceptance: [{"criterion":"AC06","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"core_view_filter_memory (carry-over), qt_view_filter_memory_window (a window already open keeps its own), sqlite_view_filter_memory_store pass"}},{"criterion":"AC07","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"qt_view_filter_memory_window (1600 to 640), application_discuss_one_page_public_path_scale_{100,200} and once at 1.25x in four themes, qt_github_conversation_panel, core_discuss_bar pass; bpr-2577-two-rows accepted"}},{"criterion":"AC10","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"observation","detail":"all five Stage 2 questions accepted (session 40dd34e89b32a95a37415757d7489f46) on the frozen build of 34ffd009a"}},{"criterion":"AC11","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"qt_view_filter_memory_window (every open window, order, pills, no quick filter), sqlite_workbench_settings_storage (relaunch), core_discuss_bar pass; settings-list and pills accepted"}}]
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

## The owner's look, 2026-12-09 (session `40dd34e8…`)

Handed back at event 21. The owner accepted all five questions on the
frozen build of `34ffd009a`, with no notes:

- `bpr-2577-one-bar`: accepted (decision `94359bc4`).
- `bpr-2577-filters-menu`: accepted (decision `369e8295`).
- `bpr-2577-pills`: accepted (decision `1af3b0e1`).
- `bpr-2577-settings-list`: accepted (decision `b5e708d3`).
- `bpr-2577-two-rows`: accepted (decision `dfd1c366`).

Released: protection with `resume-development --all` (event 22); the review
host (pids 14109 and 14141) stopped; the root
`/Users/jaeger/discuss-one-bar-v002.s2dxgkp9` removed with the freeze
tool's `remove`.

The deviations listed in the checkpoint above stand as the owner accepted
them on this build; [[BPR-2579]]'s closeout carries them into the governing
text.

## Criteria, judged at close

Each criterion of this card against RFC-BPR-0146. "Look" names the owner's
accepted question; "tests" the automated evidence, re-run on the lane after
`main` was merged in (see Verification at close).

| Criterion | Evidence | Result |
|---|---|---|
| AC06 | `core_view_filter_memory` (`test_carry_over`: Discuss's remembered filters kept, Threads' taken where Discuss has none, Hide bots from Threads' bot filter); `qt_view_filter_memory_window` ("a window already open keeps its own"); `sqlite_view_filter_memory_store` | met |
| AC07 | `qt_view_filter_memory_window` (one row at 1600, two at 900; every chip whole, at its own width and named on or off at 1440, 1280, 1100, 820, 760, 700 and 640); `application_discuss_one_page_public_path_scale_{100,200}` (the bar in light, dark and both high-contrast themes at 1440, 1100 and 820), and the same course run once at `QT_SCALE_FACTOR=1.25`; `qt_github_conversation_panel` (tooltips and accessible names); `core_discuss_bar` (`discuss_bar_rows`). Look `bpr-2577-two-rows` | met |
| AC10 | Stage 2: all five questions accepted on a tests-on build of `bot-threads-v1` | met |
| AC11 | `qt_view_filter_memory_window` (`test_quick_filters_are_the_profiles_in_every_window`: tick, untick and order reach every open window's bar; the pill and its ×; no quick filter leaves Find, Filters and the pills); `sqlite_workbench_settings_storage` (schema 43 keeps the list across a relaunch); `core_discuss_bar` (repair, pin, move). Looks `bpr-2577-settings-list`, `bpr-2577-pills` | met |

## Verification at close

On the lane after `main` (`d48a821e0`) was merged in (`e84487be0`), with
`qt_view_filter_memory_window`'s width check extended down to 640 for AC07.
A focused dev build of the Discuss targets (exit 0), then
`core_discuss_bar`, `core_view_filter_memory`, `qt_view_filter_memory_window`,
`qt_github_conversation_panel`, `sqlite_workbench_settings_storage`,
`sqlite_view_filter_memory_store`, `application_view_filter_memory_host`,
`application_discuss_busy_public_path`, `application_discuss_top_public_path`
and `application_discuss_one_page_public_path_{scale_100,scale_200,macos_style}`
passed (12 of 12); `discuss_one_page_public_path` run once more at
`QT_SCALE_FACTOR=1.25` passed; `architecture_boundaries` and
`python3 scripts/verify_documentation.py --root .` passed.

Known and left alone: `qt_profiles_settings_panel` fails on its own, outside
this card; `application_discuss_one_page_public_path_scale_200` is
intermittent (a 2 px width difference in Only new) and passed in this run.
