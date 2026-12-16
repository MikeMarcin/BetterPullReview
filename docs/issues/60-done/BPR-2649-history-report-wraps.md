---
schema: "implement-rfc.card.v1"
id: "BPR-2649"
title: "A local history run's Git report line is cut to one line in the narrow tour chat when it wraps"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux","mac","windows"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen, windows style), source f79cfcad1, reproduced alone","related_cards":["BPR-2070"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"7ee904aad","evidence":{"kind":"command","detail":"Root cause: in application_local_history_{merge_target,rebase}_desktop_public_path the line 'Combined with target changes: README.md' was 252 wide and 20 high, but needed 28 at that width (two lines in DejaVu Sans). local_change_card set the report line's policy to Ignored/Preferred as a whole, which dropped the word-wrapped QLabel's height-for-width flag. The layout gave it its one-line hint."}},{"criterion":"AC2","outcome":"pass","revision":"7ee904aad","evidence":{"kind":"command","detail":"Fixed: application_local_history_{merge_target,rebase,squash}_desktop_public_path pass on Ubuntu 26.04 and on macOS dev."}}]
---

# BPR-2649: a wrapped Git report line keeps its height in the narrow chat

## What is wrong

After a local merge, rebase or squash ([[BPR-2070]]), the tour's side chat
shows the run's Git report, one label per line. So that a long line never
widens the narrow chat, `local_change_card` gives each line the size policy
`Ignored, Preferred`. Setting the policy whole drops the height-for-width
flag that `setWordWrap(true)` had set on the label. The layout then gives
the line its one-line hint. In DejaVu Sans "Combined with target changes:
README.md" wraps to two lines at 252 pixels and was cut to the first. The
course failed with "the report fits the narrow chat" (abort). In the macOS
system font the line fits on one line, so nothing showed there.

## Fix

The policy keeps height for width (`QSizePolicy::setHeightForWidth(true)`)
while still ignoring the line's width, so a wrapped line gets its full
height.
