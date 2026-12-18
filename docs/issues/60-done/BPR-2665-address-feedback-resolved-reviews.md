---
schema: "implement-rfc.card.v1"
id: "BPR-2665"
title: "A review whose conversations are all resolved is not feedback to answer"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-17: \"I'm getting reviews in address feedback even though everything underneath the review has been resolved. There's no to mark the review itself resolved so that comment should be treated as resolved if all it's children are resolved.\"","related_cards":["BPR-2106","BPR-2563"],"related_rfcs":["RFC-BPR-0122"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "c605ac695", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_(address_feedback|feedback_.*|replies_view)$'", "detail": "20 of 20 pass. core_feedback_items test_settled_reviews: R1 (two resolved conversations it opened) and R2 (a reply in a resolved conversation) are not items; R3 (open), R4 (a reply in an open conversation), R5 (outdated and open) and R6 (summary, no conversation) stay; Resolved is 2; reopening one of R1's conversations brings R1 and R2 back; unread conversations give all six; a settled review's disposition record does not bring it back. A mutant that never matches a comment's review fails 'a review whose conversations are all resolved is settled'."}}, {"criterion": "AC2", "outcome": "pass", "revision": "c605ac695", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_(address_feedback_public_path|feedback_evaluation_desktop_public_path)$' (three runs, then three more of the first)", "detail": "application_feedback_evaluation_desktop_public_path 3 of 3: a github_pull_request_snapshot whose comments name PRR_settled (two resolved threads) and PRR_open (one open thread), mapped by application::feedback_source_of and shown, offers review:PRR_open and thread:RT3 and not review:PRR_settled, Resolved 2. application_address_feedback_public_path 5 of 6: one run failed in its wrong-repository case before any Feedback list (ATTENDED_ADDRESS_FEEDBACK_ASKED ... choose=0, the Workflow's Choose Existing not yet seen); the other five, including the next five in a row, pass with items=11, awaiting=4, resolved=6 unchanged (conversations-v1 serves no reviews). On BPR-Test #256 the REST review node_id equals GraphQL's pullRequestReview{id} on its thread comments (PRR_kwDOTyvof88AAAABeO118A), the identity the join relies on."}}, {"criterion": "AC3", "outcome": "pass", "revision": "c605ac695", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check && ctest --preset dev -R '^(application_composition_source_contract|application_review_round_trip_composition_contract|test_waits_contract)$' && python3 scripts/verify_documentation.py --root .", "detail": "clang-format 22.1.8: formatting check passed on 2808 files; the three contracts pass (no src/app file changed, the round-trip digest stands); the documentation gate reports only the card's placeholder id until BPR-2665 is allocated. The full dev build compiled every translation unit; some Qt and application test executables failed to link when the volume ran out of space (other tasks' scratch clones), so those unrelated targets were dropped from the scratch tree and the verified targets were built alone."}}]
---

# BPR-2665: A review whose conversations are all resolved is not feedback to answer

## What the owner asked

2026-12-17:

> I'm getting reviews in address feedback even though everything underneath
> the review has been resolved. There's no to mark the review itself resolved
> so that comment should be treated as resolved if all it's children are
> resolved.

## What was there

`core::select_feedback_items` made an item of every submitted review that
requested changes or commented with summary text ([[BPR-2106]], RFC-BPR-0122
AC04). It knew nothing of which conversations a review held: the host's
`feedback_threads_of` dropped the review each comment was submitted with,
although GitHub's read already names it (`pullRequestReview{id}`,
`github_comment_observation::ReviewNode`). A review stayed an item after every
conversation under it was resolved, and GitHub offers no way to resolve the
review itself.

## Change

- `core::feedback_post_input` gains `Review`: the review the comment was
  submitted with, as GitHub names it (empty when not read).
  `application::feedback_threads_of` fills it from the comment's
  `Observation.ReviewNode`; the review's own `Id` is the same node identity.
- The core decides (`select_feedback_items`): a review's conversations are
  the threads holding a comment it submitted, the threads it opened and those
  it replied in. A review with at least one, all resolved, is **settled** and
  is not an item.

Behaviour decisions, recorded as an owner correction in RFC-BPR-0122 and in
the product contract's Feedback paragraph:

- **A review with a summary and no conversation of its own** stays an item by
  its summary alone, as before. Nothing in the product contract says
  otherwise, and the owner's report is about reviews with children.
- **An outdated conversation still open** is not resolved and keeps its
  review, as an outdated open conversation is an item today.
- **Conversations not read** (`ThreadsRead` false) settle nothing: the review
  is listed as before.
- A settled review adds nothing to the resolved count (its conversations are
  already counted). A disposition chosen for it is kept in the draft and not
  shown, like any item no longer listed. A conversation reopened on GitHub
  brings the review back under the same identity.

No Qt or `src/app` file changed, so the round-trip composition digest stands.

## Acceptance

- **AC1** Without Qt, a review whose conversations are all resolved (opened
  or replied in) is not an item; one with an open or outdated-open
  conversation, or none, stays; a reopened conversation brings it back;
  unread conversations settle nothing; a settled review's disposition does
  not bring it back (`core_feedback_items`).
- **AC2** Through the read's mapping and the window, a review whose
  conversations GitHub reports resolved is not on the Feedback report and one
  with a conversation still open is
  (`application_feedback_evaluation_desktop_public_path`); the composed
  Address feedback course is unchanged
  (`application_address_feedback_public_path`).
- **AC3** Format, the composition contracts, the waits contract and the
  documentation gate pass.
