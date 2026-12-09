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

## Progress

Established: the row's Seen and the comments' read marks are separate
state. `queue_seen_intent` sets only `queue_item_facts::SeenHead`; the
window's Seen dispatch reads the comments afterwards
(`read_conversations_seen`, [[BPR-2476]]). An automatic Seen applies the
intent alone and reads no comment.

Done on the lane (first slice): core `babysat_role` (authored, reviewed),
`babysit_offered`, `babysit_on_review` and the setting
`babysitting_state::BabysitReviewed` (off); a reviewed pull request raises
only Not watched and acts on nothing; `babysat_updates_due`,
`decide_babysat_update` (Seen only when every changed file is uninteresting
and Seen is mine to say, never on a dismissed approval or a new request),
`show_babysat_update_as_new`, `babysat_update_note` (the row's sentences)
with one log entry each; the SQLite babysitting store keeps the role, the
update and the setting in their own tables; the host's `reviewed`,
`set_babysit_reviewed`, `updates_due`, `decide_update` and `show_as_new`;
the queue host's `unsee`; Qt offers Babysit on a reviewed row, says the
update on the row, offers Show as New on a row babysitting marked seen, and
Settings has "Babysit every pull request I review".

Second slice (2026-12-09):

- AC01 hook. A published review (the review submission's publication
  observer, the same moment its reread takes the row out of Needs me)
  calls `babysitting_host::reviewed` and records my returning point
  (`returning`: the accepted head and its merge base). A Seen I press
  records it too.
- The background reader (`babysat_update_reader`, profile-owned). It is a
  `github_window_read_host` under the profile's accepted session, whose
  handoff binds smart Git exactly as a window's does, handed to an
  `epoch_application_host` on the profile's epoch actors and catalogs (as
  the review agent runtime's). The catalog gives the repository one cache
  scope and the Git cache keeps one clone per scope
  (`<data>/repositories/v1/<scope>.git`), so the reader fetches into the
  review window's clone. `application_babysat_update_public_path`
  compares the two scopes and checks the directory. The reader reads both
  ends (returning head against its merge base, new head against its merge
  base) through `resolve_returning_change` and classifies off the
  decision lane. An all-uninteresting update applies `queue_seen_intent`
  alone, with no comment read.
- AC07. The update keeps each changed uninteresting file and its reason.
  The window passes that reason on the file's material observation, so
  the ledger host carries the receipt with `carry_babysat` durably. The
  review's Private progress shows "Carried by babysitting: <why>." and
  offers Show as new on a carried file.

Not supplied by the reader yet: generated and excluded files (always
interesting, the safe direction), and my diff options (exact
whitespace). Still to do: the AC09 look, then the closeout in BPR-2560.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
