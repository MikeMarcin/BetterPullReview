---
schema: "implement-rfc.card.v1"
id: "BPR-2540"
title: "Wide-font layout rows, and the six Windows title-row failures classified"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC05"]}
---

# BPR-2540: Wide-font layout rows, and the six Windows title-row failures classified

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Add `_wide` variants of the title-row, settings and window-scale rows in `tests/adapters_qt/CMakeLists.txt` that stretch the platform application font (`QFont::setStretch`, owner decision 2, 2026-12-07; no font binary). The macOS rows stay. Classify every failing `_wide` row and the six Windows `qt_workbench_title_row_scale_*` failures from 0.5.5 as a layout defect or otherwise; a classification that needs the owner's look stops at that boundary.

## Acceptance

- **AC05:** the `_wide` rows run on macOS and pass or fail with a classified layout defect per failing row; the six Windows title-row failures are classified.

## Progress (2026-12-07, macOS dev tree)

Nine `_wide` rows (settings 125/150/200, title row 100/125/200, window
100/125/200) at `BPR_TEST_FONT_STRETCH=125`: all nine fail; the macOS rows
pass. A stretch sweep over the plain rows (each `expect` made non-fatal for
the sweep only, a temporary edit since removed) gives the first stretch at
which each budget breaks:

| Stretch | Newly failing budget | Classification |
|---|---|---|
| 105% | Settings sideways scrolling: Review page cards (Finish review, Opening, Reading behaviour; 4 px over) and the Appearance theme preview strip (10 px) | Layout defect: fixed card and strip minimums sized to macOS text |
| 110% | Review-bar and title-row word budgets at 1280, 1366 and 1460; the strip's file position; folded review bar naming the comparison; compact Home art (2 checks) | Layout defect: the review bar and title row hold word budgets that only macOS metrics meet |
| 115% | Mode names beside a long repository at 1600; "Approve or comment…" and its narrowing to "Approve…"; drawer splitter drag and reopened width | Layout defect, except the negative control below |
| 115% | "negative control: left-aligned text in the reserved counter slot fails the spacing bound" | Test artifact, not a layout defect: the control's 12 px gap assumes macOS text width, so wider text makes the deliberately bad layout pass the bound it must fail |
| 125% | "at 1600 every mode keeps its name and key beside the long title"; the full-screen MacBook Pro width; Settings overflow on Home & queue (queue filter row, minimum 418 against 566), Comments, Agents & context | Layout defect |

The six Windows 0.5.5 failures (`qt_workbench_title_row_scale_*` /
window-scale rows on "at 1600 every mode keeps its name and key beside the
long title") reproduce on macOS at 125% at every scale: a layout defect,
the title row's mode-name budget sized to macOS font metrics, not a Windows
font fault.

Pending the owner: the remedy for these defects (title row, review bar,
Settings and Home layout, which is visual work needing looks) or follow-up
cards; and whether the failing `_wide` rows land now (main's suite would
fail nine rows) or land disabled with a reason until the remedy.
