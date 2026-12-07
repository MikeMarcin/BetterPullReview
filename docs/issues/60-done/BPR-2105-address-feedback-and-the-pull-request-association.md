---
schema: "implement-rfc.card.v1"
id: "BPR-2105"
title: "Address feedback and the pull request association"
status: "Done"
rfcs: ["RFC-BPR-0122"]
depends_on: ["BPR-2021", "BPR-2030"]
metadata: {"criteria":["AC01","AC02","AC03"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0001-address-feedback-and-the-pull-request-association.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"e29365457","evidence":{"kind":"command","detail":"core_address_feedback (a Returned row and an authored header with the same facts offer it; another author's pull request, an ignored row and a local-only draft offer none); qt_review_landing_model, qt_home_list_scale_100/125/200, qt_workbench_window_scale_100; application_address_feedback_public_path prints ATTENDED_ADDRESS_FEEDBACK_OFFERED header=1 menu=1. The press dispatches only open-draft or choose-worktree; no agent effect is reachable from it"}},{"criterion":"AC02","outcome":"pass","revision":"e29365457","evidence":{"kind":"command","detail":"application_address_feedback_public_path: matching and ahead create the associated draft and open Author on Feedback, and a second press reopens it without a folder; wrong branch and wrong repository are refused with no draft; the worktree's branch, head, status and refs are equal before and after in all six cases"}},{"criterion":"AC03","outcome":"pass","revision":"e29365457","evidence":{"kind":"command","detail":"core_address_feedback head states; the public path labels same and ahead with the commits, and refuses behind and diverged as a recovery naming both short commits and saying it moves no branch and fetches nothing; qt_drawer_surfaces_fit_scale_100/125/200 shows an associated diverged draft's recovery on Feedback"}}]
---

# Address feedback and the pull request association

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0122](../../rfcs/RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md), criteria `AC01`, `AC02`, `AC03`.

The control on a Returned row and on an authored pull request's header; opening the associated local draft on Feedback; creating an associated local draft from a chosen worktree after verifying repository and branch; and the accepted, ahead, behind and diverged head states. Nothing in the worktree changes and no agent starts. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for when the control is offered and for each head relation. The composed path on real temporary repositories: a matching worktree, one ahead, one behind, one diverged, a wrong repository and a wrong branch. The worktree is compared before and after.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Implementation record 2026-12-07

`frontend-design:frontend-design` was loaded before the Qt work. The control
reuses the surfaces it sits on: a labelled row action beside Ignore's, a
button after Ready for review in the Overview title row, a Pull Request menu
item and a Home row menu item, all named "Address feedback". Feedback is
Author's fourth tab, shown only for a local draft associated with a pull
request; for now it holds the head state (a demi-bold line, in the danger ink
for a recovery task, and a detail naming both short commits) and a note that
the conversations arrive with [[BPR-2106]].

- Core: `core/address_feedback` (`pull_request_returned`, which
  `next_move_for` now uses; `conversations_awaiting`; the two
  `address_feedback_offered` overloads; `decide_address_feedback`;
  `feedback_head_of` from a `head_relation` or from the live
  `local_worktree_status`/`local_hosted_branch`). Test
  `core_address_feedback`.
- Qt: the Home row action and menu item, the Overview header button, the Pull
  Request menu action, the Feedback tab and page, and the press: an
  associated draft opens on Feedback; otherwise the Choose Existing folder
  dialog asks for the worktree and the existing adoption verifies it
  (`decide_worktree_choice`, the same repository and branch rules as
  Prepare); a refusal leaves Feedback unopened. No agent starts, nothing
  fetches, no branch moves.
- Composition: `present_draft_state_offer` tells the window whether the
  viewer's own pull request is Returned (the accepted snapshot's waiting
  facts, plus the read's unresolved conversations awaiting the viewer).
  The composition contract's full application and production manifest
  digests are resealed with the reason.
- Public path: `application_address_feedback_public_path` drives the built
  application through the attended `--address-feedback-worktree` course on
  real temporary clones of the conversations-v1 fixture: matching, ahead,
  behind, diverged, a wrong branch and a wrong repository. Each compares the
  worktree's branch, head, status and refs before and after.

Product contract: "Address feedback" under "A worktree for my pull request".

## Evidence 2026-12-07

- `ctest --preset dev -R '^(core_address_feedback|core_home_next_move|core_author_mode|core_author_worktree)$'`: 4/4 passed.
- `ctest --preset dev -R '^application_address_feedback_public_path$'`: passed
  (ADDRESS_FEEDBACK_PUBLIC_PATH_OK; six cases).
- `ctest --preset dev -R '^(qt_workbench_window_scale_100|qt_drawer_surfaces_fit_scale_(100|125|200)|qt_review_landing_model|qt_home_list_scale_(100|125|200))$'`: 8/8 passed.
- `architecture_boundaries`, `application_review_round_trip_composition_contract`: passed.
- Format check and `tidy.py --warnings-as-errors` on the changed units, `verify_test_waits.py`, `verify_documentation.py`: clean.

AC01 to AC03 are met by the core tests and the public-path course. The
owner's look at Address feedback and the Feedback area is RFC-BPR-0122 AC07,
which belongs to [[BPR-2106]] once Feedback holds its items; this card asks
the owner nothing.
