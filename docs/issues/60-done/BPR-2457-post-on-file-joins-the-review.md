---
schema: "implement-rfc.card.v1"
id: "BPR-2457"
title: "Post on file adds a comment to the review in progress, and the warning's actions fit one row"
status: "Done"
rfcs: []
depends_on: ["BPR-1345", "BPR-1715", "BPR-1735", "BPR-1736", "BPR-2454"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"987a8c4cc","origin":"owner, 2026-12-01 attended review (session 42a5915968b032e1ca9099e6d224c144): 'File comments should be allowed to be added to the pending review instead of posted immediately.' and, of BPR-2454's buttons, shorten them to fit one row at the default drawer width: 'Post on file', and 'Place nearby' in indigo for the agent's action","reservation":"docs/issues/_reservations/BPR-2457--BPR-2459--73d29cd3c179.json","related":["BPR-1737","BPR-1739","BPR-1716"],"related_rfcs":["RFC-BPR-0022"],"frontend_design":"frontend-design:frontend-design loaded before the warning's words and the held row; no new visual language","follow_up":"BPR-1737 (GHES 3.20 file thread unverified)"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_review_file_comment|core_review_pending|core_unattachable_comment)$'","detail":"core/review_file_comment: Post on file goes into the review while one is in progress unless GitHub refused a file thread here, otherwise posts at once; a file comment in a review is held only once refused (decide_held_file_comment: Post on file alone); a review carrying a file comment is routed as a pending review (create, each file thread in order, submit) and line comments alone stay one request; a file comment is one line and counts its link in the review's content bound; a refused or unclear file thread discards the pending review; settle_pending_review publishes only a listed submitted review, discards a listed pending review only when the submit never left, was refused or had no answer for the settle delay, and is otherwise unknown. Convert with the review's mark keeps a draft pending as a file comment (revisioned_review_draft_command::ToFileSubject + ChangePending); a held draft is settled only as it was carried."}},{"criterion":"AC2","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"command","command":"ctest --preset dev -R '^(github_mutation_contract|live_review_submission_provider|sqlite_review_submission_recovery_storage)$'","detail":"Four closed operations (create_pending_review, add_review_file_thread GraphQL AddFileThread, submit_pending_review, discard_pending_review), each witnessed and pinned by method and path; the one-request review refuses a file comment. Session course file_comment_rides_a_pending_review: one create (line comments, no event), one file thread (subjectType FILE, the pending review's node, body permalink to head line 86 + blank line + words), one submit, published once GitHub lists the review holding both comments; a replay sends nothing; a refused (GraphQL errors) or unclear (502) thread deletes the pending review, publishes nothing and withdraws the attempt (refusal file_comment / unavailable); a lost create answer finds and deletes the pending review; a lost submit that took effect is published and a restart sends nothing; a lost submit still pending is unknown within ten minutes and then deleted, never submitted again; a refused submit deletes it and names the refusal. Recovery request version 4 keeps which comments go on the file across a restart, and the fingerprint covers it."}},{"criterion":"AC3","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_unattachable_notice_view|qt_review_submission_editor_scale_(100|125|200))$'","detail":"The warning's actions read Move to line N, Place nearby (agent accent) and Post on file, and all three share one row at the drawer's default 375 px; Post on file's tip says it joins the review (posted when you submit) or posts now; a file comment refused in a review says why with Post on file alone. Finish your review lists a file comment as 'file, N'."}},{"criterion":"AC4","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"command","command":"ctest --preset dev -R '^(application_unattachable_comment_public_path|application_review_submission_composition_public_path)$'","detail":"Unattachable course: with three comments in the review, Post on file on a far line makes it a file comment in the review and posts nothing; Submit sends one pending review, one file thread and one submit, GitHub holding the three moved comments and the file comment (permalink to head line 86) once each in the same review; with no review in progress Post on file posts at once. Owner's stuck review course: the held off-hunk comment's Post on file keeps it in the review; Submit publishes the eight and the file comment through one pending review, with no native attempt and no file comment on its own; the next off-hunk line, with no review in progress, makes one native attempt then posts its file comment, which teaches the off-hunk fact."}},{"criterion":"AC5","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"observation","detail":"Before (BPR-2454's renders, the base commit) and after renders from the composed window (Cocoa, BPR_NATIVE_LOOK, Light and Dark): drawer near, far, the file comment in the review, Finish your review with the file comment; outside the repository in the task scratch folder bpr2457-renders."}},{"criterion":"AC6: live shape and gates","outcome":"pass","revision":"987a8c4cc","evidence":{"kind":"command","command":"GH_TOKEN=<MikeMarcinTest> gh api (BPR-Test #190: create pending, AddFileThread, list, DELETE); _coding-standard/scripts/format.py <48 changed C++ files>; _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <23 changed src units>; cmake -P cmake/VerifyArchitectureBoundaries.cmake; ctest -R architecture_boundary_contract; ctest -R application_review_round_trip_composition_contract; python3 scripts/verify_documentation.py --root .","detail":"Live, github.com, 2026-12-01, as the test account on BPR-Test #190 (private pending review, never submitted): POST /pulls/190/reviews with no event answered 200 PENDING with no submitted_at; the exact compiled AddFileThread document answered 200 with thread{subjectType FILE, path README.md, the pull request's identities, the body sent}; the review list showed it PENDING to its author; DELETE answered 200 with the review; the account then held no review on #190. X-RateLimit-Remaining 4998 or above. clang-format 22 on every changed C++ file. clang-tidy: one finding of this change (bugprone-branch-clone in the exchange table) fixed; the remaining findings on three github contract units are pre-existing branch clones and glaze headers the tidy run in this worktree could not find. Architecture boundaries and the documentation gate pass; the production manifest pin is resealed with a note."}}]
---

# BPR-2457: Post on file adds a comment to the review in progress, and the warning's actions fit one row

The owner, 2026-12-01 (attended review 42a5915968b032e1ca9099e6d224c144):
"File comments should be allowed to be added to the pending review instead
of posted immediately." And, of [[BPR-2454]]'s warning: shorten its buttons
to fit one row at the default drawer width, "Post on file", and "Place
nearby" in indigo for the agent's action.

## What it is now

- **Where Post on file goes.** The core decides
  (`core::decide_file_comment_destination`): while a review is in progress
  (drafts held for Start a review or Finish your review) and GitHub has not
  refused a file comment in a review here, the comment becomes a file comment
  of that review, linking its line, and is posted when the review is
  submitted. With no review in progress it posts at once, on its own, as
  before ([[BPR-1735]], [[BPR-1736]]).
- **How the review carries it.** GitHub's REST review refuses a comment with
  `subject_type: file` (BPR-Test #124), so a review carrying a file comment is
  sent as GitHub's pending review: created with its summary and line comments,
  each file comment added with GraphQL `addPullRequestReviewThread`
  (`subjectType: FILE`, body the permalink to the line, a blank line, the
  words), then submitted with its verdict. A review of line comments only is
  the one request it always was.
- **Duplicates and recovery.** Only the submit publishes. The attempt's record
  is marked possibly sent before the pending review is created, and the
  submit's answer is kept from before it may leave. Reconciliation
  (`core::settle_pending_review`): a listed submitted review holding exactly
  the comments is published; a listed pending review whose submit never left,
  was refused, or had no answer for ten minutes is deleted and the attempt
  withdrawn (its drafts released, as a refused review is settled by
  [[BPR-1715]]); anything else stays unknown. Nothing is submitted by Check
  status or a restart. A refused or unclear file thread deletes the pending
  review before anything is published.
- **A server that refuses file threads.** The refusal (GraphQL errors, or no
  thread) settles the review as not published with the reason; the
  composition learns it for the host for the session, holds the review's file
  comments with Post on file alone, which then posts on its own. The durable
  off-hunk table admits no new operation without a schema change, so this is
  session-scoped.
- **The warning.** Move to line N, Place nearby (the agent's, in its accent)
  and Post on file, all on one row at the default drawer width; Post on file's
  tip says where it goes. Finish your review lists a file comment as "file,
  N".

frontend-design:frontend-design was loaded before the warning's words and
the held row; it adds no visual language to BPR-2454's block.

## Not verified

- GitHub Enterprise Server 3.20: `addPullRequestReviewThread(subjectType:
  FILE)` into a pending review ([[BPR-1737]]). If refused, the review is not
  published and the file comment is held with Post on file.
- The whole route through the shipped window against live GitHub: only the
  request shapes were checked live (AC6), on a pending review that was never
  submitted.
- A pending review created by an attempt whose creation answer was lost and
  that GitHub makes visible only after the attempt settled would be left
  pending (private, unpublished); the next attempt's create is then refused
  ("one pending review") and settled as a refused review.
