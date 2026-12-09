---
schema: "implement-rfc.card.v1"
id: "BPR-2594"
title: "Home's row menu marks a pull request's new commits seen"
status: "Done"
rfcs: ["RFC-BPR-0116"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2594--BPR-2595--b29ee7c888ff.json","related_cards":["BPR-2217","BPR-2595"]}
acceptance: [{"criterion":"qt_workbench_open_review_from_home, qt_keyboard_shortcuts and qt_home_list rows pass","outcome":"pass","revision":"fc57e0327","evidence":{"kind":"command","detail":"ctest --preset dev: the open-review-from-home and keyboard rows pass after the rebase; test_mark_seen_from_home_rows covers hidden, shown, pressed and the key."}},{"criterion":"The owner accepts Mark New Commits Seen in the row menu before Ignore","outcome":"pass","revision":"fc57e0327","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}},{"criterion":"The owner accepts ⇧⌘U on a selected row","outcome":"pass","revision":"fc57e0327","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}}]
---

# BPR-2594: Home's row menu marks a pull request's new commits seen

## Origin

> Let me mark a pr seen from home too. Right now I'm getting spammed by PRs I've reviewed that get new minor commits I don't care about like merge base.

## Resolution

fc57e0327 adds Mark New Commits Seen to a Home row's menu, before Ignore, shown
only where the core offers Seen, and ⇧⌘U on the selected row. Both send the same
Seen intent as the review's command. Rows keep no Seen hover button (BPR-2217).
Base-only pushes: [[BPR-2595]].
