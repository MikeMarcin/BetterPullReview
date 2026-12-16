---
schema: "implement-rfc.card.v1"
id: "BPR-2635"
title: "GCC 15 at -O3 refuses tests/core/feedback_workflow_tests.cpp with -Werror=dangling-pointer, so the Ubuntu Release qualification build stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2635--BPR-2635--59ec7bc38617.json","found_by":"0.6.0 release build 165, ubuntu26-x64 qualification-release compile (GNU 15.2.0)","related_cards":["BPR-2571","BPR-2607"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"GNU 15.2.0 with the qualification-release flags (-O3 -Werror -Wall -Wextra) on the unchanged file reproduces 'dangling pointer to an unnamed temporary may be used' at 221:9 for the temporary at 168:172; the fixed file compiles without diagnostics."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: core_feedback_workflow passes."}}]
---

# BPR-2635: GCC 15 dangling-pointer error in the feedback workflow test

## What is wrong

`test_iteration` compared results against braced `std::vector` temporaries
inside `expect(...)`. GCC 15 at `-O3` cannot prove the temporary outlives
the comparison and warns `-Wdangling-pointer`, which `-Werror` makes fatal.
AppleClang and MSVC accept the file, so only the Ubuntu release build broke.

## Fix

The two expected vectors are named locals (`trimmed`, `words`) declared
before the `expect` calls. No warning is suppressed and no product code
changes.
