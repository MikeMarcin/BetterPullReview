---
schema: "implement-rfc.card.v1"
id: "BPR-0944"
title: "Keep the available later file when the earlier side is missing, and explain it in the left pane"
status: "Backlog"
rfcs: []
depends_on: []
priority: P1
metadata: {"source":"BPR-0943 exact selected endpoint diagnosis","decision_required":"product comparison contract","owner_deferral":"2026-09-20 RFC-0013 closeout amendment; investigate later, do not implement in the selected-diff closeout","origin_rfc":"RFC-BPR-0013","mandate_revision":"r4","disposition":"owner-deferred follow-up; not an RFC0013 closeout dependency","trimmed_20261207":"AC1-AC3 moved to BPR-1560 (Done); AC4 and AC5 remain"}
---

# Keep the available later file when the earlier side is missing, and explain it in the left pane

## Trimmed to AC4 and AC5 (2026-12-07)

[[BPR-1560]] (Done) took this card's AC1 to AC3: Whole PR now compares from
the merge base GitHub names for the head and the base branch tip, as GitHub's
Files changed does, with its acquisition, unavailable behaviour and the
diverged, rename and force-push courses. What is left here is the
presentation of a comparison whose earlier side is missing, which no code
does yet (hygiene audit, 2026-11-15). The original AC1 to AC3 text is in this
card's history before this change.

## The request

The owner's 2026-09-20 screenshot (inspected outside the checkout; no
private paths, OIDs, bytes or pixels are kept) showed the missing-earlier
refusal clearing both panes and placing its explanation above them. The owner
wants the available right-side file to stay useful and the missing-earlier
explanation to occupy the left pane. [[BPR-0943]] made the missing selected
endpoint explicit; it must stay explicit, never silently substituting another
commit or rewriting a retained anchor.

## Owner-deferred follow-up — 2026-09-21

Owner amendment r4 transferred this work out of RFC-BPR-0013's terminal
acceptance; the
[amended RFC](../../rfcs/RFC-BPR-0013-performance-resilience-resource-limits.md#owner-amendment-r4--2026-09-21)
and [ledger](../../verification/RFC-BPR-0013.md#owner-amended-closeout-r4--2026-09-21)
retain its origin. It is no RFC's closeout dependency.

## Acceptance

- AC4: When the earlier selected material is unavailable but the later file is
  verified and readable, preserve/render the available right-side file rather
  than clearing both panes. Keep the partial/unavailable comparison explicit;
  do not fabricate a two-sided diff, correspondence or publication anchor.
- AC5: Put the missing-earlier explanation in the left pane, with accessible
  text and appropriate dark/light/high-contrast presentation. Prove loading,
  cancellation, file/epoch changes and recovery cannot retain stale source or
  stale explanations through the production composition and safe native renders.

Load `frontend-design:frontend-design` before the Qt work. An owner look on a
frozen build with a fixture that holds a missing-earlier file closes AC5's
presentation.
