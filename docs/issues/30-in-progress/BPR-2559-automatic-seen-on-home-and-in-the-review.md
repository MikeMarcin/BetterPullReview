---
schema: "implement-rfc.card.v1"
id: "BPR-2559"
title: "The automatic Seen on Home and in the review"
status: "In Progress"
rfcs: ["RFC-BPR-0140"]
depends_on: ["BPR-2552", "BPR-2553", "BPR-2558"]
metadata: {"criteria":["AC01","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0009-automatic-seen-on-home-and-in-the-review.md"}
---

# The automatic Seen on Home and in the review

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0140](../../rfcs/RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md), criteria `AC01`, `AC06`, `AC07`, `AC08`, `AC09`.

Babysit on a reviewed pull request and the setting that babysits every pull request I review; the background read of the two heads into the existing Git cache when a babysat reviewed pull request's head moves; the classification of every file then, not on presentation; the automatic Seen for commits only, which never marks a comment read; the row's sentences for all-uninteresting, some-interesting, a dismissed approval and a new request; Show as new on the row; the origin shown on a carried file. Establish, do not assume: whether the row's Seen and the comments' read marks can be separated in the existing state, since today's Seen marks both. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests for the background read and its bounds. Qt tests through the composed window for the row and the review's progress. The owner's look (AC09) is an attended review on a frozen tests-on build whose fixture serves a reviewed, babysat pull request with an update that merges the base and changes one file.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
