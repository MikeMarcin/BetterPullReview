---
schema: "implement-rfc.card.v1"
id: "BPR-2687"
title: "A stop's edit controls fit on one row, with Pick new lines in More and no link options"
status: "Ready"
rfcs: []
depends_on: ["BPR-2686"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2687--BPR-2687--c76ad2a19106.json"}
---

# BPR-2687: A stop's edit controls fit on one row, with Pick new lines in More and no link options

Owner verdict on BPR-2686 (rejected):
- Put Pick new lines in the More (…) menu only, not as text on the row.
- Collapse the stop's edit controls into a single row to win back screen space.
- Remove "Link selected lines" and "Unlink the chosen linked code": the owner does not know what they do. Remove the linked-code feature's UI, and decide with evidence whether its model, agent guide and shortcuts go too (Alt+Shift+U "Use selected lines" included).

Screenshots: `/Users/jaeger/bpr-2686-input/rejected.png` and `/Users/jaeger/bpr-2686-input/edit-menu.png`.
