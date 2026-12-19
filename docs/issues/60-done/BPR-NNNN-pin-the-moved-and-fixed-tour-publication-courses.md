---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "test_network_isolation_manifest fails because the moved and fixed tour courses are unpinned"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","found_by":"0.6.0 release candidate build 184, macOS risk-preflight (release/0.6.0 merged from origin/main at 6f62a43a6; the same failure is on origin/main d9ff142f7)","related_cards":["BPR-2676","BPR-2679","BPR-2641","BPR-1343","BPR-0530"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1: both courses are pinned and the manifest gate passes on macOS","outcome":"pass","revision":"ac052e9a8","evidence":{"kind":"command","command":"ctest --preset dev -R '^test_network_isolation_manifest$'","detail":"Failed on build 184 and origin/main d9ff142f7 with both names unpinned; passes after the pin: TEST_NETWORK_ISOLATION_OK:configured=1298:registrations=1139:backend=macos-sandbox-exec."}},{"criterion":"AC2: the two courses still pass","outcome":"pass","revision":"ac052e9a8","evidence":{"kind":"command","command":"ctest --preset dev -R 'test_network_isolation_manifest|application_review_tour_publication'","detail":"18 of 18 pass on macOS arm64 dev, including application_review_tour_publication_moved (4.24 s) and application_review_tour_publication_fixed (4.96 s)."}},{"criterion":"AC3: the gate's own tests, the documentation gate and the format check pass","outcome":"pass","revision":"ac052e9a8","evidence":{"kind":"command","command":"python3 tests/scripts/verify_test_network_isolation_tests.py; python3 scripts/verify_documentation.py --root .; cmake --build --preset dev --target coding-format-check","detail":"verify_test_network_isolation_tests.py: 75 tests OK. Documentation gate: with the unallocated placeholder ID its only error is this card's id format; with a stand-in ID the only error is the NEXT_ID counter, so it is owed again after the ID is allocated. coding-format-check: Formatting check passed (clang-format 22.1.8)."}}]
---

# BPR-NNNN: pin the moved and fixed tour publication courses

## What is wrong

[[BPR-2676]] added `moved` to the `application_review_tour_publication_*`
foreach in `tests/end_to_end/CMakeLists.txt` (commit `ecacc7271`), and
[[BPR-2679]] registered `application_review_tour_publication_fixed` beside it
(commit `4691114a3`). Both are `WINDOWS_UNCONTAINED`, and neither added its
entry to `WINDOWS_UNCONTAINED_TESTS` in
`scripts/verify_test_network_isolation.py`. The 0.6.0 release candidate build
184 failed `test_network_isolation_manifest` on macOS risk-preflight:

```
TEST_NETWORK_ISOLATION_FAILED:application_review_tour_publication_moved is registered WINDOWS_UNCONTAINED without an entry in WINDOWS_UNCONTAINED_TESTS; add one in the same commit, "unmeasured (registered on <platform>)" until Windows measures it
TEST_NETWORK_ISOLATION_FAILED:application_review_tour_publication_fixed is registered WINDOWS_UNCONTAINED without an entry in WINDOWS_UNCONTAINED_TESTS; ...
```

No focused selector either card ran matches the manifest gate, the trap
`docs/issues/README.md` records.

## What changed

Both names are pinned `"unmeasured (registered on macOS)"`, the pin
[[BPR-1343]] lets a non-Windows author write, next to the revoked course.
Nothing about either registration changed.

## Owed on Windows

The `windows-appcontainer` backend refuses an unmeasured pin. Before Windows
qualification of a build that holds these courses passes the manifest gate,
the Windows station must measure both rows, direct and contained, and
replace each pin with its measured refusal, as [[BPR-2641]] did for the
revoked course. Their siblings on the same executable and private test root
are pinned `private-test-root-refused` (moved's foreach siblings) or
`private-data-root-refused` (revoked).

## Evidence

| Claim | Command | Result | Commit |
|---|---|---|---|
| Red before the pin | `test_network_isolation_manifest` on build 184 and on `origin/main` `d9ff142f7` | Failed: both names registered without an entry | pre-existing |
| The gate is green on macOS | `ctest --preset dev -R '^test_network_isolation_manifest$'` | `TEST_NETWORK_ISOLATION_OK:configured=1298:registrations=1139:backend=macos-sandbox-exec` | `ac052e9a8` |
| The courses still pass | `ctest --preset dev -R 'test_network_isolation_manifest\|application_review_tour_publication'` | 18 of 18 pass | `ac052e9a8` |
| The gate's own contract holds | `python3 tests/scripts/verify_test_network_isolation_tests.py` | 75 tests, OK | `ac052e9a8` |
| Documentation and format gates | `python3 scripts/verify_documentation.py --root .`; `cmake --build --preset dev --target coding-format-check` | Only errors are this card's placeholder ID (owed again after allocation); Formatting check passed | `ac052e9a8` |
