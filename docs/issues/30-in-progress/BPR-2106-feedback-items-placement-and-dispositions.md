---
schema: "implement-rfc.card.v1"
id: "BPR-2106"
title: "Feedback items, their placement and dispositions"
status: "In Progress"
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
