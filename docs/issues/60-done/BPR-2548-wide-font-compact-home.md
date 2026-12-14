---
schema: "implement-rfc.card.v1"
id: "BPR-2548"
title: "Wide font: compact Home keeps its input and art budget"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json","origin":"classified under BPR-2540 on 2026-12-07","milestone_plan":{"id":"bpr-2548-wide-home","path":"docs/rfcs/plans/bpr-2548-wide-home/milestone-plan.json"}}
acceptance: [{"criterion":"The two compact Home checks pass on the _wide rows and the plain rows on macOS; qt_home_list_scale_* passes stretched or each failure is classified","outcome":"pass","revision":"5020a8fe1c1971646202c47c5c74030b0fdeaeae","evidence":{"kind":"command","detail":"macOS dev workbench windows at 100, 125, 200 scale, plain and wide, passed. Home list at all three scales and oversized Home passed both plain and with BPR_TEST_FONT_STRETCH=125. Additional wide rendering passed."}},{"criterion":"The owner accepts compact Home at the wide font","outcome":"pass","revision":"5020a8fe1c1971646202c47c5c74030b0fdeaeae","evidence":{"kind":"observation","detail":"Owner accepted compact-home on the frozen build in session f4e6c14907ed453c50b29a1a83f25d9e. See BPR-2548 for decision IDs."}}]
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

## Direct verification and owner review, 2026-12-12

The six plain and wide workbench rows passed at 100, 125 and 200
percent, as did all three Home list scales with and without the 125 percent
stretch and the oversized Home application course. The old 360 px chip
failure recorded in the original resolution no longer reproduces after [[BPR-2599]].

The fresh tests-on build starts signed out. The launch checked both 1000
and 900 px with the platform font stretched to 125 percent. The input kept
focus when the window narrowed. With account setup showing, [[BPR-2206]]
keeps Dif in its 28 px corner. The two standalone workbench views exercise
the landing card itself, showing its 72 px illustration and then hiding
it. Both views are in the review.

The `compact-home` review is ready in
session `f4e6c14907ed453c50b29a1a83f25d9e`, through event 15.
The state lives at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/state`.
The frozen build at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/review-samples-v001.nq6oa2o0` uses
`check-failure-v1` from `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.
No installed agent started. The decisions below supersede the initial review status.

## Owner review on 2026-12-13

Session `f4e6c14907ed453c50b29a1a83f25d9e` returned through event 52.
The reviewed revision was `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.

- Accepted `compact-home` (`b252310e-0b9e-4cfd-b3f8-850703ceb3d0`).
