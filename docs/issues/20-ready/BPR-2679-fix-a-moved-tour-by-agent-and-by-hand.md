---
schema: "implement-rfc.card.v1"
id: "BPR-2679"
title: "Fix a moved tour by agent or by hand, with a safe trash"
status: "Ready"
rfcs: []
depends_on: ["BPR-2676"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json"}
---

# BPR-2679: Fix a moved tour by agent or by hand, with a safe trash

Owner verdicts on BPR-2676:
- Pick new lines dropped the owner on a plain diff with no guidance on what to do next. Make picking a stop's new lines self-explanatory.
- There is no agentic way to fix up a moved tour, which is what the owner wants most of the time: one action that has the agent re-anchor and rewrite the affected stops, shown as a reviewable proposal.
- The trash should sit in a consistent place on every stop, so deleting several needs no hunting.
- Delete should ask for confirmation; Shift bypasses the confirmation.
- The update-publishes look could not be judged through the fixture: give the owner a way to check it, e.g. a live `freeze --live` course on BPR-Test.
