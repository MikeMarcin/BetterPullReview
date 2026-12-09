---
schema: "implement-rfc.card.v1"
id: "BPR-2592"
title: "The author's found worktree opens in one press, fast, on This update, compared with GitHub"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2592--BPR-2593--a8e8d313b6fc.json","related_cards":["BPR-2591","BPR-2593"]}
acceptance: [{"criterion":"Focused rows pass: architecture_boundaries, composition contract, core_author_worktree, local_changes, author_worktree, qt_workbench_window_scale_100, qt_local_draft_window, and the author worktree, address feedback and local draft author public paths","outcome":"pass","revision":"5d6912f8e","evidence":{"kind":"command","detail":"ctest --preset dev: 10 of 10 on the rebased tip; 26 of 26 local_draft|local_changes|author_worktree|address_feedback rows before the rebase. Click to listed on a 310-file fixture PR: 12.1 s before, 1.9 s after."}},{"criterion":"The owner accepts one press on Use Found Worktree with no dialog","outcome":"pass","revision":"5d6912f8e","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}},{"criterion":"The owner accepts the left drawer on This update or Files, never Search","outcome":"pass","revision":"5d6912f8e","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}},{"criterion":"The owner accepts the automatic compare with GitHub","outcome":"pass","revision":"5d6912f8e","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}},{"criterion":"The owner finds the load fast enough on a real repository","outcome":"pass","revision":"5d6912f8e","evidence":{"kind":"observation","detail":"Owner accepted in attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09."}}]
---

# BPR-2592: The author's found worktree opens in one press, fast, on This update, compared with GitHub

## Origin

> The author experience is still bad, it finds my worktree but then it's a bunch of clicks to use it and then slow to load and then the left drawer defaults to search for some reason

> Even compare with GitHub is a manual step there I dunno why it doesn't just do it

## Resolution

- 29ed8e064: Author brings its wanted left tab forward before hiding the others, so Qt no longer falls onto Search.
- 237cd196a: blobs are read with one `cat-file --batch-check` and one `--batch` instead of two or three Git runs each.
- 09c7ef680: the only worktree found is used on one press of Use Found Worktree.
- 5d6912f8e: a pull request's worktree draft compares with GitHub on its own (RFC-BPR-0114 amended).

Whole-tree hashing remains: [[BPR-2593]].
