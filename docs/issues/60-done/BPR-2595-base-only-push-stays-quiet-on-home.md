---
schema: "implement-rfc.card.v1"
id: "BPR-2595"
title: "A push that only merges the base leaves Home's row quiet"
status: "Done"
rfcs: ["RFC-BPR-0116"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08 (see BPR-2594)","reservation":"docs/issues/_reservations/BPR-2594--BPR-2595--b29ee7c888ff.json","related_cards":["BPR-2594"]}
acceptance: [{"criterion":"The owner decides whether a base-only push needs its own handling on Home (decided: no)","outcome":"pass","revision":"fc57e0327","evidence":{"kind":"observation","detail":"Owner in chat, 2026-12-08: \"Oh I don't care what the new commits are, if I did I would just open the pr\". Mark New Commits Seen from Home (BPR-2594) is the remedy."}}]
---

# BPR-2595: A push that only merges the base leaves Home's row quiet

Home's `HeadMovedSinceMyReview` (`personal_discovery_host.cpp`) compares only
the reviewed commit with the head; discovery fetches no commits or parents.
Proposal: fetch up to N commits since the review (ID, headline, parents), and a
core `base_only_since` walks first parents using `core::merges_base`; anything
else counts as activity. Owner questions: extra GitHub reads per reviewed row on
each refresh; whether conflict-resolving merges count; whether rebases count.

## Resolution

Withdrawn by the owner, 2026-12-08:

> Oh I don't care what the new commits are, if I did I would just open the pr

Marking the row seen from Home ([[BPR-2594]]) is enough.
