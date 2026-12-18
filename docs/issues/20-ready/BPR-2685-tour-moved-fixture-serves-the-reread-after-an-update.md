---
schema: "implement-rfc.card.v1"
id: "BPR-2685"
title: "The tour-moved fixture serves the reread after an update"
status: "Ready"
rfcs: []
depends_on: ["BPR-2679"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2685--BPR-2685--343bd5cc3a7c.json"}
---

# BPR-2685: The tour-moved fixture serves the reread after an update

Found by BPR-2679. `application_review_tour_publication_moved` times out under seeded jitter (seeds 2679, 41, 1, 7) at "moved: the new tour previews" with "Stop 2 is still being compared with the new head". The `tour-moved-v1` fixture replays recorded reads strictly and refuses the reread that follows an update, so the status bar shows "Refresh failed. Showing the last accepted pull request." (recording failure 15). Live GitHub answers that reread (BPR-Test PR 268). Make the fixture serve it, confirm whether the failure predates BPR-2679, and make the course pass under the hostile profile.
