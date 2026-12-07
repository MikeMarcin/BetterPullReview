---
schema: "implement-rfc.card.v1"
id: "BPR-2540"
title: "Wide-font layout rows, and the six Windows title-row failures classified"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC05"]}
---

# BPR-2540: Wide-font layout rows, and the six Windows title-row failures classified

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Add `_wide` variants of the title-row, settings and window-scale rows in `tests/adapters_qt/CMakeLists.txt` that stretch the platform application font (`QFont::setStretch`, owner decision 2, 2026-12-07; no font binary). The macOS rows stay. Classify every failing `_wide` row and the six Windows `qt_workbench_title_row_scale_*` failures from 0.5.5 as a layout defect or otherwise; a classification that needs the owner's look stops at that boundary.

## Acceptance

- **AC05:** the `_wide` rows run on macOS and pass or fail with a classified layout defect per failing row; the six Windows title-row failures are classified.
