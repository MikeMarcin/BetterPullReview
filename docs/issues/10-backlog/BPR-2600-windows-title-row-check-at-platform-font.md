---
schema: "implement-rfc.card.v1"
id: "BPR-2600"
title: "Windows: title row keeps mode names and keys at 1600 with the platform font"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2599--BPR-2600--b61d28453be9.json","origin":"BPR-2546 implementer report, 2026-12-09"}
acceptance: [{"criterion":"The Windows 0.5.5 title-row and review-bar failures pass on a Windows run, with the check widened by the platform font's measured width or the fold order accepted","outcome":"pending","revision":"3a01fc72f","evidence":{"kind":"observation","detail":"Not started."}}]
---

# BPR-2600: Windows title row check at the platform font

BPR-2546's font_width helper widens only for the test stretch, so on Windows
the 1600 px check still runs with the wider Ctrl+1 keys. Run it on Windows and
either widen by the measured platform font or fold the keys first.
