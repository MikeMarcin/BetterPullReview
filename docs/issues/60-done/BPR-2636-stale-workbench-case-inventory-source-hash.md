---
schema: "implement-rfc.card.v1"
id: "BPR-2636"
title: "The workbench case inventory still records the source hash from before BPR-2632 and BPR-2633, so qualification_case_inventory_contract fails"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2636--BPR-2636--abc2d128a1bf.json","found_by":"0.6.0 release build 165, macOS comprehensive qualification","related_cards":["BPR-2629","BPR-2632","BPR-2633"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"ctest --preset dev -R '^qualification_case_inventory_contract$' passes; before the change it failed with 'Workbench case inventory source identity is stale'."}}]
---

# BPR-2636: Stale workbench case inventory source hash

## What is wrong

`tests/workbench_case_inventory.json` binds its case list to the SHA-256 of
`tests/adapters_qt/workbench_window_tests.cpp`. e5483a1b3 (BPR-2632) and
d217162ab (BPR-2633) changed that file without resealing the hash, so the
inventory contract refuses it as stale.

## Fix

Neither change added or removed a case, so the case list stands and only
`source_sha256` is resealed to the current file, as 9668e27cb did.
