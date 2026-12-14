---
schema: "implement-rfc.card.v1"
id: "BPR-2627"
title: "Align Home change counts across different row actions"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2627--BPR-2627--7844ae024b1c.json","origin":"Owner screenshot on 2026-12-14 from the 0.6.0 prerelease","kind":"defect","milestone_plan":{"id":"bpr-2627-align-home-change-counts","path":"docs/rfcs/plans/bpr-2627-align-home-change-counts/milestone-plan.json"}}
acceptance: [{"criterion":"Change figures and history align in rows with different actions","outcome":"pass","revision":"6b0a249f1cd595fde57de8cb1fed8b68014965bb","evidence":{"kind":"observation","detail":"Five synthetic rows at 125% scale. Prerelease delegate right edges 773, 773, 869, 869, 869. Corrected delegate 869 on every row. Inspected icon and labelled action renders."}},{"criterion":"Hover, focus and opening leave actions usable and numbers unobscured","outcome":"pass","revision":"6b0a249f1cd595fde57de8cb1fed8b68014965bb","evidence":{"kind":"command","detail":"The Home list test clicked Address feedback on the correct PR, checked the hovered icon, Cancel, Retry and Unignore. Four public-path checks plus the landing model and architecture passed."}},{"criterion":"Check normal and stretched fonts at the supported scales","outcome":"pass","revision":"6b0a249f1cd595fde57de8cb1fed8b68014965bb","evidence":{"kind":"command","detail":"The 100, 125 and 200 scale Home list cases and the oversized Home public path passed at default stretch and 125 percent. Recently viewed retains its separate icon and time."}}]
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

## Verification on 2026-12-14

The regression in `qt_home_list_scale_100` failed the common right
edge assertion before the correction. The Qt delegate now reserves
the same icon width for both kinds of row. Address feedback and
Unignore use the space before the figures. The same measurement
places the real button and reserves space for the title.

On macOS, a separate offscreen comparison used five synthetic rows in
the dark theme at 125% scale. I linked the same Home fixture once with
the delegate from `0c428cc4b` (build 156) and once with the correction.
The right edges of the figure rectangles in logical pixels were
773, 773, 869, 869, 869 before and 869 on all five afterward.
I inspected both the GitHub icon and the Address feedback button.
The comparison used the frontend-design skill.

The following 14 checks passed on revision `6b0a249f1`.

- `qt_home_list_scale_100`, `qt_home_list_scale_125`,
  `qt_home_list_scale_200` and `application_home_oversized_public_path`
  passed with ordinary text and with `BPR_TEST_FONT_STRETCH=125`.
  The list checks cover keyboard focus, a real button click, hover,
  opening, Cancel, Retry, Unignore and Recently viewed.
- `application_feedback_response_desktop_public_path`,
  `application_home_open_feedback_public_path`,
  `application_home_return_public_path`,
  `application_address_feedback_public_path`, `qt_review_landing_model`
  and `architecture_boundaries` passed.

I repeated the three Home list checks and all five public paths above
on macOS at `6b42ff0b1` with `stress.jitter_seed` set to 2627, two
competing jobs, 125% font stretch and time scale 3. All eight passed.
