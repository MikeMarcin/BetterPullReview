---
schema: "implement-rfc.card.v1"
id: "BPR-2466"
title: "A re-requested review never reaches Needs me once I have reviewed: the request rule only counts a reviewer who has never reviewed, and Seen hides the new commits that were the only other way back"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-01, on macOS: a pull request they had approved was re-requested by its author after new commits; GitHub listed them as a pending reviewer while BetterPullReview kept the row out of Needs me","related_cards":["BPR-0989","BPR-1866","BPR-2049","BPR-2217"],"related_rfcs":[],"revision":"687be8414","acceptance":["AC1","AC2","AC3","AC4"],"reservation":"docs/issues/_reservations/BPR-2466--BPR-2466--b5d8831fe589.json"}
acceptance: []
---

# BPR-2466: A re-requested review never reaches Needs me once I have reviewed

When the author of a pull request asks a reviewer to look again, GitHub
puts that reviewer back in the pull request's review requests. A reviewer
who already reviewed then holds two facts at once: an earlier review that
may still count, and an open request to review again. BetterPullReview acts
only on the first one.

## Observed

The owner, 2026-12-01, on macOS. The sequence on GitHub:

1. The owner approved the pull request at commit A.
2. The author pushed more commits.
3. The author re-requested the owner's review.
4. The author pushed again. The head is now commit D.

The repository does not dismiss stale approvals, so GitHub showed:

```text
Changes approved
3 approving reviews by reviewers with write access.
  ✓ 3 approvals                      ← the owner's approval is one of them
  2 pending reviewers
    <owner> was requested for review
```

The Reviewers sidebar showed the owner with a pending dot, not a checkmark:
it shows each reviewer's latest state, and a re-request replaces the
approval there. `reviewDecision` was `APPROVED`. `reviewRequests` listed
the owner.

In BetterPullReview the row showed **✓ Approved** and stayed out of
**Needs me**. Nothing in it said the author had asked again.

## Cause

- **The request rule only counts a reviewer who has never reviewed.**
  `bucket_for` (`src/core/src/review_queue_attention.cpp`, around line 430):

  ```cpp
  const auto requested = aMembership.Role == github_role::requested_reviewer || aMembership.Requested;
  if (requested && !aActivity.ReviewedByMe) {
      return attention_bucket::initial_review_requested;
  }
  ```

  `ReviewedByMe` is true when any submitted review of mine has a comparable
  commit (`src/application/src/personal_discovery_host.cpp`, around line
  1323), so an earlier approval throws the re-request away. The comment
  above it gives the reason, "GitHub lists a requested reviewer only until
  they review", but leaves out that the author can add them back.
- **The only other way back is new commits, and Seen clears that.**
  `changed_since_my_review` needs `HeadMovedSinceMyReview`. After
  [[BPR-2049]], Seen on the current head sets it false (`head_seen` and
  `seen_activity`, same file, around line 346). Once the reviewer marks the
  new commits seen, nothing is left to put the row in Needs me, even though
  the re-request is what asked them to look.
- **No fact says "asked again".** Neither `queue_membership` nor
  `queue_activity_observation`
  (`src/core/include/bpr/core/review_queue_attention.hpp`) can tell a
  request that came after my latest review from the original one. The row
  can't say who asked, or when.

## Change

### 1. Observe a re-request

- A re-request is a direct request for me that is open while I have a
  submitted review on the pull request. GitHub removes me from
  `reviewRequests` when I submit a review, so being listed while I already
  hold a review means somebody added me back. Discovery already reads
  `reviewRequests` and the reviews, so this needs no new query.
- Carry it as a fact on the activity observation (`RerequestedSinceMyReview`
  or similar). Leave `ReviewedByMe` as it is, because the row's verdict
  wording ([[BPR-2049]], [[BPR-2217]]) depends on it.
- Team requests do not count. Only a request naming me does, matching the
  `user-review-requested:@me` discovery [[BPR-0989]] already uses.
- Optional, if the read can afford it: the actor and time from the latest
  `ReviewRequestedEvent` for me, for the reason line. Without them the
  wording leaves out the name.

### 2. Rank it in Needs me

- A re-request puts the row in Needs me whatever my earlier verdict is
  (approved, changes requested, commented, dismissed).
- It ranks with `initial_review_requested`: somebody is waiting on me
  specifically. Either reuse that bucket with its own reason, or add a
  `review_re_requested` bucket placed just after it. The second keeps
  diagnostics and notifications apart from a first request.
