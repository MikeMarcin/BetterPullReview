---
schema: "implement-rfc.card.v1"
id: "BPR-2549"
title: "Wide font: Compose review's words and the drawer width"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
---

# BPR-2549: Wide font: Compose review's words and the drawer width

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md),
from the classification in [[BPR-2540]].

## Defect

At 115% stretch these checks in `tests/adapters_qt/workbench_window_tests.cpp`
fail:

- "with no review in progress Compose review reads \"Approve or comment…\" beside its pencil"
- "with nothing pending again it says Approve or comment again"
- "narrowing, the words go to \"Approve…\" and then to the pencil, each once, and nothing folds at any width"
- "a splitter drag resizes the drawer"
- "the resized width is the width the drawer reopens at"

The command's word steps and the drawer's minimum width are budgeted to
macOS text. The first `--profile hostile` run (every row at 125%) also failed
`qt_compose_review_entry_scale_{100,200}`,
`qt_review_submission_editor_scale_*`, `qt_drawer_parts_scale_*` and
`qt_drawer_surfaces_fit_scale_*`, which pass unstretched; classify those
here too.

Rows that prove it: `qt_workbench_window_scale_{100,125,200}_wide` (disabled
until BPR-2546 to BPR-2549 land), and the rows above run with
`BPR_TEST_FONT_STRETCH=125`.

## Scope

Step Compose review's words down by the font it is given, and let the
drawer's minimum and splitter follow its content at the wide font.

## Acceptance

- The checks pass on the `_wide` rows and the plain rows on macOS; the
  additional rows pass stretched or each failure is classified here.
- The owner accepts the Compose review command and the drawer at the wide
  font in an attended look.
