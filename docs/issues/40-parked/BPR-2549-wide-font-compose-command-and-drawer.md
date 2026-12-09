---
schema: "implement-rfc.card.v1"
id: "BPR-2549"
title: "Wide font: Compose review's words and the drawer width"
status: "Parked"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
parked_on: "human-review"
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
acceptance: [{"criterion": "The Compose review and drawer checks pass on the _wide rows and the plain rows on macOS; the additional rows pass stretched or each failure is classified", "outcome": "pass", "revision": "f89ac8831 + the BPR-2549 commit", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-09, ctest --preset dev: qt_workbench_window_scale_{100,125,200} and _wide (enabled here) 6/6 pass, holding the three Compose review checks, 'a splitter drag resizes the drawer', 'the resized width is the width the drawer reopens at' and 'a resized drawer reports exactly the width the host must persist'; qt_compose_review_entry_scale_{100,200} pass plain and with BPR_TEST_FONT_STRETCH=125. The other stretched rows fail and are classified under Resolution."}}, {"criterion": "The owner accepts the Compose review command and the drawer at the wide font", "outcome": "pending", "revision": "f89ac8831 + the BPR-2549 commit", "evidence": {"kind": "observation", "detail": "Waiting on an attended look (frozen tests-on build at BPR_TEST_FONT_STRETCH=125), prepared by the coordinator."}}]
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

## Resolution (2026-12-09)

No product change. Compose review's words already step down by measured
width ("Approve or comment…", then "Approve…", then the pencil; BPR-1700),
and the splitter already keeps the centre's content minimum, which grows
with the font (240 px to 305 px at 125%). The checks' windows (1600 for the
words, 1280 for the drawer drag to 400 and the persisted 380) are macOS
budgets; they now take `font_width` (see [[BPR-2546]]), which leaves the
plain rows' widths exact. With the last of the four cards in, the
`qt_workbench_window_scale_*_wide` rows are enabled.

Classified, not fixed here (each a layout defect: a fixed drawer or row
width budgeted to macOS text, the same family), with
`BPR_TEST_FONT_STRETCH=125`:

- `qt_compose_review_entry_scale_{100,200}`: pass.
- `qt_review_submission_editor_scale_*`: "a selected row draws no words
  before its chevron".
- `qt_drawer_parts_scale_*`: "at 375 pixels the tools share the tab row",
  "a drag past 260 stops at 260", "the rail brings it back at the width it
  had".
- `qt_drawer_surfaces_fit_scale_*`: "the Agent tab never pans sideways light
  at 280 (restored)".

Each needs its own card; none is in the `_wide` rows.
