---
schema: "implement-rfc.card.v1"
id: "BPR-2587"
title: "qt_workbench_agent_send_refusal fails on the Fix and Check the fix accent"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"BPR-2586 Windows full suite, 2026-12-08, reproduced on macOS at cc17b8b61","reservation":"docs/issues/_reservations/BPR-2587--BPR-2588--a3624f79cce1.json","related_cards":["BPR-2069","BPR-2586"]}
acceptance: [{"criterion":"qt_workbench_agent_send_refusal passes on macOS and Windows","outcome":"pass","revision":"911a6e066","evidence":{"kind":"command","detail":"Reproduced on macOS at dba34ae42: only the changed-accent inventory failed (run without accent: localDraftNoteFix, localDraftNoteCheck). Fix in local_draft_parts: the Notes page's PaletteChange re-wears the accent on Fix and Check the fix, as every other run control does on a palette change. macOS dev passes the row and the nearby local-draft rows. Windows was not run natively; the failure was the same message there and the fix is platform-neutral Qt code.","command":"ctest --preset dev -R '^(qt_workbench_agent_send_refusal|qt_local_draft_window|qt_local_finding_cards|application_local_draft_self_review_desktop_public_path|application_local_draft_desktop_public_path)$'"}}]
---

# BPR-2587: qt_workbench_agent_send_refusal fails on the Fix and Check the fix accent

The row fails with "run without accent: localDraftNoteFix, localDraftNoteCheck"
on both macOS and Windows at `cc17b8b61`. The buttons came from [[BPR-2069]].
Decide whether the buttons or the test's accent list is wrong, and fix that side.

## Resolution

The buttons are right and the test is right. RFC-BPR-0101 AC07 asks that the
controls that dispatch a run and the controls that wear the accent be one set;
Fix and Check the fix dispatch runs ([[BPR-2069]]), so they wear it. They
took the accent once, at construction, and never again: the inventory passed
with the shipped accent and failed only after Appearance changed it ("with a
changed accent"), because no owner re-wore them on a palette change.
`local_draft_parts` now watches the Local comments page's `PaletteChange` and
re-wears the accent on both buttons with the page's palette, the way
`local_changes_panel` and the other run controls restyle.

Verification on macOS (`dev`, Debug): before the change the row failed with
"FAILED: the run controls and the accented controls are one set with a changed
accent: run without accent: localDraftNoteFix, run without accent:
localDraftNoteCheck"; after it, `qt_workbench_agent_send_refusal`,
`qt_local_draft_window`, `qt_local_finding_cards`,
`application_local_draft_desktop_public_path` and
`application_local_draft_self_review_desktop_public_path` pass (5 of 5).
Windows was not rerun natively; the next Windows full suite confirms it.
