---
schema: "implement-rfc.card.v1"
id: "BPR-2112"
title: "Publish response, in order"
status: "Backlog"
rfcs: ["RFC-BPR-0124"]
depends_on: ["BPR-2106", "BPR-2066"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0008-publish-response-in-order.md"}
---

# Publish response, in order

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0124](../../rfcs/RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC08`, `AC09`.

The preview as an exact finite plan; push first under RFC-BPR-0114, observation of the hosted head, then replies, ticked resolutions and ticked review requests; the stop on a failed push; resume of only the remainder; read-before-resend after a lost answer; Done items; and RFC-BPR-0099's reporting. The implementation records whether replies reach GitHub singly or as one review. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

A local bare repository and the GitHub fixture cover the order, a refused push, a reply that fails midway and a lost answer. One live course on `MikeMarcin/BPR-Test`: the test account reviews, the owner account pushes a fix and publishes replies, and the course closes what it made. The owner's look (AC09) is an attended review on a frozen build.

## Draft boundary

This is not an acceptance record: no criterion is accepted yet. The
implementation and its verification so far are recorded below; what is still
owed is under Open. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Changed most: the result page is the preview, and the one press makes the commit of the files the workflow's runs changed and the author did not revert, through the author's own Git, before the push; Re-request review is ticked for reviewers who requested changes; held-back replies are not posted (RFC-BPR-0124 AC01, AC03, AC05 and AC09 as amended, P26). Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Implementation (2026-12-11)

Push and post replies lives on Feedback's result page (RFC-BPR-0145's
Changes and replies stage), which is the preview.

- **Core** (`bpr/core/feedback_response.hpp`, `feedback_response_record.hpp`).
  - `plan_feedback_response` builds the exact plan:
    - the commit of the run's files that are still uncommitted, with every
      other uncommitted path named as left out;
    - the push, when there is a commit to make or one GitHub lacks;
    - every unsent reply, held back or not;
    - a box per listed conversation to resolve, none ticked unless the author
      ticks it;
    - a box per reviewer, ticked by default for those whose latest review
      requested changes (`default_rerequest`).
  - `begin_feedback_response` records every step in order: commit, push,
    observe, each reply not held back, each ticked resolution, each ticked
    request.
  - `settle_response_step` stops the response at a failure or a lost answer;
    every later step is then not run.
  - `resume_feedback_response` marks done what a read of GitHub finds done and
    sends only the rest. After a lost answer it refuses until GitHub has been
    read. It refuses when a reply to send was edited since the press.
  - `response_reply_text` adds `Fixed in <commit>.` to a fixed item's reply.
  - `apply_feedback_response` moves an item whose reply was posted into
    `feedback_list::Done` until the reviewer comments again.
  - The record is kept on the draft (`local_draft::FeedbackResponse`). A step
    still running when the draft was written reads back as an unknown
    answer.
- **Commit of exactly these files.** `local_commit_request::Only` asks for a
  commit of exactly the named paths. `decide_commit` refuses a path with no
  change (`not_changed`). The host stages those paths. The author's Git then
  runs `git --literal-pathspecs commit --only -- <paths>` with the author's
  identity, signing and hooks. Whatever else is staged stays staged.
- **Qt** (`workbench_window_feedback_response.cpp`).
  - The response part shows the plan:
    - the commit's subject and description, editable, with its files and
      what is left out;
    - the push;
    - each reply as it will be posted, held-back ones marked;
    - the tick boxes.
  - The press is **Push and post replies**, or **Post replies** when there is
    nothing to commit or push.
  - After the press each step reads waiting, running, done, failed or not
    run, and a stopped response offers **Resume**.
  - The window sends each step through its dispatches and settles it on the
    answer, on its own turn. Nothing blocks the window.
- **Worktree steps.** `local_draft_desktop` maps commit, push and Check Again
  to the worktree's `local_changes_host`. A push is never forced. It is
  decided on a fresh read of GitHub's branch.
- **GitHub steps.** `github_application`'s `window_feedback_response.cpp`
  handles the observe, reply, resolve, request and read steps.
  - **Observe** reads the pull request again until its head is the pushed
    commit, for at most six reads.
  - **Each reply** goes through the existing reply path. The draft's words
    must be the ones the press authorized, plus the commit. The commit's
    reference is added to the draft by an edit. Then come `begin_publish`,
    the commit-reference check, `ReviewMutationHost->publish` with the reply
    bound to its thread, and `complete_publish` or `fail_publish`.
  - **Resolve** and **Request** use the conversation's Resolve and People's
    review request, through the same mutation host.
  - **Read** finds each reply already in its conversation (the author's
    comment with the posted words), each resolved conversation and each
    requested reviewer.

**Singly or as one review:** replies reach GitHub **one by one**, each an
ordinary reply in its conversation (`draft_standing::reply`, "sent on its
own, never in a review"). This is the existing reply path, as RFC-BPR-0124
asks to record.

**Run files, provisional for [[BPR-2574]]:** the files are:

- the last change run's changes that were not reverted;
- every file the fix report names for an item it changed;
- minus any file reverted in the last run;
- intersected with the worktree's uncommitted paths.

BPR-2574 owns the rule that establishes how run files are told apart from the
author's other uncommitted changes.

**Limits:**

- A reply to a review summary is a pull request comment draft. It is not in
  the replies view, so this press does not post it.
- After a lost answer, a reply the read finds on GitHub is marked published
  (`begin_publish`, then `complete_publish`), so it is never sent again.

## Verification (2026-12-11)

These rows pass on branch `worktree-agent-ae050fa6816419806`. They were run on
a6ea41132, and the branch was then rebased onto e59fd0d73, which changes no
C++ (the pins print the same):

- core rows: `core_feedback_response` (new), `core_local_changes` (commit of
  named paths), `core_local_draft`, `core_feedback_items`,
  `core_feedback_workflow` and `core_feedback_result`;
- `application_feedback_response_desktop_public_path` (new) and
  `application_feedback_result_desktop_public_path`;
- `qt_drawer_surfaces_fit_scale_{100,125,200}` (the response part at 280 and
  760 px, with long paths in its tick boxes);
- `architecture_boundaries`, `test_network_isolation_manifest`, and
  `application_review_round_trip_composition_contract` (resealed);
- `verify_test_waits.py`.

`application_feedback_response_desktop_public_path` runs on a real Git
worktree whose branch lives in a local bare repository. That repository
answers GitHub's address. The fixture agent implements the feedback. A
course-held GitHub answers the observe, reply, resolve, request and read
steps. The course covers:

- **AC01.** The page shows the plan: the drafted, editable subject; exactly
  the run's files; `my-notes.txt` named as left out; the replies in the
  replies view's order, the held-back one shown.
- **AC03.** A pre-commit hook refuses the commit, and nothing is committed,
  pushed or posted.
- **AC02.** GitHub's branch moved on, so the commit is made and the push is
  refused. It is never forced, and nothing is posted.
- **AC02.** Resumed, GitHub's head is observed at the commit before the first
  reply.
- **AC03.** The commit holds exactly the run's files. The author's file stays
  uncommitted and unchanged.
- **AC01.** A fixed item's reply ends `Fixed in <commit>.`.
- **AC04.** A refused reply leaves the earlier reply posted and the later
  ones not run. Resume sends only the remainder. After a lost answer, Resume
  reads GitHub first and does not send that reply again. Each reply is
  posted once; the held-back one never.
- **AC05.** Re-request review is ticked by default for the reviewer who
  requested changes. Resolve is unticked until the author ticks it. Both run
  last, in order.
- **AC06.** The posted items are Done and leave the list.
  `core_feedback_response` also covers Done after the reread (the
  conversation ends with the reply) and the reviewer's new comment bringing
  an item back.
- **AC08.** Each step reads waiting, running, done, failed or not run. While
  a reply waits on GitHub, another gesture on the window is answered.
- With nothing to push, the press reads Post replies.

The renders are `feedback-response-*.png` in the course's
`BPR_LOCAL_DRAFT_RENDER_DIR`.

The Qt work loaded `frontend-design:frontend-design` first.

## Open

- **BPR-2066 is parked on human-review.** BPR-2066 (Push) is a dependency of
  this card. Until it is Done, this card stays in Backlog.
- **The app's GitHub steps have no composed course yet.** These are the
  observe, reply, resolve, request and read steps in
  `window_feedback_response.cpp`. They are compiled, pass the composition
  contract, and are wired as described above. But no GitHub-fixture course
  presses through them, and no live course has run them on
  `MikeMarcin/BPR-Test`. Both are still owed; this card's intended
  verification asks for them.
- **AC08 is proved only within one window.** The proof is a gesture answered
  while a step waits. No course yet shows a review of another pull request
  completing while a response publishes.
- **AC09 is the owner's look on a frozen build.** Three questions, each
  Accept or Reject:
  1. The result page as the preview (`feedback-response-plan`).
  2. A completed response (`feedback-response-published`).
  3. A failed push (`feedback-response-push-refused`).
