---
schema: "implement-rfc.card.v1"
id: "BPR-2596"
title: "Home shows pull requests assigned to me"
status: "Parked"
rfcs: ["RFC-BPR-0066"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
parked_on: "human-review"
metadata: {"origin":"Owner in chat, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2596--BPR-2596--6b407eb4e828.json","related_cards":["BPR-2594"]}
acceptance: [{"criterion":"Discovery finds pull requests assigned to me by another login, including a bot; authored-and-assigned and assigned-and-requested each show once by the core's precedence; schema 12 upgrades","outcome":"pass","revision":"2abc1814b","evidence":{"kind":"command","detail":"ctest --preset dev home|discovery|queue|personal|landing|enrollment|attention rows: 55 of 55 before the rebase; after it the only failures were the Home row menu rows, fixed on main by the next commit. Live search shape checked on BPR-Test PR #202 (closed)."}},{"criterion":"The owner accepts assigned pull requests in My pull requests, the sentence 'Assigned to me.' and 'No reviewer'","outcome":"pending","revision":"2abc1814b","evidence":{"kind":"observation","detail":"No frozen build: freeze_attended_build.py cannot open --attended-home-look. The owner can judge on the live app."}}]
---

# BPR-2596: Home shows pull requests assigned to me

## Origin

> There are PRs that were uploaded by a bot but assigned to me. They don't show up on home at all. Assigned to me should either be its own section or included in my PRs

## Resolution

2abc1814b adds a third personal search, `assignee:LOGIN -author:LOGIN`, and
folds its rows into My pull requests (or Waiting on others) through
`queue_membership::responsible()`. Authored wins; a direct review request keeps
the row in Needs me. One extra search per refresh per ten saved repositories.
