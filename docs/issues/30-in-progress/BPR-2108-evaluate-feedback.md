---
schema: "implement-rfc.card.v1"
id: "BPR-2108"
title: "Evaluate feedback"
status: "In Progress"
rfcs: ["RFC-BPR-0123"]
depends_on: ["BPR-2106", "BPR-2026"]
metadata: {"criteria":["AC01","AC02","AC07","AC08"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0004-evaluate-feedback.md"}
---

# Evaluate feedback

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0123](../../rfcs/RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md), criteria `AC01`, `AC02`, `AC07`, `AC08`.

The read-only run over open or selected items; the proposed disposition, reason and plan per item, marked as the agent's; accept per item and for all; the not-evaluated state; reviewers' text carried as marked quoted data in the brief; and the built-in prompt `local-draft.feedback-evaluate`. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

A fixture agent returning each disposition, a partial answer and no answer. A conversation that contains an instruction to the agent: the launch arguments, grant and run kind are compared with a run without it and are equal. Prompt tests in the shape of the existing writing-hook ones.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Stands. The evaluation must be able to take a further read-only turn from the author's words, for Iterate… on the proposal (P24). Establish, do not assume, whether a further turn of the same session is possible or Iterate… must brief a fresh run with the last proposal and the author's words. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).
