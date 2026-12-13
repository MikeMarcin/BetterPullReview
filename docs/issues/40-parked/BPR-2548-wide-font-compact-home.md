---
schema: "implement-rfc.card.v1"
id: "BPR-2548"
title: "Wide font: compact Home keeps its input and art budget"
status: "Parked"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
parked_on: "human-review"
metadata: {"reservation":"docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json","origin":"classified under BPR-2540 on 2026-12-07","milestone_plan":{"id":"bpr-2548-wide-home","path":"docs/rfcs/plans/bpr-2548-wide-home/milestone-plan.json"}}
acceptance: [{"criterion": "The two compact Home checks pass on the _wide rows and the plain rows on macOS; qt_home_list_scale_* passes stretched or each failure is classified", "outcome": "pass", "revision": "36faf7419", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-09, ctest --preset dev: qt_workbench_window_scale_{100,125,200} and their _wide rows (enabled by BPR-2549) 6/6 pass, holding 'compact Home does not decode art that has no presentation space', 'Home compacts the illustration before its input controls' and 'compact Home hides art while retaining the input and its focus'. With BPR_TEST_FONT_STRETCH=125: application_home_oversized_public_path passes; qt_home_list_scale_{100,125,200} fail one check each, classified under Resolution."}}, {"criterion": "The owner accepts compact Home at the wide font", "outcome": "pending", "revision": "36faf7419", "evidence": {"kind": "observation", "detail": "Waiting on an attended look (frozen tests-on build at BPR_TEST_FONT_STRETCH=125, Home at 900 and 1000 wide), prepared by the coordinator."}}]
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

## Resolution (2026-12-09)

Compact Home's thresholds were never the defect. With the font stretched,
the window's floor rose to the fully yielded review bar (1105 px at 125%,
BPR-1255), and Home kept that floor though it shows no review bar, so a
window asked for 900 or 1000 stayed 1105 wide and Home never compacted.
`apply_review_bar_width` now raises the floor only for a review bar the
window shows (`isVisibleTo`); on Home the floor is the platform's, and
opening a pull request widens the window to the bar, as a raised floor
already did. At the platform's font the yielded bar is under the platform
floor, so nothing changes there.

Classified, not fixed here: `qt_home_list_scale_{100,125,200}` with
`BPR_TEST_FONT_STRETCH=125` fail one check, "the chip leaves the reason word
and the facts their own place (360 wide)": a layout defect, the Home row's
chip and facts budgeted to macOS text at a 360 px row, the same family. It
needs its own card (the row's yield order is a design choice).
`application_home_oversized_public_path` passes stretched.
