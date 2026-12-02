---
schema: "implement-rfc.card.v1"
id: "BPR-2466"
title: "A re-requested review never reaches Needs me once I have reviewed: the request rule only counts a reviewer who has never reviewed, and Seen hides the new commits that were the only other way back"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-01, on macOS: a pull request they had approved was re-requested by its author after new commits; GitHub listed them as a pending reviewer while BetterPullReview kept the row out of Needs me","related_cards":["BPR-0989","BPR-1866","BPR-2049","BPR-2217"],"related_rfcs":[],"reservation":"docs/issues/_reservations/BPR-2466--BPR-2466--b5d8831fe589.json"}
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
