---
schema: "implement-rfc.card.v1"
id: "BPR-2692"
title: "Check Again fits in the refused-publication banner"
status: "Done"
rfcs: []
depends_on: ["BPR-2680"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2692--BPR-2692--18531812cbdd.json", "frontend_design": "frontend-design:frontend-design loaded before the layout was changed", "attended": "none: a regression fix restoring BPR-2680's accepted look; no new look to judge"}
acceptance: [{"criterion": "AC1: every button of the refused-publication banner on a local draft with no pull request is drawn whole under the native style", "outcome": "pass", "revision": "eb3970496", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_draft_window_native_look$'", "detail": "Failed before the fix (cut control in publish-steps-refused: tourBannerPreviewAgain \"Check Again\" paints 0,5 to 105,25 in QWidget, which is 281 by 23); passes after."}}, {"criterion": "AC2: the row still wraps inside the drawer at every scale, and what shares wrapping_row still passes", "outcome": "pass", "revision": "eb3970496", "evidence": {"kind": "command", "command": "ctest --preset dev -R 'qt_local_draft_window|qt_drawer_surfaces_fit_scale_|qt_tour_head_update_view|qt_review_tour_publication_working|test_waits_contract|native_look'", "detail": "14 of 14 pass (drawer fit at 100, 125 and 200; every native-look row)."}}, {"criterion": "AC3: the format and documentation gates pass", "outcome": "pass", "revision": "eb3970496", "evidence": {"kind": "command", "command": "_coding-standard/scripts/format_check.py on wrapping_row.cpp and .hpp; PYTHONPATH=<main checkout>/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "Formatting check passed (clang-format 22.1.8). DOCUMENTATION_OK."}}]
---

# BPR-2692: Check Again fits in the refused-publication banner

Found by BPR-2691 on the merged tree: `qt_local_draft_window_native_look` fails because "Check Again" is cut off in the refused-publication case of a local draft with no pull request. BPR-2680 made every publication banner's button row a `wrapping_row`, and its evidence never ran this test.

Fix the row so every button shows at full size at every scale. Rerun the native-look and drawer-fit rows.

## Root cause

BPR-2680 replaced the banner's `QHBoxLayout` of remedies with a
`detail::wrapping_row`. On macOS a box layout widens its own margins to what
an edge widget paints outside its layout-item rect: the macOS style lays a
push button out by its bezel and paints its shadow below it. `wrapping_row`
used its contents margins as given, so the banner's actions widget was the
button's layout height plus its 3-pixel top margin (23 pixels), and the
native "Check Again" (the `preview_again` remedy the checklist renames) was
cut at the bottom. Fusion's two rects are the same, so offscreen courses and
BPR-2680's evidence never saw it.

## What changed

`src/adapters/qt/src/wrapping_row.cpp`: the row's effective margins are its
contents margins widened to the largest overhang of any shown widget item
(the widget's geometry against the item's layout rect), and its size hint,
minimum size, height for width and placement use them. The buttons keep
their full size; the row still wraps rather than squeezing them. Under
Fusion the overhang is zero and no layout moves.

## Verification

- Before: `ctest --preset dev -R '^qt_local_draft_window_native_look$'`
  failed with the cut control above. After: passes.
- `ctest --preset dev -R 'qt_local_draft_window|qt_drawer_surfaces_fit_scale_|qt_tour_head_update_view|qt_review_tour_publication_working|test_waits_contract|native_look'`:
  14 of 14 pass, rerun on the lane with main merged.
- Format check (clang-format 22.1.8) and the documentation gate pass.

