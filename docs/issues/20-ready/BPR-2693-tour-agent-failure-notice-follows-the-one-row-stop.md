---
schema: "implement-rfc.card.v1"
id: "BPR-2693"
title: "The tour agent's failure notice follows the one-row stop"
status: "Ready"
rfcs: []
depends_on: ["BPR-2687","BPR-2690"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2693--BPR-2693--65a94953e720.json"}
---

# BPR-2693: The tour agent's failure notice follows the one-row stop

Found by BPR-2690. `qt_review_tour_agent_failure` fails on main ("it sits under the helper's row"). BPR-2687 moved Enhance onto the stop's bottom row, so Enhance now sits below the agent error notice, while the test still expects the notice under it.

Decide where the failure notice belongs on the one-row stop, so it is read next to what failed. Fix the product or the test to match, and rerun the tour Qt rows.
