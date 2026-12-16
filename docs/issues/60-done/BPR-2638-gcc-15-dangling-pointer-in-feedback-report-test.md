---
schema: "implement-rfc.card.v1"
id: "BPR-2638"
title: "GCC 15 refuses tests/core/feedback_report_tests.cpp with -Werror=dangling-pointer, so the Ubuntu qualification build stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2638--BPR-2638--1ac05bb2b095.json","found_by":"0.6.0 release build 167, ubuntu26-x64 qualification-release and dev compile (GNU 15.2.0), keep-going scan","related_cards":["BPR-2635","BPR-2637"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"A keep-going GNU 15.2.0 build of the qualification-release and dev trees for build 167 reported this file as the only dangling-pointer error (173:9, temporary at 162:56). The fixed file compiles without diagnostics with the same qualification-release command line (-O3 -Werror)."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: the feedback report core test passes."}}]
---

# BPR-2638: GCC 15 dangling-pointer error in the feedback report test

## What is wrong

`test_request_identity` passed a braced list straight into
`begin_feedback_suggestions` and compared the result inside `expect(...)`.
GCC 15 warns `-Wdangling-pointer`, which `-Werror` makes fatal. AppleClang
and MSVC accept the file. Same pattern as BPR-2635 and BPR-2637; this file
arrived with BPR-2634 after the build 166 scan.

## Fix

The asked items and the refused request are named locals (`busyAsked`,
`busy`) before the `expect`. No warning is suppressed and no product code
changes. The keep-going scan of build 167 found no other site.
