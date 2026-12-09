---
schema: "implement-rfc.card.v1"
id: "BPR-2593"
title: "Opening a worktree reads and hashes every file, twice"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"BPR-2592 implementer report, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2592--BPR-2593--a8e8d313b6fc.json","related_cards":["BPR-2592"]}
acceptance: [{"criterion":"Opening a found worktree on a large repository does not read every unchanged file, and does not scan twice","outcome":"pending","revision":"5d6912f8e","evidence":{"kind":"observation","detail":"Not started; needs a decision on trusting Git's index stat data."}}]
---

# BPR-2593: Opening a worktree reads and hashes every file, twice

`scan_working_tree` in `src/application/src/local_draft_discovery.cpp` reads
and hashes every working-tree file, up to 2 GiB, once when the worktree is
first used and again when its draft opens. Skipping unchanged files means
trusting Git's index stat data, which needs a design decision.

## Owner decision, 2026-12-09

Accepted in attended session `e64a709fb9ded6f26b7834b09b1452bb`: trust Git's
index stat data to skip reading files it reports unchanged.
