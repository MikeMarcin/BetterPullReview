---
schema: "implement-rfc.card.v1"
id: "BPR-2637"
title: "GCC 15 refuses tests/github_contract/github_paged_read_tests.cpp with -Werror=dangling-pointer, so the Ubuntu qualification build stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2637--BPR-2637--fb14350a34c6.json","found_by":"0.6.0 release build 166, ubuntu26-x64 qualification-release and dev compile (GNU 15.2.0), keep-going scan","related_cards":["BPR-2635"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"A keep-going GNU 15.2.0 build of the qualification-release and dev trees for build 166 reported this file as the only dangling-pointer error (4665:9, temporaries at 4638, 4640 and 4641). The fixed file compiles without diagnostics with the same qualification-release command line (-O3 -Werror)."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: the paged read contract test passes."}}]
---

# BPR-2637: GCC 15 dangling-pointer error in the freshness read test

## What is wrong

`test_freshness_read` compared the read stamp against braced `std::vector`
temporaries inside `expect(...)`. GCC 15 warns `-Wdangling-pointer`, which
`-Werror` makes fatal. AppleClang and MSVC accept the file, so only the
Ubuntu builds broke. This is the same pattern as BPR-2635.

## Fix

The three expected vectors are named locals (`expectedThreads`,
`expectedCheckRuns`, `expectedStatuses`) declared before the `expect` calls.
No warning is suppressed and no product code changes. The keep-going scan
found no other site.
