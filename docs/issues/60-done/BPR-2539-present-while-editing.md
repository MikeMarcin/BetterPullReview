---
schema: "implement-rfc.card.v1"
id: "BPR-2539"
title: "Presentation preserves what the user is holding: a Qt rule and a present-while-editing pattern"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC02", "AC07"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"aa444d66e","evidence":{"kind":"command","detail":"macOS dev tree. ctest --preset dev -R '^qt_(agent_setup_view|account_setup_view|prompts_page|tour_agent_session_view|agent_pending_list_edit|local_draft_window)$': 6/6 pass, each running tests/support/present_while_editing.hpp for its view (account setup host and token, agent setup folder, local-draft workflow answer, tour proposal editor, prompts condition patterns, agent pending list). With src/adapters/qt/src/held_editor.hpp disabled (hold_line, hold_text and keep_line keeping nothing; a temporary edit, since removed) all 6 fail, each naming what was lost, e.g. 'FAIL: agent_pending_list: the typed text is lost: \"First follow-up\" for \"typed while another presentation arrives\"' and 'local_draft_workflow_area answer: the typed text is lost'. The token field is kept as the same widget across a presentation (checked), never copied. The 166 ctest rows of the 61 Qt test executables that include the changed views: 157 pass; the 9 failing rows are the new _wide rows (BPR-2540)."}},{"criterion":"AC07","outcome":"pass","revision":"aa444d66e","evidence":{"kind":"observation","detail":"Part owned here: src/adapters/qt/AGENTS.md carries 'Presentation preserves what the user is holding (RFC-BPR-0136)', naming the pattern and src/held_editor.hpp, and that a secret is kept, never copied. tests/AGENTS.md and CONTRIBUTING.md belong to BPR-2541."}}]
---

# BPR-2539: Presentation preserves what the user is holding: a Qt rule and a present-while-editing pattern

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

Add the rule to `src/adapters/qt/AGENTS.md`: a view that rebuilds widgets for a new presentation carries the user-owned transient state of the same stable identity (editor text, cursor and selection, scroll, editing mode) into the rebuilt widget. Add the pattern in `tests/support/` (modelled on `agent_pending_list_edit_tests.cpp`) and apply it to every Qt view that both rebuilds on `present()` and hosts an editor.

## Acceptance

- **AC02:** with `agent_pending_list.cpp`'s fix reverted the pattern fails; with it the pattern passes for every such view.
- **AC07** (part): `src/adapters/qt/AGENTS.md` carries the rule.
