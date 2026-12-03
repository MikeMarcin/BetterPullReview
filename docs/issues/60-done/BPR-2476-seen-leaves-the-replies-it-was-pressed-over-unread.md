---
schema: "implement-rfc.card.v1"
id: "BPR-2476"
title: "Seen leaves the replies it was pressed over unread, so an approval I marked Seen stays in Needs me saying \"1 new comment\""
status: "Done"
rfcs: []
depends_on: []
acceptance: [{"criterion": "BPR-2476:seen-reads-comments", "outcome": "pass", "revision": "6cf8d6b98", "evidence": {"kind": "command", "detail": "approved, new commits, an author's comment read then edited (Home: 1 new comment); Seen reads every comment (Discuss 0 new) and the row moves to Following with no comment clause", "command": "ctest --preset dev -R '^(application_review_seen_public_path|application_review_seen_stays_public_path|application_review_seen_fails_public_path|core_review_queue_attention)$'"}}, {"criterion": "BPR-2476:home-follows", "outcome": "pass", "revision": "6cf8d6b98", "evidence": {"kind": "command", "detail": "a refresh bringing the edited comment raises Home's count without reopening; an open's refresh keeps the seen head (failed before: 'an open's refresh keeps the seen head')", "command": "ctest --preset dev -R '^(application_review_seen_public_path|application_review_queue_enrollment)$'"}}, {"criterion": "BPR-2476:later-reply-is-new", "outcome": "pass", "revision": "6cf8d6b98", "evidence": {"kind": "command", "detail": "core bucket rule unchanged: an unread reply after Seen is new comments or author replies, Needs me", "command": "ctest --preset dev -R '^core_review_queue_attention$'"}}, {"criterion": "BPR-2476:gates", "outcome": "pass", "revision": "6cf8d6b98", "evidence": {"kind": "command", "detail": "clang-format 22.1.8 clean; clang-tidy on the 11 changed units passed; architecture_boundaries, documentation gate", "command": "ctest --preset dev -R '^architecture_boundaries$'; python3 scripts/verify_documentation.py --root ."}}]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-02, on macOS: two pull requests I had approved got new commits; I opened them and marked the commits Seen. The new-commits badge went away and Approved stayed, but both stayed in Needs me, and the row still said 1 new reply after Seen and after coming back","reservation":"docs/issues/_reservations/BPR-2476--BPR-2476--044a87a2f195.json","related":["BPR-0659","BPR-1699","BPR-2049","BPR-2217","BPR-2249","BPR-2466"],"acceptance":["BPR-2476:seen-reads-comments","BPR-2476:home-follows","BPR-2476:later-reply-is-new","BPR-2476:gates"]}
---

# BPR-2476: Seen leaves the replies it was pressed over unread

## Observed

The owner, 2026-12-02, on macOS, verbatim:

> So on the home screen I have 2 reviews i have previously revied, they got
> new commits, I opened them and marked them as seen. The new commits badge
> went away and approved stayed but they're still in Needs Me on home.

> Related: the home status which says like 1 new reply etc. Doesn't seem to
> treat Seen as a review by me. It still says 1 new reply even after marking
> it seen and coming back to it.

## Cause

Seen ([[BPR-2049]], in the review since [[BPR-2217]]) records only the
head: `head_seen` clears `HeadMovedSinceMyReview`, so the row leaves
`changed since my review`, and the verdict chip drops "· new commits". It
does not touch the conversation read state. Home's unread count
(`UnseenComments`, [[BPR-0659]]) is the ledger's posts newer than my read
cursor, so an author's reply that came with the commits still counts.
`bucket_for` then puts the row in `new comments or author replies`, which is
Needs me, and the row's sentence keeps saying "1 new comment I have not
read". The core test written for the 2026-11-24 change asserted exactly that
("Seen leaves the reply to read"); that was an agent's choice, not the
owner's, and the owner has now said Seen should cover the replies.

A second cause put a seen row back in Needs me with "The code moved since my
last review": an open's queue refresh rebuilds the row's facts
(`remember_activity`, `src/application/src/review_queue_enrollment.cpp`) and
kept the verdict and change facts but not `SeenHead`, so the next refresh
from the open pull request (an unread count changing, a Mark read) dropped
the Seen, in memory and in the private record.

