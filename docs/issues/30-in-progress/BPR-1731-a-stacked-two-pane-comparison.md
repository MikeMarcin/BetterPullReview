---
schema: "implement-rfc.card.v1"
id: "BPR-1731"
title: "A stacked two-pane comparison, base over head"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1726--BPR-1733--4ee9bc97752e.json","origin":"RFC-BPR-0090 adoption, 2026-10-21 (owner answers in session e5387830d18edd8d541b96e47ecbd9cb)","related_cards":["BPR-1723"],"frontend_design":"frontend-design:frontend-design loaded for RFC-BPR-0090's design frames v2","milestone_plan":{"id":"bpr-1731-stacked-comparison","path":"docs/rfcs/plans/bpr-1731-stacked-comparison/milestone-plan.json"}}
---

# BPR-1731: A stacked two-pane comparison, base over head

## Origin

The owner's note on RFC-BPR-0090's Q4 (2026-10-21, session
`e5387830d18edd8d541b96e47ecbd9cb`), verbatim: "I kind of want to say 2 pane
with top over bottom but I think that's too big of a change to land here."
Q4 itself was answered A: in one pane, Suggest change shows the head file
while editing.

## Proposal to shape

A layout with the base pane above the head pane, each full width, as a third
presentation beside split and one pane. It needs its own design: how the
link map and the shared scroll work vertically, where the drawer sits, and
whether Suggest change edits the lower pane as RFC-BPR-0090 edits the right
one.

## Acceptance criteria

- AC1: An RFC or owner decision shapes the layout before any code.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. An idea waiting for an RFC or an owner decision (its AC1); no layout work has been done.
This is a read-only tracker audit: it changes no status, folder or metadata.
