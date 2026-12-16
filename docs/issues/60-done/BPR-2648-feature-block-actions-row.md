---
schema: "implement-rfc.card.v1"
id: "BPR-2648"
title: "A Feature block's Draft comment is cut off at the box's left edge in a 280-pixel drawer at large text"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux","mac","windows"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen, windows style), source f79cfcad1, reproduced alone","related_cards":["BPR-2227"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"4387e4d98","evidence":{"kind":"command","detail":"Root cause: markdown_code_block::arrange lays a Feature block's actions right to left before Wrap with no lower bound. In application_composed_drawer_fit_scale_{100,200}, state agent-answered-text-200 at 280, the 218-pixel box put the 172-pixel Draft comment at x=-10 (Wrap at 166)."}},{"criterion":"AC2","outcome":"pass","revision":"4387e4d98","evidence":{"kind":"command","detail":"Fixed: application_composed_drawer_fit_scale_{100,200} pass on Ubuntu 26.04 and on macOS dev."}}]
---

# BPR-2648: a Feature block's actions take their own row when they do not fit

## What is wrong

A Feature block's header ([[BPR-2227]]) lays its actions right to left
before Wrap and Copy, with no lower bound. In the composed drawer course at
200% text in a 280-pixel drawer the code box is 218 pixels wide. Wrap sits
at 166, and the 172-pixel "Draft comment" started at x=-10, outside the box.
The course failed with "cut off: QToolButton 'agentFeatureBlockKeep' "Draft
comment" spans -10..162". DejaVu Sans on Ubuntu is wider than the macOS
system font, so the button just fitted on macOS. The layout has no bound on
any platform: a longer label, or a narrower box, cuts it there too.

## Fix

`markdown_code_block` measures its actions. When they do not fit between
the code glyph and Wrap, they take a second header row of their own under
the name, right-aligned. The name then has the first row up to Wrap.
`height_for` counts the second row, so the reader makes room for it.
`redress` measures the box again when a new action label moves the actions
between one row and two, for example Draft comment becoming Drafted. Wider
boxes keep one row, as before.
