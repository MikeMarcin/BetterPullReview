---
schema: "implement-rfc.card.v1"
id: "BPR-2548"
title: "Wide font: compact Home keeps its input and art budget"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
---

# BPR-2548: Wide font: compact Home keeps its input and art budget

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md),
from the classification in [[BPR-2540]].

## Defect

At 110% stretch two compact Home checks in
`tests/adapters_qt/workbench_window_tests.cpp` fail:

- "compact Home hides art while retaining the input and its focus"
- "compact Home does not decode art that has no presentation space"

The compact Home threshold assumes macOS text heights and widths. The
first `--profile hostile` run, which stretched every row to 125%, also failed
`qt_home_list_scale_{100,125,200}` and
`application_home_oversized_public_path`, which pass unstretched; classify
those here too.

Rows that prove it: `qt_workbench_window_scale_{100,125,200}_wide` (disabled
until BPR-2546 to BPR-2549 land), and `qt_home_list_scale_*` run with
`BPR_TEST_FONT_STRETCH=125`.

## Scope

Decide compact Home from the space the given font needs, so the input keeps
its focus and art is neither shown nor decoded without room.

## Acceptance

- The two checks pass on the `_wide` rows and the plain rows on macOS;
  `qt_home_list_scale_*` passes with the stretch or each failure is
  classified on this card.
- The owner accepts compact Home at the wide font in an attended look.
