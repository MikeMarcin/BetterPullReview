---
schema: "implement-rfc.card.v1"
id: "BPR-2109"
title: "Fix accepted items in one run"
status: "Done"
rfcs: ["RFC-BPR-0123"]
depends_on: ["BPR-2108", "BPR-2068"]
metadata: {"criteria":["AC02","AC03","AC04","AC08"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0005-fix-accepted-items-in-one-run.md"}
acceptance: [{"criterion":"AC02: the fix run's brief carries the reviewers' words as marked quoted data after a fixed question; a conversation instructing the agent changes neither what is run nor what is granted","outcome":"pass","revision":"70644ee26","evidence":{"kind":"command","detail":"macOS dev tree, 2026-12-10: core_feedback_fix and application_feedback_fix_desktop_public_path pass (an item's own Fix with a hostile conversation runs with the same flags, folder, instructions and path, and its words sit inside bpr-feedback-items)."}},{"criterion":"AC03: Fix accepted items is one change run under the Edits this worktree grant over the items decided Fix; no commit; Keep and Revert per file","outcome":"pass","revision":"70644ee26","evidence":{"kind":"command","detail":"application_feedback_fix_desktop_public_path: Implement starts one change run in the worktree told to make no commit, over the three Fix items; HEAD does not move; Revert removes the file the run created."}},{"criterion":"AC04: each changed file shows the items the agent attributes it to, as a claim, a file attributed to none is marked; each item shows changed or could not with the reason","outcome":"pass","revision":"70644ee26","evidence":{"kind":"command","detail":"core_feedback_fix (attribution, report reading) and application_feedback_fix_desktop_public_path (localChangeAttribution labels: 'Attributed to no item.' and two items 'the agent says'; two changed, one could not with Why)."}},{"criterion":"AC08: nothing commits, resolves, posts or marks an item Done","outcome":"pass","revision":"70644ee26","evidence":{"kind":"command","detail":"application_feedback_fix_desktop_public_path asserts no run is a Git run and HEAD is unchanged; Check the fix records the agent's claim only. Regressions: core_feedback_*, core_local_draft_change_run, qt_local_change_card, application_feedback_evaluation_desktop_public_path, application_address_feedback_public_path, architecture_boundaries, test_network_isolation_manifest, both composition contracts (resealed): 30/30 pass after merging main."}}]
---

# Fix accepted items in one run

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0123](../../rfcs/RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md), criteria `AC02`, `AC03`, `AC04`, `AC08`.

One change run over the items whose disposition is Fix, under RFC-BPR-0115's grant and fix-run rules; the per-item report; attribution of changed files to items shown as a claim, and the unattributed mark; the single item's Fix; and Check the fix per item and for all fixed items. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

A fixture agent that fixes several items, fails one, changes a file it attributes to none and attributes one file to two items, against real temporary worktrees. Keep and Revert keep RFC-BPR-0115's tests.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Stands as the operation Implement starts; it keeps its own press as a tool (P21). Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Implementation 2026-12-10

Built on the lane `claude/rfc-implementation-amendments-d304ae`.

- Core (`bpr/core/feedback_fix.hpp`, records in
  `feedback_evaluation_record.hpp`): the candidates (every item decided Fix),
  `with_proposals_accepted` for Implement, the brief, the answer reader, the
  report kept with the draft (`local_draft::FeedbackFix`, an optional wire
  field `feedback_fix`, so older drafts encode the same), attribution per
  changed file, and Check the fix per item and for every fixed item.
- The brief (AC02): the question is the same words whatever the
  conversations say ("Fix the review feedback accepted on this pull request:
  N items."); the reviewers' words, the chosen dispositions and the
  evaluation's plans follow as marked quoted data (`bpr-feedback-items`,
  `bpr-feedback-plans`), sent after the author's turn and kept on no turn.
  `quote_feedback_items` is shared with Evaluate feedback's brief.
- The run (AC03): `change_run_kind::fix_feedback` through RFC-BPR-0115's
  change host, under its grant and fix-run rules (Make no commit); the
  report is kept in the same draft write as the Changes session's turns,
  with the latest candidate's ordinal, so Check the fix is offered only on a
  candidate after the fix.
- Attribution (AC04): Feedback shows the run's changes on its own
  `local_change_card` with each file's items as the agent's claim ("For …,
  the agent says.") and "Attributed to no item." for a file no item names;
  each item shows changed, could not with the reason, or not reported.
- Implement (RFC-BPR-0145) is enabled: it takes the proposal as shown in one
  write and briefs the run from the same list.
- Qt: Fix accepted items (N), Check all fixes (N), and on each item Fix /
  Fix again and Check the fix, all in the agent accent; the report and the
  check's claim in the agent's ink. `frontend-design:frontend-design` was
  loaded before the Qt work: no new colours or style sheets.
- AC08: nothing commits, resolves, posts or marks an item Done; the course
  asserts that no run is a Git run and HEAD does not move.

Verification: `core_feedback_fix`, `application_feedback_fix_desktop_public_path`
(real window and local-draft composition, real Git worktree, the fixture
agent fixing in the worktree), with the evaluation and workflow courses as
regressions.
