---
schema: "implement-rfc.card.v1"
id: "BPR-2546"
title: "Wide font: the title row and review bar keep their words"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
---

# BPR-2546: Wide font: the title row and review bar keep their words

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md),
from the classification in [[BPR-2540]]. A budget that holds at the macOS
font and fails with the platform font stretched is a layout defect, not a
font to tune around. This family includes the six Windows 0.5.5 failures.

## Defect

The title row's mode names and the review bar's positions, comparison dates
and approve-command words are budgeted to macOS text widths. With the
application font stretched (`BPR_TEST_FONT_STRETCH`, `QFont::setStretch`),
they break at:

| Stretch | Check (`tests/adapters_qt/workbench_window_tests.cpp`) |
|---|---|
| 110% | "the review bar's positions keep their words at 1280" |
| 110% | "the strip states the selected file's position among the actionable files" |
| 110% | "folded, the review bar still names the comparison and its dates" |
| 110% | "at 1460 the review bar names the comparison's dates, the position and \"Approve or comment…\"" |
| 110% | "at 1366 the title row names the pull request whole and the review bar fits the comparison's dates, the position and the approve command's words" |
| 110% | "at 1280 the review bar fits the view controls, the position and the approve command's words, and the title row names the pull request whole" |
| 110% | "at 1280 the review bar reserves each position's four-digit slot, the negative control's precondition" (the former negative-control failure) |
| 115% | "at 1600 every mode keeps its name beside the long repository and title, whole in the tooltip" |
| 125% | "at 1600 every mode keeps its name and key beside the long title" (the six Windows 0.5.5 `qt_workbench_title_row_scale_*` failures) |
| 125% | the full-screen MacBook Pro width check |

Rows that prove it: `qt_workbench_title_row_scale_{100,125,200}_wide` and
`qt_workbench_window_scale_{100,125,200}_wide` (disabled until this card and
its siblings land; re-enable them here). The plain rows keep passing.

## Scope

Size the title row and review bar from the font they are given, not macOS
metrics: what shortens first, in what order, and what stays whole at each
width. Keep the plain rows' budgets. The `_wide` rows pass with
`BPR_TEST_FONT_STRETCH=125` at every scale.

## Acceptance

- The checks above pass on the `_wide` rows and the plain rows on macOS.
- The owner accepts the title row and review bar at the wide font in an
  attended look (AGENTS.md: a frozen tests-on build, one Accept/Reject
  question per criterion).
