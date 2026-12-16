---
schema: "implement-rfc.card.v1"
id: "BPR-2655"
title: "GCC 15 refuses tests/sqlite_contract/review_mutation_recovery_storage_tests.cpp with -Werror=maybe-uninitialized, so the Ubuntu qualification build stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/ BPR-2655--BPR-2655--d41f114b8b65.json","found_by":"0.6.0 release build 170, ubuntu26-x64 qualification-release compile (GNU 15.2.0), keep-going scan","related_cards":["BPR-2635","BPR-2637","BPR-2638","BPR-2651"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"A keep-going GNU 15.2.0 build of the qualification-release and dev trees for build 170 reported this file as the only error (maybe-uninitialized on the off_hunk_fact_key host string, declared at 1127:36). The fixed file compiles without diagnostics with the same qualification-release command line (-O3 -Werror). Splitting the expect alone did not clear it."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: the review mutation recovery storage test passes."}}]
---

# BPR-2655: GCC 15 maybe-uninitialized key in the recovery storage test

## What is wrong

`test_reopening_a_current_journal_writes_nothing`, extended by BPR-2651,
built an `off_hunk_fact_key` with a nested designated initializer. GCC 15
at `-O3` reports the key's host string as maybe uninitialised in its
destructor, and `-Werror` makes that fatal. AppleClang and MSVC accept
the file.

## Fix

The key is default-constructed and filled field by field, with a comment
naming the reason. No warning is suppressed and no product code changes.
The keep-going scan of build 170 found no other site.
