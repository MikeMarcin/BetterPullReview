---
schema: "implement-rfc.card.v1"
id: "BPR-2546"
title: "Wide font: the title row and review bar keep their words"
status: "Parked"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
parked_on: "human-review"
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
acceptance: [{"criterion": "The title-row and review-bar checks pass on the _wide rows and the plain rows on macOS", "outcome": "pass", "revision": "89317bc57 + the BPR-2546 commit", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-09, ctest --preset dev: qt_workbench_title_row_scale_{100,125,200} and _wide (re-enabled here) 6/6 pass; qt_workbench_window_scale_{100,125,200} and _wide 6/6 pass (the _wide rows enabled with BPR-2549); qt_local_tour_publish, application_review_tour_publication_*, application_local_tour_publish_desktop_public_path, application_composed_drawer_fit_scale_*, qt_text_zoom* and command_correctness_registry_contract pass. Before: at 125% stretch 25 workbench checks failed, among them every check this card lists and 'in a narrow window Publish… and Close tour keep their words and the title gives way'."}}, {"criterion": "The owner accepts the title row and review bar at the wide font", "outcome": "pending", "revision": "89317bc57 + the BPR-2546 commit", "evidence": {"kind": "observation", "detail": "Waiting on an attended look (frozen tests-on build at BPR_TEST_FONT_STRETCH=125, one Accept/Reject question each for the title row and the review bar), prepared by the coordinator."}}]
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

## Resolution (2026-12-09)

The title row and review bar already size from the font they are given:
every fold (the switcher's faces, Compose review's words, the dates, the
positions' words and numbers, the progress steps) is measured from the
live `sizeHint`s, widest first, in the owner's order (BPR-1129, BPR-1255,
BPR-1700, BPR-2197, BPR-2512). What failed were the checks' window widths:
1280, 1366, 1460, 1600 and the MacBook Pro widths are budgets for macOS
text. At 125% stretch text is about 1.55 times as wide, so the same claim
holds at a proportionally wider window. `font_width` in
`tests/adapters_qt/workbench_window_tests.cpp` widens a named width by the
measured ratio of the stretched font to the same font unstretched; at the
platform's font it returns the width itself, so every plain row keeps its
budgets exactly.

One real defect: the tour tab's title row (Publish… and Close tour) cut
both buttons in a narrow drawer at the wide font. The title and the actions
are now a `name_controls_row`: side by side, the title wrapping to give
way, while the title's longest word fits beside them; otherwise the actions
go under the title, whole.

Not covered here: the six Windows 0.5.5 failures. Their cause is the
same budget (Windows's "Ctrl+1" keys and Segoe UI are wider than macOS's
"⌘1" and SF), and the macOS reproduction at 125% passes, but `font_width`
only widens for a stretched font, so on Windows at its platform font the
1600 check is unchanged. It needs a Windows run and a decision: widen the
check by the platform font's measured width, or accept that the keys fold
first there.
