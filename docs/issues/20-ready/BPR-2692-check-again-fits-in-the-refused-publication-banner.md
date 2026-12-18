---
schema: "implement-rfc.card.v1"
id: "BPR-2692"
title: "Check Again fits in the refused-publication banner"
status: "Ready"
rfcs: []
depends_on: ["BPR-2680"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2692--BPR-2692--18531812cbdd.json"}
---

# BPR-2692: Check Again fits in the refused-publication banner

Found by BPR-2691 on the merged tree: `qt_local_draft_window_native_look` fails because "Check Again" is cut off in the refused-publication case of a local draft with no pull request. BPR-2680 made every publication banner's button row a `wrapping_row`, and its evidence never ran this test.

Fix the row so every button shows at full size at every scale. Rerun the native-look and drawer-fit rows.
