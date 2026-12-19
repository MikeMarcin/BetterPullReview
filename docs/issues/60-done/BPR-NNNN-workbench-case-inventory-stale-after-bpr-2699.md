---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "The workbench case inventory still records the source hash from before BPR-2699, so qualification_case_inventory_contract fails"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 189 (origin/main 5595754d1) macOS qualification: qualification_case_inventory_contract fails on every platform","related_cards":["BPR-2636","BPR-2690","BPR-2699"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1: qualification_case_inventory_contract passes with the case list unchanged","outcome":"pass","revision":"this commit","evidence":{"kind":"command","command":"python3 tests/scripts/qualification_case_inventory_tests.py; python3 tests/scripts/command_correctness_registry_tests.py","detail":"Before: ValueError 'Workbench case inventory source identity is stale' at expected_rows('Windows'). After: both pass (1 and 10 tests). expected_rows gives Windows 54 invocations / 1078 case occurrences, Darwin and Linux 53 / 1076, the same as before the reseal."}},{"criterion":"AC2: no other gate pins BPR-2699's changed test sources","outcome":"pass","revision":"this commit","evidence":{"kind":"command","command":"git grep -l 'file_reveal_host_tests\\|workbench_window_tests.cpp' -- ':!docs'; python3 scripts/verify_test_waits.py --root .; python3 tests/scripts/verify_test_network_isolation_tests.py; python3 tests/scripts/conditional_branch_identifier_tests.py; python3 tests/scripts/verify_test_waits_tests.py","detail":"Only tests/workbench_case_inventory.json pins the bytes of workbench_window_tests.cpp; file_reveal_host_tests.cpp is named only by its CMakeLists. TEST_WAITS_OK (122 files, 280 hits); the three python contract suites pass (75, 26, 9 tests)."}}]
---

# BPR-NNNN: Stale workbench case inventory source hash after BPR-2699

## What is wrong

`tests/workbench_case_inventory.json` binds its case list to the SHA-256 of
`tests/adapters_qt/workbench_window_tests.cpp`. 43282be3b (BPR-2699) changed
that file, so the switcher course widens the window until Overview's name
fits, without resealing the hash. `scripts/workbench_case_inventory.py`
refuses the inventory as stale, and `qualification_case_inventory_contract`
fails on every platform in release 0.6.0 build 189.

## Fix

The change edits the body of an existing case only. It adds, removes and
renames no case and moves no case between selectors. The case list stands,
and only `source_sha256` is resealed to the current file, as BPR-2636 and
BPR-2690 did. The script has no generator, so resealing means updating that
one field.

BPR-2699's other changed test, `tests/workspace_contract/file_reveal_host_tests.cpp`
(3714c07db), is pinned by no inventory, manifest or ratchet. The
`sha256` on the workbench family in `tests/command_correctness_registry.json`
is not checked by any gate and was already historical before BPR-2699, so it
is left alone.
