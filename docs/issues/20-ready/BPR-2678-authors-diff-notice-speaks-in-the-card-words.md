---
schema: "implement-rfc.card.v1"
id: "BPR-2678"
title: "Author's diff notice keeps row A's look with card C's words"
status: "Ready"
rfcs: []
depends_on: ["BPR-2677"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json"}
---

# BPR-2678: Author's diff notice keeps row A's look with card C's words

Owner verdict on BPR-2677: keep candidate A (one row over the code, amber, one native button) but use candidate C's phrasing for the behind and GitHub-ahead notices. The C wording is in the BPR-2677 renders `C-card-behind.png` and `C-card-github-ahead.png` and in the candidate builder. Change only the words `author_source_words_of` writes (and the tests and contract that quote them); do not bring back hashes on the face of the row.
