---
schema: "implement-rfc.card.v1"
id: "BPR-2601"
title: "Requesting a reviewer who is already on the pull request says so and offers a re-request"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2601--BPR-2601--f861799a2510.json","kind":"bug","found_by":"owner, 2026-12-09","related_cards":["BPR-1804","BPR-1809"]}
acceptance: [{"criterion": "Overview's Request review (People, status drawer) never sends a plain request for someone already requested or who has reviewed: it says they are already on the review and offers Request re-review (for someone who reviewed) or nothing to do (someone still requested)", "outcome": "pass", "revision": "2eac1452e", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_reviewer_request|qt_pull_request_overview_page|application_reviewer_request_contract|application_review_round_trip_composition_contract|architecture_boundaries|command_correctness_registry_contract)$'", "detail": "Core (test_rows_put_suggestions_first_and_never_the_author, test_choosing_asks_once_and_says_what_came_of_it): people on the review lead the rows, even past the thirtieth match. Choosing someone requested is already_requested with no effect and no offer. Choosing a reviewer is already_reviewed with no effect and RerequestOffer set. rerequest_reviewer asks once (Rerequest) only for the offered reviewer, refuses not_offered, busy and closed, and is said rerequested. The offer goes on another choice, on a query that no longer lists them, on a read listing them requested, and on close. Qt (test_reviewers_are_requested_from_people): On this review, Suggested and Everyone who can review headings. Rows say Reviewed or Requested in words and accessible text. The line says 'bea already reviewed this pull request. Nothing was sent.' and offers Request re-review (StrongFocus, named 'Request a re-review from bea'). Click or Space only dispatches the rerequest gesture. A requested person: 'rui is already requested to review. Nothing was sent.' with nothing offered. Composition on github-com and ghes-3.18: REVIEWER_REREQUEST_EVIDENCE:11 (choosing the fixture's reviewer asks nothing and offers Request re-review; pressing it asks once), plus the existing 1111 markers with the new already-requested line. All six rows pass. frontend-design:frontend-design loaded before the Qt work."}}]
---

# BPR-2601: Requesting a reviewer who is already on the pull request

Owner, 2026-12-09: "I'm able to add someone to a review as a reviewer even if
they're already on it from overview status drawer... Should have probably said
so and asked if I wanted to request a rereview."

## Done (2026-12-09)

Before this change, choosing a reviewer in the picker sent a re-request
straight away. The row's only hint was a faint "Ask again" word. Now:

- The picker lists the people already on the review first, under "On this
  review". Each says Requested or Reviewed.
- Choosing someone requested says "<login> is already requested to review.
  Nothing was sent." Nothing else is offered.
- Choosing someone who reviewed says "<login> already reviewed this pull
  request. Nothing was sent." The line offers **Request re-review**, the only
  way to ask them again. It uses the same one-shot request path as before.
- The decision is the core's (`choose_reviewer`, `rerequest_reviewer`,
  `reviewer_picker_state::RerequestOffer`). Qt only presents the offer and
  dispatches the `rerequest` gesture.

Offscreen renders (light) from `qt_pull_request_overview_page` with
`BPR_REVIEWER_PICKER_RENDER_DIR`: `people-reviewer-picker-list-light.png`,
`people-reviewer-picker-already-reviewed-light.png` and
`people-reviewer-picker-already-requested-light.png`.

The picker still lists only people GitHub returns as candidates. Someone
requested or reviewed who is no longer assignable shows in People but not in
the picker.
