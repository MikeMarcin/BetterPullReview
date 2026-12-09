---
schema: "implement-rfc.card.v1"
id: "BPR-2588"
title: "Change-run buttons are offered on Windows where they always refuse"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"origin":"BPR-2586 implementer report, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2587--BPR-2588--a3624f79cce1.json","related_rfcs":["RFC-BPR-0114","RFC-BPR-0115"],"related_cards":["BPR-2586"]}
acceptance: [{"criterion":"On Windows, Fix and the other change-run commands are hidden or say plainly why they cannot run, as RFC-BPR-0114 does for Commit and Push","outcome":"pending","revision":"4b505daec","evidence":{"kind":"observation","detail":"Not started."}}]
---

# BPR-2588: Change-run buttons are offered on Windows where they always refuse

The author's Git runs only on macOS and Linux, so on Windows every change run
fails with "The worktree could not be read, so nothing ran." RFC-BPR-0114 hides
Commit and Push where that Git cannot run; RFC-BPR-0115 has no matching rule.
Hide the commands or reword the refusal, and record the rule in RFC-BPR-0115.
