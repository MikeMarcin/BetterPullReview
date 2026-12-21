---
schema: "implement-rfc.card.v1"
id: "BPR-2702"
title: "Release 0.6.0 build 191: test_waits_contract refuses the fixed sleep in git_cache_contract's Windows scanner-handle check"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 191 (origin/main 577e60f48): test_waits_contract failed on every platform, 'tests/git_contract/git_cache_contract_tests.cpp: fixed_sleep 3 > ratchet 2'","related_cards":["BPR-2701","BPR-2535","BPR-2536"],"release_tree_action":"None for the shipped binary: the new hook is compiled only under BPR_INSTALLED_GIT_CACHE_FAULT_INJECTION, which only the git_cache_contract test target defines"}
acceptance: [{"criterion":"AC1: the scanner-handle check waits on the cache's refusal, not on time, and the test-waits ratchet is not raised","outcome":"pass","revision":"fix/git-cache-test-wait","evidence":{"kind":"command","detail":"python3 scripts/verify_test_waits.py --root . printed TEST_WAITS_OK (git_cache_contract_tests.cpp back to 2 fixed sleeps, the ratchet's count); tests/test_waits_ratchet.json unchanged."}},{"criterion":"AC2: the check still fails without the lock-open retry and passes with it","outcome":"pass","revision":"fix/git-cache-test-wait","evidence":{"kind":"freeform","detail":"The reader closes inside the first refused attempt, through the fault-injection hook. Without retry_while_held that attempt is the only one: the open answers lock_unavailable and 'the cache opens once the scanner's read handle closes' fails. With the retry, the attempt 5 ms later finds no reader and succeeds. The check also requires exactly one sharing-violation refusal, so it cannot pass vacuously. Reasoned from the code; the Windows run is AC4."}},{"criterion":"AC3: the changed files keep the tree's gates and the macOS course","outcome":"pass","revision":"fix/git-cache-test-wait","evidence":{"kind":"command","detail":"clang-format 22.1.8 (_coding-standard/scripts/format.py) on both files. macOS dev preset: only test_better_pull_review_git_cache_contract_tests was built, with no warnings, and ctest -R '^git_cache_contract$' passed (9.25 s). The changed code is Windows-only, so macOS compiles none of it. It was reviewed by hand for MSVC: DWORD and HANDLE come from qt_windows.h and windows.h ahead of their use, the hook's declaration and definition match in bpr::adapters::git::detail, and the lambda keeps its explicit DWORD return."}},{"criterion":"AC4: git_cache_contract passes on Windows with the reworked check","outcome":"pending","revision":"next 0.6.0 qualification","evidence":{"kind":"command","detail":"Not run: the Windows PC was running a release qualification, and the owner asked that nothing be built or run there."}}]
---

# BPR-2702: git_cache_contract's Windows scanner-handle check waits on a sleep

## What is wrong

BPR-2701 (3613cdb4a) retried the Windows Git cache lock open with
`bpr::platform::retry_while_held`, because a real-time scanner can open a
lock file just after its last holder closes it. Its regression check in
`git_cache_contract` held a scanner-like read handle on the released lock
from a thread that slept 60 ms and then closed it. `test_waits_contract`
(RFC-BPR-0136) refuses a fixed sleep used as a wait. The file went from 2 to
3 fixed sleeps, over its ratchet of 2, and build 191 failed
`test_waits_contract` on every platform.

## Fix

The reader now lets go in response to the cache, not after a time. The lock
open's attempt in `installed_git_cache.cpp` reports each refused attempt to
`detail::test_cache_lock_open_refused`. The hook is declared only under
`BPR_INSTALLED_GIT_CACHE_FAULT_INJECTION` on Windows, as
`test_update_staging_refs` is, so the shipped binary does not change. The test
defines the hook. On the first refusal it closes the armed reader handle and
counts the refusal if it was `ERROR_SHARING_VIOLATION`. The check requires
exactly one such refusal and then a successful open. Only an open that tries
again after being refused can pass. No thread is started and nothing sleeps.