- Seen does not clear it. Seen says "I have looked at these commits"; the
  author asked for a review. Only a newly submitted review clears it, and
  GitHub then takes me out of `reviewRequests`.
- On a pull request I authored this never applies, as today.

### 3. Say why

- The reason line says "<author> asked for your review again" when the
  actor is known, and "Your review was requested again" when it isn't.
- The verdict pill keeps showing my standing review (✓ Approved), as
  GitHub's approval count does. The reason line carries the request.
- The [[BPR-2049]] follow-up offers **Approve again** and **Comment**,
  never **Seen** alone, while the re-request is open.

### 4. Tests

- Core: approved, then re-requested, head unchanged → Needs me with the
  re-request reason.
- Core: approved, new commits, Seen on the head, then re-requested →
  Needs me. Seen alone without a re-request → Following, as today.
- Core: re-requested, then a newly submitted review (the request is gone
  from the read) → leaves Needs me.
- Core: team-only request after my review → no re-request.
- Core: authored pull request with my own reply review and a request
  naming me → stays in My pull requests.
- Discovery: a fixture row with my submitted review and a `reviewRequests`
  entry naming me sets the re-request fact. The same row without the entry
  does not.

## Acceptance

- AC1. A pull request whose author re-requests my review after I reviewed
  it is in Needs me, with a reason that says the review was requested again.
- AC2. Seen does not take a re-requested pull request out of Needs me. A
  newly submitted review does.
- AC3. An earlier verdict still shows as it stands on GitHub. A dismissed
  approval still offers Approve again.
- AC4. The tests above, `core-only`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner step

On a test repository: approve a pull request as one account, push a commit
and re-request that account's review as the author, then refresh Home. The
row is in Needs me and says the review was requested again. Mark it Seen:
it stays. Approve again: it leaves Needs me.

## Out of scope

- Re-requests to a team I belong to.
- Notifying about a re-request outside Home (system notifications follow
  whatever the bucket already does).
- Showing GitHub's per-reviewer sidebar state anywhere other than this row.

## Delivered

- Core (`review_queue_attention`): `queue_activity_observation` carries
  `RerequestedSinceMyReview`. `bucket_for` returns a new
  `review_re_requested` bucket for it, right after the first-request rule,
  whatever the earlier verdict and never on a pull request I authored.
  `seen_activity` leaves it alone, so Seen cannot clear it.
- Bucket choice: a separate `review_re_requested` bucket rather than reusing
  `initial_review_requested`. Diagnostics name it ("review re-requested"),
  and a notification says "Your review was requested again." where a reused
  bucket would have said "You have been asked to review this and have not
  yet." `attention_bucket` is stored by value (Home's bucket filter), so the
  value is appended after `detail_unknown`. The new `attention_rank` places
  it second, and ordering (`queue_precedes`) and `permits_notification` read
  the rank, not the enum value.
