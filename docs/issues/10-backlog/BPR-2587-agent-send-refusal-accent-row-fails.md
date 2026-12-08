---
schema: "implement-rfc.card.v1"
id: "BPR-2587"
title: "qt_workbench_agent_send_refusal fails on the Fix and Check the fix accent"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"BPR-2586 Windows full suite, 2026-12-08, reproduced on macOS at cc17b8b61","reservation":"docs/issues/_reservations/BPR-2587--BPR-2588--a3624f79cce1.json","related_cards":["BPR-2069","BPR-2586"]}
acceptance: [{"criterion":"qt_workbench_agent_send_refusal passes on macOS and Windows","outcome":"pending","revision":"4b505daec","evidence":{"kind":"observation","detail":"Not started."}}]
---

# BPR-2587: qt_workbench_agent_send_refusal fails on the Fix and Check the fix accent

The row fails with "run without accent: localDraftNoteFix, localDraftNoteCheck"
on both macOS and Windows at `cc17b8b61`. The buttons came from [[BPR-2069]].
Decide whether the buttons or the test's accent list is wrong, and fix that side.
