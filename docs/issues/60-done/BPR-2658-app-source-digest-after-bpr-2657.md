---
schema: "implement-rfc.card.v1"
id: "BPR-2658"
title: "The review round-trip composition contract still holds the app source digest from before BPR-2657, so the Windows qualification compile stage stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2658--BPR-2658--6301d565fea6.json","found_by":"0.6.0 release build 173 (820344e70), windows-x64 qualification compile stage, composition contract","related_cards":["BPR-2654","BPR-2657"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"composition_contract_tests.py CompositionContractTests.test_async_mutation_host_inventory_rejects_every_direct_bypass passes on macOS with the resealed digest; it failed on Windows build 173 with expected ee808690…, found 268276ae…."}}]
---

# BPR-2658: App source digest after BPR-2657

## What is wrong

BPR-2657 changed `src/app/src/private_review_workflow.cpp` but left
`tests/end_to_end/application_review_round_trip_composition_contract.cmake`
holding the production application source digest from BPR-2654. The
composition contract refuses the drift, so the Windows qualification chain
stopped in its compile stage.

## Change

The contract's expected digest is resealed to the current source,
`268276ae6b46a38db64f0e7854e28c851b5c6e7ea4ed687be4f10721a3e8698d`. The
change BPR-2657 made was reviewed with that card; nothing else moved.