- Follow-up: `review_followup::re_requested`. The review names Approve
  "Approve again" over an approval or a dismissed approval and keeps
  "Approve" over a change request or comments. Comment is offered as always.
  Its note starts "Your review was requested again." and says what still
  stands. Seen is offered beside Approve only while commits since my review
  are unseen (`seen_offered`, which the Home row, the Pull Request menu, the
  review editor and the queue's Seen intent now all read). Seen never clears
  the request.
- Discovery (`personal_discovery_host`): set from the read discovery already
  makes, with no new query. That is a direct user request naming me
  (`RequestsViewer`, never a team) and at least one submitted review of
  mine. The enrollment merge keeps it beside `ReviewedByMe`. An open
  (`window_sign_in`) sets it the same way from the snapshot
  (`requests_viewer_directly`: a current, not stale, user request naming
  the viewer).
- Actor and time: not read. Neither discovery nor the open reads
  `ReviewRequestedEvent`, so the wording names nobody.
- Presentation: the row's word is "Re-requested". Its reason sentence says
  "My review was requested again", in the first person the Home sentence
  already uses ("My review is requested"). The bucket's explanation, shown
  when the row has no waiting summary, says "Your review was requested
  again." The verdict pill keeps the standing verdict. The repositories
  drawer counts it in Needs me. The Needs me summary and the bucket filter
  list it.
- Docs: `docs/architecture/review-queue.md` (bucket table, rank, the
  re-request placement).
- frontend-design:frontend-design was loaded before the reason-line wording;
  no visual change beyond words.

## Verification

macOS arm64. Implementation revision `687be8414`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `review_queue_attention_tests` > `test_a_re_requested_review_needs_me`: approved, re-requested, head unchanged: `review_re_requested`, Needs me, explanation "Your review was requested again.", ranked just after a first request; changes requested, comments and dismissed alike | pass |
| AC1 | `review_queue_enrollment_tests` > `test_a_re_requested_review_from_a_retained_read`: a retained read with my review and `RequestsViewer` is re-requested and in Needs me with the verdict still approved; the same read without the request stays in Following | pass |
| AC1 | `qt_review_landing_model` > `test_home_rows_say_why_in_projected_facts`: word "Re-requested", sentence "My review was requested again…", row reason contains "requested again" | pass |
| AC2 | Core: approved, new commits, Seen on the head, then re-requested: still Needs me; Seen alone without a re-request: Following; a new review (request gone): out of Needs me. Discovery: Seen recorded on the re-requested row leaves it in Needs me; a read after a new review takes it out | pass |
| AC3 | Core: the verdict stays as read (`approved`); a dismissed approval and a standing approval offer "Approve again"; Seen sits beside it, never alone, and only while commits are unseen | pass |
| AC3 | Core: a team-only request after my review is no re-request; an authored pull request with my reply review and a request naming me stays in My pull requests with no follow-up | pass |
| Discovery fact | `review_queue_enrollment_tests` > `test_an_open_reads_a_request_naming_me`: user request with my login (any case) names me; a team request, a stale or unread roster does not | pass |
| AC4 | `ctest --preset core-only`: 412 tests; all pass, including `architecture_boundaries`, `architecture_boundary_contract`, `coding_format_check`, `documentation_structure`, `documentation_issue_graph_contract`. The first full run lost five tests to worktree setup (no linked implement-rfc skill, an empty mimalloc download), and `coding_format_check` ran before formatting; all five rerun and pass | pass |
| AC4 | `python3 scripts/verify_documentation.py --root .` | DOCUMENTATION_OK |
| AC4 | dev preset: `qt_review_landing_model`, `qt_repositories_drawer`, `qt_home_list_scale_100/125/200`, `qt_home_filter`; `better_pull_review_composition` builds (`window_sign_in`) | pass |
| Format and tidy | `_coding-standard/scripts/format.py` (clang-format 22.1.8) on every changed C++ file; `tidy.py` on the 13 changed units | pass (one finding on the new test lambda's name, fixed) |

### Live GitHub (MikeMarcin/BPR-Test)

The card's two-account course could not run as written. MikeMarcinTest is
not a collaborator on BPR-Test, so GitHub refuses a review request naming
it (HTTP 422, "Reviews may only be requested from collaborators"), and
AGENTS.md forbids changing collaborators. The reverse course (the test
account authoring) needs a push to its fork, which is another repository.
Scratch PR #192 was opened for the attempt, then closed and its branch
deleted.

The course instead ran on disposable PR #151, which the test account
authored from its fork for an earlier two-account course. The owner account
already held an APPROVED review there:

1. Before: no requested reviewers; owner review `APPROVED@e5a0b15`;
   `reviewDecision` APPROVED.
2. The owner's review was requested again (`POST requested_reviewers`).
   Then: `requested_reviewers.users` = `MikeMarcin`, owner review still
   `APPROVED`, `reviewDecision` APPROVED, `user-review-requested:@me`
   search lists #151 (after a few seconds of index lag). This is the
   owner's reported state, and these are the two facts discovery reads to
   set `RerequestedSinceMyReview`: the user request naming the viewer, and a
   submitted review by the viewer.
3. A new comment-only review by the owner: after a few seconds GitHub
   dropped the request (`requested_reviewers` empty, `reviewRequests`
   empty). Any newly submitted review, a comment included, clears the
   re-request.

Rate limit stayed above 4980 of 5000 throughout. #151 now carries one more
comment-only review by the owner ("BPR-2466 live check: a new review answers
the re-request"); a submitted review cannot be deleted. No requests remain
open.

The app itself was not signed in to drive Home live. The discovery host test
replays the same read shape (a retained row with the viewer's submitted
review and `RequestsViewer`), and the GitHub adapter's existing contract
tests cover how `RequestsViewer` is set from `requested_reviewers` users by
login.

## Limits

- The reason line names nobody: the actor and time of the
  `ReviewRequestedEvent` are not read.
- A re-request found while my latest review is a pending (unsubmitted) one
  counts only my submitted reviews, as the card defines.
- GitHub's request list lags a few seconds after a new review, so one
  refresh in that window still shows the row as re-requested.
