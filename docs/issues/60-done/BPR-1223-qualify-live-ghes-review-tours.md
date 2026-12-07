---
schema: "implement-rfc.card.v1"
id: "BPR-1223"
title: "Qualify live GHES review tours"
status: "Done"
rfcs: []
depends_on: ["BPR-1013"]
metadata: {"standalone_follow_up":true,"owner_amendment":"r2-20260927-close-implemented-scope","originating_pack":"bpr-review-tour-v1","originating_rfcs":["RFC-BPR-0039","RFC-BPR-0040","RFC-BPR-0041","RFC-BPR-0042","RFC-BPR-0043"],"original_criteria":["AC40-07","AC41-04","AC41-06","AC42-08"],"source_card":"BPR-1013","excluded_from_terminal_scope":true,"triage_20261207":{"date":"2026-12-07","disposition":"wont-qualify","reason":"Owner decision: GHES qualification is dropped; GHES product support and code stay.","owner_quote":"GHES runs are never going to be qualified on this public repo so there's no point in waiting for them. We just fix bugs as they are reported."}}
---

# BPR-1223: Qualify live GHES review tours

## Owner amendment and retained obligation

Standalone follow-up under the owner's 2026-09-27 instruction: “Just close and land it on main anyways, can file the GHE stuff as blocked follow-ups.” The [r2 mandate](../../verification/RFC-BPR-0039-0043.owner-closeout-r2.md) accepts only the verified implementation. This card remains Blocked; no external qualification is passed by that scope change.

## Required course and blocker

Run the existing manual qualification course on an explicitly approved disposable GHES PR, naming the exact hostname/version and author/reviewer accounts. Qualify every one of the eleven operation rows separately for native HTTPS and each admitted transport; no generic GHES support claim is sufficient. Cover pending line/multiline and off-hunk batches, mixed pending file-thread support, standalone fallbacks, pending comment/root edits, COMMENT submission, ambiguous-result reconciliation, published maintenance, description-body edits, website-only navigation/replies and clean-profile reimport. Keep unsupported operations unavailable. No designated GHES host/version/target or accounts have been supplied.

Use the [existing qualification course](../../verification/RFC-BPR-0039-0043.manual-course.md) and preserve the [candidate/evidence ledger](../../verification/RFC-BPR-0039-0043.md). No live mutation, inference, platform activation or unrelated predecessor work is authorized by this card alone.

## Original criteria retained verbatim

- **AC40-07:** Website-only reviewers can follow Start here → comments → Next/Previous → overview and reply normally; no invented heading fragment is needed.
- **AC41-04:** Native HTTPS and admitted `gh api` operations share normalized semantics and preserve their existing credential/authority boundaries.
- **AC41-06:** File-subject staging is qualified per exact operation; unbatchable destinations require an explicit compatibility plan and never an atomicity claim.
- **AC42-08:** A website-only user can continue and reply throughout completed updates; BPR reader deltas never mutate review status.

These original criteria require the direct evidence described above for this card's host/platform/provider slice. Shared criterion IDs on the GitHub.com and GHES cards partition host scope; neither card closes the other.

## Completion evidence

Record exact candidate, environment/host/provider identities, command or observed action, result and relevant human verdict. Unsupported/not-run rows retain their limitations; do not generalize fixture or historical evidence. This card starts with no passing qualification record.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs a live GHES host; nothing run.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closed: GHES qualification dropped by the owner (2026-12-07)

The owner, 2026-12-07: "GHES runs are never going to be qualified on this public repo so there's no point in waiting for them. We just fix bugs as they are reported."

This card closes in Done without being delivered: its remaining work is a
GHES qualification run that will not happen, and nothing here passed. No
criterion is marked passing and no evidence is inferred. GHES product support
and its code stay as they are; a GHES defect reported later gets its own
card and is fixed like any other bug.

The four criteria above stay unqualified on GHES. The GitHub.com slice ([[BPR-1222]]) and the other stations ([[BPR-1224]], [[BPR-1225]]) are unchanged.
