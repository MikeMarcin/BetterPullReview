---
schema: "implement-rfc.card.v1"
id: "BPR-2539"
title: "Presentation preserves what the user is holding: a Qt rule and a present-while-editing pattern"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC02", "AC07"]}
---

# BPR-2539: Presentation preserves what the user is holding: a Qt rule and a present-while-editing pattern

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Add the rule to `src/adapters/qt/AGENTS.md`: a view that rebuilds widgets for a new presentation carries the user-owned transient state of the same stable identity (editor text, cursor and selection, scroll, editing mode) into the rebuilt widget. Add the pattern in `tests/support/` (modelled on `agent_pending_list_edit_tests.cpp`) and apply it to every Qt view that both rebuilds on `present()` and hosts an editor.

## Acceptance

- **AC02:** with `agent_pending_list.cpp`'s fix reverted the pattern fails; with it the pattern passes for every such view.
- **AC07** (part): `src/adapters/qt/AGENTS.md` carries the rule.
