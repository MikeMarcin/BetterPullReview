---
schema: "implement-rfc.card.v1"
id: "BPR-2106"
title: "Feedback items, their placement and dispositions"
status: "Done"
rfcs: ["RFC-BPR-0122"]
depends_on: ["BPR-2105"]
metadata: {"criteria":["AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0002-feedback-items-placement-and-dispositions.md"}
---

# Feedback items, their placement and dispositions

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0122](../../rfcs/RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md), criteria `AC04`, `AC05`, `AC06`, `AC07`.

The Feedback working area; items from unresolved conversations and from changes-requested or commenting reviews with summary text; conversations awaiting the reviewer and the resolved count; identity by conversation; placement on the candidate through the existing line mapping, with the changed-since state; private dispositions; and the return of an item on a new comment. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for item selection, identity and placement, including lines changed and lines removed since the comment. Fixture refreshes that add a comment, resolve a conversation and submit a new review. The owner's look (AC07) is an attended review on a frozen build that opens on an authored pull request with review conversations and a matching worktree.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Stands, and gains the failed-check item: one item for each required check that failed on the head, with Fix and Not from this change and no reply (RFC-BPR-0122 AC04 as amended, P27). Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Implementation record 2026-12-09

`frontend-design:frontend-design` was loaded before the Qt work. Feedback
keeps the surfaces it sits on: each item is a framed card with a demi-bold
title (who raised it and where), its marks under it (New reply or Failed
again in the highlight ink, the card's one emphasis; Outdated quiet) beside
a disposition box, then its place on the candidate or the reviewer's lines
in the fixed-width face, then its posts through the safe Markdown reader.
The conversations waiting on the reviewer follow, then the counts.

- Core: `core/feedback_disposition` (the five dispositions and the record
  kept in the local draft under the optional `feedback` key) and
  `core/feedback_items`: `select_feedback_items` (unresolved conversations
  whose latest post is not the viewer's, changes-requested or commenting
  reviews with summary text from someone else, required checks that failed
  on the head, once per name; conversations waiting on the reviewer apart;
  resolved ones counted), identity by conversation, review or check name,
  `NewReply` when a post arrives after the author's or after the comment a
  disposition was chosen against; `set_feedback_disposition` (stale and
  invalid refusals, sorted records); `feedback_item_anchor_of` and
  `place_feedback`, which place an item only when `correspond` carries its
  lines unchanged and otherwise report lines changed, ambiguous, file
  removed or unread with the reviewer's lines. Test `core_feedback_items`.
- Application: the local draft host places anchors on the latest candidate
  (reviewer lines from the commit the comment was made on, candidate lines
  from the store or the head tree) and writes dispositions to the draft. No
  GitHub write.
- Qt: Feedback's items, dispositions, Show lines (reveal in the candidate)
  and the waiting and resolved summary. Address feedback from Home now opens
  the pull request first so its conversations are read behind the draft.
- Composition: `present_feedback_source` hands the window the viewer's own
  pull request's threads, reviews and the Overview's check rows on each read.
  The composition contract's two digests are resealed with the reason.
- Public path: `application_address_feedback_public_path` now checks the
  ITEMS line: eleven items, four waiting, six resolved; all eleven placed on
  the matching worktree, one lines-changed and ten placed when the author's
  commit rewrites a commented line.

Fixture refreshes (a new comment returns a dealt-with item marked new, a
resolved conversation leaves, a new review joins) are core tests over the
same `feedback_source` the composition builds from each read.

## Evidence 2026-12-09

- `ctest --preset dev -R '^(architecture_boundaries|core_local_draft.*|core_address_feedback|core_feedback_items|qt_drawer_surfaces_fit_scale_(100|125|200)|application_review_round_trip_composition_contract|application_address_feedback_public_path)$'`: 14/14 passed.
- `freeze_attended_build_contract`: passed after `--ready` was allowed with `--open-pull-request`.
- `format.py --dry-run` and `tidy.py --warnings-as-errors` on the changed
  units, `verify_test_waits.py`, `verify_documentation.py`: clean.

AC04 to AC06 are met by the core tests and the public path. AC07, the
owner's look on a frozen build, is parked on human review.

## Parked on human review 2026-12-09

AC07, the owner's look. Frozen build root
`/Users/jaeger/bpr-2106-feedback-items.7gixlep9` (launch
`python3 /Users/jaeger/bpr-2106-feedback-items.7gixlep9/launch.py`), its
launcher's `--check` passed. Frozen from 2117ee17a999 "Park BPR-2106 on the
owner's look at Feedback (AC07)", rebased on main at b167710f3. It serves conversations-v1
(bpr-fixtures/conversations#418) with a generated worktree one commit ahead
whose commit rewrites a commented line, and opens Author on Feedback: eleven
items (ten placed, one lines changed), four waiting on the reviewer, six
resolved. The attended session is opened by the coordinator; its ID and
state directory are recorded here when it opens.

## Owner look

AC07 accepted by the owner in attended session 2d1c5af48444aeb7841f14035f14d7a3, handed back 2026-12-10.
