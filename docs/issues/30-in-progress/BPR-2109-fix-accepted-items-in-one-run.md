---
schema: "implement-rfc.card.v1"
id: "BPR-2109"
title: "Fix accepted items in one run"
status: "In Progress"
rfcs: ["RFC-BPR-0123"]
depends_on: ["BPR-2108", "BPR-2068"]
metadata: {"criteria":["AC02","AC03","AC04","AC08"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0005-fix-accepted-items-in-one-run.md"}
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
