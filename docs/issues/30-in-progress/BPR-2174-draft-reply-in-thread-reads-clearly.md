---
schema: "implement-rfc.card.v1"
id: "BPR-2174"
title: "My draft reply in a thread reads clearly and keeps normal undo"
status: "In Progress"
rfcs: ["RFC-BPR-0127"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2172--BPR-2175--e382f3fed4fa.json", "origin": "owner aside, look v007 of RFC-BPR-0127 (attended session efe2da80b42f60b91e24da153dc8ea5b, handed back 2026-11-14T01:50:15Z)"}
---

# BPR-2174: My draft reply in a thread reads clearly and keeps normal undo

The owner, aside on `finish-review-local-line` (Accept), with a screenshot of line 6's thread ([image](../../verification/RFC-BPR-0127-v007-asides/draft-reply.png)):

> Aside: i'm really confused at what i'm looking at here, why is this draft reply minimized like that? It also desn't seem to respect normal undo/redo rules. Draft reply seems very funky.

The thread's Reply field shows my draft reply folded ("Draft reply" and its first words, elided) with the state control beside it (RFC-BPR-0127, look v003 rework).

## Outcome

My draft reply in a thread reads as my comment: its words shown as a post would show them, in the thread, with its state; it is not a folded field. Undo and redo in its editor follow the platform's rules (typing, then Undo, restores the text; Redo restores it again; nothing a save or reload does is in the undo stack). Owner look on a frozen build with a draft reply in a thread.


## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The reply draft is still folded: conversation_open_card.cpp:1968-1970 ('Draft reply ' lead).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Progress 2026-12-07 (stopped at the owner's request)

Done at 2e78b3f89: the draft reply is drawn as my post in the thread (author, "Draft reply" in place of the local tag, the words as a post shows them), with its state toggle and an Edit button under it. `qt_conversation_cards_view` covers it (`test_a_draft_reply_reads_as_my_post`: post, Edit, undo/redo in the reply editor across saves and echoes); `application_local_comments_composition_public_path` checks the post.

Remaining:

- In the composed application, Edit on a draft reply made with Make draft opens an empty Reply field: `begin_thread_bound_reply` (src/app/src/github_application/window_review_drafts.cpp) returns early on the editor's still-held thread reply draft, so the draft reply's words never load. A composed undo/redo check (typing, Undo, Redo, saves) was written and failed there at "Edit opens the draft reply's words in the Reply field" (editor empty, no shown draft); it was withdrawn rather than committed failing. Fix the held-draft early return (src/app: reseal the digests in tests/end_to_end/application_review_round_trip_composition_contract.cmake), then restore the check.
- Then the owner look: a frozen build on a fixture with a draft reply in a thread, one candidate for "reads as my comment" and one for undo/redo.

## Coordinator note (2026-12-07)

The drawn-as-my-post change (`2e78b3f89` on the lane branch
`worktree-agent-a7e9e4062672f3e08`, kept as tag `keep/bpr-2174-draft-reply`)
was **not landed on main**: in the full app its Edit opened an empty Reply
field (`begin_thread_bound_reply` returns early while the editor holds the
earlier thread reply draft). Main still shows the folded "Draft reply"
field. Next round: re-apply that change together with the Edit fix and the
end-to-end undo/redo check. Revisions named above for this card refer to
the lane branch, not main.
