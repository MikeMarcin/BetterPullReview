---
schema: "implement-rfc.card.v1"
id: "BPR-2682"
title: "Author's diff notice uses card C's exact second line"
status: "Ready"
rfcs: []
depends_on: ["BPR-2678"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2682--BPR-2682--e75342ca33a4.json"}
---

# BPR-2682: Author's diff notice uses card C's exact second line

The owner rejected BPR-2678's paraphrase: "That's not the text as the C card showed." Keep row A's look, with a bold headline and a secondary second line, exactly as the C renders show:

- Behind: "This diff is behind your branch." / "This diff shows your branch at 05dfd00. It is now at e688cbf." (short commits)
- GitHub ahead: "GitHub has commits your branch does not." / "Your branch is at bdf0cca. GitHub's is at 24d5ac6."

The renders are `/Users/jaeger/bpr-2677-design-renders/C-card-behind.png` and `C-card-github-ahead.png`. This overrides BPR-2677's "no hashes on the face" rule for this second line.
