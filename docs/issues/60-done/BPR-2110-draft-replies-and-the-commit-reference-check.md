---
schema: "implement-rfc.card.v1"
id: "BPR-2110"
title: "Draft replies and the commit reference check"
status: "Done"
rfcs: ["RFC-BPR-0123"]
depends_on: ["BPR-2108"]
metadata: {"criteria":["AC02","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0006-draft-replies-and-the-commit-reference-check.md"}
acceptance: [{"criterion": "AC02", "outcome": "pass", "revision": "f2ce697af", "evidence": {"kind": "command", "detail": "core_feedback_replies and application_feedback_fix_desktop_public_path: the replies brief has a fixed question, the reviewers' words and the fix outcome are quoted data, and a hostile conversation changes neither question nor path."}}, {"criterion": "AC05", "outcome": "pass", "revision": "f2ce697af", "evidence": {"kind": "command", "detail": "application_reply_draft_survival drafted_feedback_replies (one transaction, kept after restart) and the desktop course (thread replies drafted unsent, review reply into the comment composer)."}}, {"criterion": "AC06", "outcome": "pass", "revision": "f2ce697af", "evidence": {"kind": "command", "detail": "core_feedback_replies: a commit on the branch passes; one on another branch and an unknown one are refused with the commit named. Composition refuses publishing such a reply. Batch posting is BPR-2574's."}}, {"criterion": "AC07", "outcome": "pass", "revision": "f2ce697af", "evidence": {"kind": "command", "detail": "application_agent_launch_policy test_draft_replies_has_its_own_prompt, application_writing_delivery, sqlite_workbench_settings_storage (schema 45 migration from 44), qt_settings_window (Draft replies listed)."}}, {"criterion": "AC08", "outcome": "pass", "revision": "f2ce697af", "evidence": {"kind": "command", "detail": "Fixture agent drafts a reply per disposition in application_feedback_fix_desktop_public_path; Implement chains the replies after the kept fix."}}, {"criterion": "AC09", "outcome": "pass", "revision": "2832b15ac", "evidence": {"kind": "observation", "detail": "Owner accepted in attended review session 92dd4a6f11ae6a648440fb4f7d2d7d7e (2026-12-11) on the frozen build of 2832b15ac."}}]
---

# Draft replies and the commit reference check

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0123](../../rfcs/RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md), criteria `AC02`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

The read-only run that drafts one reply per item with a disposition and no reply, as editable drafts on their conversations and as a pull request comment draft for a review summary; core's check that a commit a draft names is on the draft's branch; and the built-in prompt `local-draft.feedback-reply`. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the commit check with a commit on the branch, on another branch and unknown. A fixture agent drafting for each disposition. The owner's look (AC09) is an attended review on a frozen build with the fixture agent, covering evaluation, the batch fix and the drafts.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Stands as the operation Implement starts. Replies are drafted before the commit exists and name none; the core adds the commit at posting (P26). The commit reference check stands. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Implementation 2026-12-10

Built on the lane `claude/rfc-implementation-amendments-d304ae`.

- Core (`bpr/core/feedback_replies.hpp`): the candidates (an item with a
  disposition, not a failed check, and no reply drafted or sent; Needs your
  answer has no disposition, so it has none), the brief, the
  `bpr-feedback-replies` answer reader (a conversation's reply by
  `thread:<id>`, a review's as a pull request comment), and the commit
  reference check (`commits_named`, `check_reply_commits`,
  `reply_commit_refusal`).
- The brief (AC02, A8 P26): the question is the same words whatever the
  conversations say ("Draft a reply to the review feedback on this pull
  request: N items."); the reviewers' words and dispositions
  (`bpr-feedback-items`) and what was done for each item, the fix run's
  claim and the author's answers (`bpr-feedback-done`), follow as marked
  quoted data. It tells the agent to name no commit.
- Host: a read-only local question on the draft's `feedback` conversation,
  path `address_feedback_run`; the answer's replies are published on the
  workbench projection (`DraftedReplies`, by run) and the prose is the turn.
  The composition keeps each conversation's reply as a thread-bound private
  draft (`review_composition_application_host::draft_thread_replies`, one
  transaction; a thread that already has an unsent reply keeps it), and a
  review's reply goes into the pull request's comment composer, unsent
  (AC05). A thread-bound reply is now published by its thread whether or not
  the thread is outdated.
- AC06: sending a reply that names a commit not among the pull request's
  commits is refused with the commit named. Batch posting is BPR-2574's and
  must apply the same check.
- AC07: built-in prompt `local-draft.feedback-reply`
  (`local-feedback-reply-v1`,
  `src/application/resources/review-preparation/local-feedback-reply.md`),
  Settings › Agents › Built-in prompts, Local drafts; workbench settings
  schema 45 adds its column; the agent-setup hook tables widen to 21.
- Implement (RFC-BPR-0145 A8) drafts the replies once the fix run's report
  is kept; with nothing to fix it drafts the replies alone.
- Qt: Fix accepted items, Check all fixes and Draft replies (N), each in the
  agent accent, stand one under another below the evaluation line.
  `frontend-design:frontend-design` was loaded before the Qt work: no new
  colours or style sheets.

Verification: `core_feedback_replies` (brief, answer, and the commit check on
the branch, on another branch and unknown), `reply_draft_survival` (drafted
replies kept in one transaction and restored after a restart),
`application_feedback_fix_desktop_public_path` (Implement drafts the replies
through the fixture agent; Draft replies by hand with a hostile
conversation), the prompt and settings tests.

## Owner look (AC09), 2026-12-11

Parked human-pending on the owner's look. Frozen build
`/Users/jaeger/bpr-2110-fix-and-replies-v001.3pxohfq1` from f2ce697afbb4
("Stack the Feedback tab's agent buttons under the evaluation line"), on
`conversations-v1` pull request #418 with a worktree on its branch and the
fixture agent; its `--check` reached
`ATTENDED_ADDRESS_FEEDBACK_REOPENED` on Feedback. Attended-review session
`b8f3c8c847a1019e8081ce72ced76a74`, state
`/Users/jaeger/attended-review-state/bpr-2110-ac09-v001`, served on loopback.
Three Accept/Reject questions: the evaluated items, the batch fix's changes
with their attribution, and the drafted replies.
