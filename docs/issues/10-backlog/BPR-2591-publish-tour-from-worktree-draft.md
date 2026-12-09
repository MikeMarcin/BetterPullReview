---
schema: "implement-rfc.card.v1"
id: "BPR-2591"
title: "A pull request opened into its worktree can publish its tour"
status: "Backlog"
rfcs: ["RFC-BPR-0110"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08: \"I don't even see how to publish a tour anymore\"","reservation":"docs/issues/_reservations/BPR-2590--BPR-2591--c8f1a156a9cb.json","related_cards":["BPR-2460","BPR-2507","BPR-2590"]}
acceptance: [{"criterion":"With a pull request opened into its local worktree, Author offers Publish… for its tour, carrying the local tour's stops onto the pull request's tour","outcome":"pending","revision":"2b9ab627d","evidence":{"kind":"observation","detail":"Not started; design call on stops anchored to code the pull request's commits lack."}}]
---

# BPR-2591: A pull request opened into its worktree can publish its tour

Since [[BPR-2460]] and [[BPR-2507]], a pull request opened into its local
worktree shows in Author as a local draft. The draft's tour has no Publish by
design (RFC-BPR-0110 X04), Create Draft PR… is not offered because the pull
request exists, and the pull request's own tour is hidden. So there is no way to
publish. The fix lies in `local_draft_desktop.cpp` (`tour_shown()`) and
`window_tours.cpp` (`carry_local_tour`). Open question: stops anchored to
code the pull request's commits lack.

## Owner decision, 2026-12-09

Attended session `e64a709fb9ded6f26b7834b09b1452bb`: publish the stops on pushed
code and keep the rest local, listed as not published. Owner note: "Warn first
and offer to push."
