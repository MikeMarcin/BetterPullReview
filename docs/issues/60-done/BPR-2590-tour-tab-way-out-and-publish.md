---
schema: "implement-rfc.card.v1"
id: "BPR-2590"
title: "The tour's tab shows Close tour and Publish… on its title row"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2590--BPR-2591--c8f1a156a9cb.json","related_rfcs":["RFC-BPR-0110"],"related_cards":["BPR-2591"]}
acceptance: [{"criterion":"qt_workbench_tour_way_out and the touched tour rows pass","outcome":"pass","revision":"2b9ab627d","evidence":{"kind":"command","detail":"ctest --preset dev: 6 of 6 rows passed (qt_document_tabs_scale_100, qt_workbench_tour_way_out, qt_workbench_window_scale_100, qt_review_tour_publication_working, qt_text_zoom, qt_tour_stop_card_cleanup)."}},{"criterion":"The owner accepts Close tour and Close review tour as clear ways out","outcome":"pass","revision":"2b9ab627d","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}},{"criterion":"The owner accepts Publish… on the title row before Close tour","outcome":"pass","revision":"2b9ab627d","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}}]
---

# BPR-2590: The tour's tab shows Close tour and Publish… on its title row

## Origin

> I have no idea how to exit prepare tour in author mode

> I don't even see how to publish a tour anymore

## Resolution

The tour's tab gets a Close tour button on its title row, and the Pull Request
menu gets Close review tour under Prepare review tour (40a2f2163). Publish…
moves from inside the card to the title row, before Close tour (2b9ab627d). A
pull request opened into its local worktree still cannot publish its tour:
[[BPR-2591]].
