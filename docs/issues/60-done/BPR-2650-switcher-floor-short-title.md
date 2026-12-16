---
schema: "implement-rfc.card.v1"
id: "BPR-2650"
title: "The switcher fold course expects glyphs at the floor where BPR-2512 keeps the names beside a short whole title"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen, windows style), source f79cfcad1, reproduced alone","related_cards":["BPR-2197","BPR-2512"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"a6601455f","evidence":{"kind":"command","detail":"Root cause: at the 900-pixel floor (review bar hint 833, so the platform floor stands) with the short title 'Search results', the switcher showed every name (285 pixels), with the name 'bpr-fixtures/engine  #214 Search results' whole. BPR-2512's rule keeps the names while the room holds the whole name. The course's floor check, written for BPR-2197 before that rule, wanted glyphs. In the macOS and Windows fonts the room is short of that, so they fold."}},{"criterion":"AC2","outcome":"pass","revision":"a6601455f","evidence":{"kind":"command","detail":"Fixed: qt_workbench_title_row_scale_{100,125,200} and qt_workbench_window_scale_{100,125,200} pass on Ubuntu 26.04 and on macOS dev."}}]
---

# BPR-2650: the switcher's floor check follows BPR-2512's rule

## What is wrong

`test_the_switcher_folds_to_glyphs` ([[BPR-2197]]) resizes the window to
its floor for each of three names and expects the glyphs, then reads the
glyphs' inks. Since [[BPR-2512]] every mode keeps its name while the room
holds the whole name. On Ubuntu the floor is the platform's 900 pixels. In
DejaVu Sans the short name `bpr-fixtures/engine  #214 Search results` fits
whole beside all five names. The product followed its rule and the course
failed "at the floor the switcher shows its glyphs", in the title-row and
window courses at every scale.

## Fix

At the floor, the course now accepts either the glyphs or every name
beside the whole name (the label's text equals its tooltip). It reads the
glyphs' inks wherever the glyphs show, and requires both long names to
reach them at the floor. Product code is unchanged.