A third gap kept Home's count stale: a pull request read that brought new
posts, a ledger that became available, or a read made in another window
republished the cards' read state but never told the queue, so Home's count
changed only on an open or a Mark read in the same window.

## Rule

Seen means "I have looked at this pull request as it stands": the new
commits and every comment there is when Seen is pressed. A comment or push
that comes after it is new again. The review-queue contract
(`docs/architecture/review-queue.md`) keeps "new comments or author replies"
in Needs me; this card changes what Seen marks, not the buckets. A
re-request ([[BPR-2466]]) still holds the row in Needs me after Seen.

## Change

- App host (`window_read_state.cpp`, `window_construction.cpp`): once the
  queue has kept a Seen, the window whose pull request and head the Seen was
  pressed on marks every conversation read, through the existing
  `core::mark_conversations_read` bulk decision (Mark all comments as read),
  and refreshes Home's count. Nothing reaches GitHub. A Seen the store did
  not keep reads nothing.
- The review closes only once those comments are read: closing it closes
  the review's ledger, which cancels a write still queued on it.
- Application (`remember_activity`): an open's refresh keeps the seen head,
  as it keeps the verdict.
- Home's count follows the read state on every publication that can change
  it: a pull request read, the ledger becoming available, a read in another
  window (`window_navigation.cpp`, `window_defects.cpp`,
  `window_review_ledger.cpp`). `refresh_queue_unseen` now refuses a count
  read from a window whose pull request is not the queue's open one.
- Words: Seen's tooltip (core `review_followup_words_for`) starts "Marks the
  new commits and comments seen"; the status line reads "Marked the new
  commits and comments on owner/name#N seen; …".

## Acceptance

- BPR-2476:seen-reads-comments. Approved, new commits, an author's edit or
  reply I have not read: Seen in the review takes the row to Following and
  its sentence counts no comment.
- BPR-2476:home-follows. A pull request read that brings a post newer than
  my read cursor raises Home's count without reopening.
- BPR-2476:later-reply-is-new. A reply after Seen keeps the row in Needs me
  (core bucket rule, unchanged).
- BPR-2476:gates. Focused tests, clang-format 22, tidy on changed units,
  `architecture_boundaries`, documentation gate.

## Owner step

On one of the two live pull requests, after this build: if the row is still
in Needs me, open it, press Seen in the review, return to Home. It should
move to Following with no "new comment" clause, unless it says "Re-requested"
(the author asked again, [[BPR-2466]]: only a new review clears that).

## Verification

macOS arm64, implementation revision `6cf8d6b98`, built in a clean task
worktree of `9a4605208` plus this change (the shared tree held other agents'
unfinished edits that did not compile).

| Criterion | Check | Result |
|---|---|---|
| Fail before | `core_review_queue_attention`: Seen's tip did not mention comments | failed, then pass |
| Fail before | `application_review_queue_enrollment` > `test_seen_moves_an_approved_row_back_to_following`: "an open's refresh keeps the seen head, and the row stays in Following" | failed, then pass |
| Fail before | `application_review_seen_public_path`: with the read cancelled by the review's close, "Home: The code moved since my last review; 1 new comment" after Seen | failed, then pass |
| seen-reads-comments | `application_review_seen_public_path`, `_stays_`, `_fails_`, `application_home_oversized_public_path`, `application_home_approve_again_public_path` | pass |
| home-follows | the Seen courses (count raised by a refresh), `application_review_queue_enrollment` | pass |
| Neighbours | `application_conversation_read_public_path`, `application_open_pull_request_activity_public_path`, `application_home_own_activity_public_path`, `application_personal_discovery_public_path`, `application_close_review`, `application_profile_multi_window_public_path`, `application_review_queue_notification` | pass |
| gates | clang-format 22.1.8, `tidy.py --warnings-as-errors` on the changed units, `architecture_boundaries`, `verify_documentation.py` | pass |
| Not run | `application_returning_review_*_public_path`: the link failed with the disk full (errno 28), not on this change; the task build tree was removed to free the disk | not run |

frontend-design:frontend-design was loaded for the wording; no visual change.
