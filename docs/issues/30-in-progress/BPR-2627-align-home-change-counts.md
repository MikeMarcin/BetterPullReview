---
schema: "implement-rfc.card.v1"
id: "BPR-2627"
title: "Align Home change counts across different row actions"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2627--BPR-2627--7844ae024b1c.json","origin":"Owner screenshot on 2026-12-14 from the 0.6.0 prerelease","kind":"defect","milestone_plan":{"id":"bpr-2627-align-home-change-counts","path":"docs/rfcs/plans/bpr-2627-align-home-change-counts/milestone-plan.json"}}
---

# Align Home change counts across different row actions

In the owner's screenshot the first two rows end both lines of figures
to the left of the other rows. [[BPR-1407]] specifies a common right edge.
The delegate in build 156 and the current tree reserves a different
width for a labelled action such as Address feedback on a Returned row.

## Acceptance

- The change figures and age and comment line share a right edge on Home
  rows offering different actions, even with the buttons hidden.
- Hover and keyboard actions stay usable without covering the figures.
  Opening, Cancel and Retry preserve the alignment.
- Check actual Home rows offscreen at the supported scales and with a
  stretched font. Preserve the placement of ordinary GitHub icons and
  Recently viewed actions.
