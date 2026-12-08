---
schema: "implement-rfc.card.v1"
id: "BPR-2540"
title: "Wide-font layout rows, and the six Windows title-row failures classified"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC05"]}
acceptance: [{"criterion":"AC05","outcome":"pass","revision":"6f8e62b54","evidence":{"kind":"command","detail":"macOS dev tree. The nine _wide rows (qt_settings_window_scale_{125,150,200}_wide, qt_workbench_title_row_scale_{100,125,200}_wide, qt_workbench_window_scale_{100,125,200}_wide; BPR_TEST_FONT_STRETCH=125 through wide_font_startup.cpp) ran with ctest --preset dev and all nine failed; the plain rows pass. A stretch sweep at 105/110/115/125% over the plain rows classified each failing budget on the card: all layout defects (budgets sized to macOS text), except the negative control, a test artifact over the review bar's dropped positions, now checked first as its own precondition (plain qt_workbench_window_scale_* and qt_workbench_title_row_scale_* 6/6 pass with it). The six Windows 0.5.5 failures ('at 1600 every mode keeps its name and key beside the long title') reproduce at 125% at every scale: a layout defect. Remedies carded as BPR-2546 (title row, review bar), BPR-2547 (Settings), BPR-2548 (compact Home), BPR-2549 (Compose review words, drawer), each ending in an owner look; the nine rows land DISABLED naming their card (ctest shows Not Run (Disabled)), and --profile hostile leaves them out (excluded_disabled; runner tests pass)."}}]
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
| 115% | "negative control: left-aligned text in the reserved counter slot fails the spacing bound" | Test artifact over a layout defect: with the wider font the review bar drops its positions at 1280, so each label is sized to its bare name and the control had no reserved slot to measure. The control now first checks "at 1280 the review bar reserves each position's four-digit slot, the negative control's precondition", which names the real defect (BPR-2546) |
| 125% | "at 1600 every mode keeps its name and key beside the long title"; the full-screen MacBook Pro width; Settings overflow on Home & queue (queue filter row, minimum 418 against 566), Comments, Agents & context | Layout defect |

The six Windows 0.5.5 failures (`qt_workbench_title_row_scale_*` /
window-scale rows on "at 1600 every mode keeps its name and key beside the
long title") reproduce on macOS at 125% at every scale: a layout defect,
the title row's mode-name budget sized to macOS font metrics, not a Windows
font fault.

Remedies (coordinator, 2026-12-07, reserving BPR-2546..2549): [[BPR-2546]] the title row and review bar (with the six Windows failures and the negative control's precondition), [[BPR-2547]] the Settings pages and theme strip, [[BPR-2548]] compact Home, [[BPR-2549]] Compose review's words and the drawer. Each ends in an owner look. The nine `_wide` rows land `DISABLED`, each loop's comment naming its remedy card, and `--profile hostile` leaves disabled rows out (`excluded_disabled` in `selection.json`).

Wider than the nine rows: the first `--profile hostile` run (seed
766395317) stretched every row to 125%, and these plain Qt scale rows
failed with it and pass without it (same seed, time scale 3, two workers):
`qt_workbench_window_scale_*`, `qt_workbench_title_row_scale_*`,
`qt_settings_window_scale_*`, `qt_drawer_surfaces_fit_scale_*`,
`qt_agent_report_summary_scale_*`, `qt_release_maintenance_scale_*`,
`qt_epoch_comparison_scale_*`, `qt_compose_review_entry_scale_{100,200}`,
`qt_profile_data_reset_views_scale_{125,200}`, `qt_home_list_scale_*`,
`qt_review_submission_editor_scale_*`, `qt_drawer_parts_scale_*`,
`qt_commit_filter_view_scale_{100,200}`, and the public-path courses
`application_setup_destination`, `application_open_pull_request_activity`,
`application_home_oversized`, `application_release_maintenance` and
`application_agent_steer_sent`. They have no `_wide` row and are not yet
classified one by one; the same rule calls each a layout defect unless its
check is a test artifact. The Home, Compose review and drawer rows are carried by [[BPR-2548]] and [[BPR-2549]]; `qt_agent_report_summary_scale_*`, `qt_release_maintenance_scale_*`, `qt_epoch_comparison_scale_*`, `qt_profile_data_reset_views_scale_{125,200}`, `qt_commit_filter_view_scale_{100,200}`, `application_setup_destination_public_path`, `application_open_pull_request_activity_public_path`, `application_release_maintenance_public_path` and `application_agent_steer_sent_public_path` have no remedy card yet and are outside AC05's nine rows.
