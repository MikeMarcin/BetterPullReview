---
schema: "implement-rfc.card.v1"
id: "BPR-2174"
title: "My draft reply in a thread reads clearly and keeps normal undo"
status: "Parked"
rfcs: ["RFC-BPR-0127"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2172--BPR-2175--e382f3fed4fa.json", "origin": "owner aside, look v007 of RFC-BPR-0127 (attended session efe2da80b42f60b91e24da153dc8ea5b, handed back 2026-11-14T01:50:15Z)"}
parked_on: "human-review"
acceptance: [{"criterion":"Draft reply renders as a full post","outcome":"pass","revision":"f20420d47dc13413733e158a3b901ac52561de91","evidence":{"kind":"command","detail":"qt_conversation_cards_view and the frozen Local comments composition course exercised the full post, author and state."}},{"criterion":"Edit loads the saved reply and preserves Undo and Redo","outcome":"pass","revision":"f20420d47dc13413733e158a3b901ac52561de91","evidence":{"kind":"command","detail":"The composed course passed on the frozen build and in Debug, including jitter seed 2174 at 125% font stretch. Typing, Undo and Redo were verified after durable save echoes."}},{"criterion":"Owner judges the draft reply in the thread","outcome":"pending","revision":"f20420d47dc13413733e158a3b901ac52561de91","evidence":{"kind":"artifact","detail":"Attended session 9237b5abc66260d31ea67df70b6ca73f, draft-reply-post, ready at cursor 4."}},{"criterion":"Owner judges Undo and Redo while editing","outcome":"pending","revision":"f20420d47dc13413733e158a3b901ac52561de91","evidence":{"kind":"artifact","detail":"Attended session 9237b5abc66260d31ea67df70b6ca73f, draft-reply-undo-redo, ready at cursor 4."}}]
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

## Verification and execution record (2026-12-12)

Integrated on main at `f20420d47dc13413733e158a3b901ac52561de91`. The
thread shows my reply as a full post with its author, draft state and Edit.
Edit opens the saved reply the post represents, including replies promoted
from Local on current threads. Closing and reopening the thread shows the
saved post again. Its editor keeps the platform's Undo and Redo history
through autosave.

On macOS arm64, `qt_conversation_cards_view`,
`application_local_comments_composition_public_path`,
`application_reply_draft_contract` and
`application_review_round_trip_composition_contract` passed. The Local
comments course verified Edit, typing, Undo and Redo against the same draft
after each save, then checked that closing and reopening shows the draft
post again. It also passed with jitter seed 2174, time scale 3, two
contention workers and 125% font stretch. The architecture and composition
source checks, touched-file formatting, test waits and documentation gates
passed.

The frozen tests-on launcher reached `src/engine/renderer.cpp` line 6 in the
`conventional-comments-v1` fixture and passed its Fixture agent check.
The frozen build's registered network-isolated Local comments course also
passed. The runner used its registered command directly because CTest
could not write logs into the sealed build.

Attended session `9237b5abc66260d31ea67df70b6ca73f` is open at
`/Users/jaeger/.attended-review-state/bpr-2174-2026-12-12.BK65OueV/state`.
Both questions are ready at cursor 4. `draft-reply-post` asks how the saved
reply reads in the thread. `draft-reply-undo-redo` asks how Edit, Undo and
Redo feel in use. Both owner decisions are pending.
