---
schema: "implement-rfc.card.v1"
id: "BPR-2423"
title: "Fixture ACP agent installed as agy, and refusal of a real Antigravity binary"
status: "Done"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2422"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC08"]}
acceptance: [{"criterion":"AC08","outcome":"pass","revision":"0a4455f99","evidence":{"kind":"command","detail":"Fixture side of AC08 on the tests-on dev build (macOS arm64). The fixture agent is copied as agy (agy.exe on Windows) into build/dev/fixture-agent and answers ACP v1 as `agy acp` (fixture_agent_answers: tests/scripts/fixture_agent_tests.py check_acp, initialize/new/prompt/permission/cancel/set_config_option/resume/load/signed-out). A tests-on image offers it: application_fixture_agent_guard_public_path picks 'Fixture agent (Antigravity)' in the window's Agent tab and gets its ACP answer ('Fixture session: model gemini-fixture-pro'), with no real agent started. Admission refuses a real agy reached on PATH (discovery), at ~/.local/bin/agy and /opt/homebrew/bin/agy (saved or custom paths) and, through the strict admission every Antigravity launch uses, under another name (same course, both admissions). Catalog probes: every catalog program now passes AdmitCatalogProgram, and Antigravity's catalog runs nothing (application_agent_setup_host test_catalog_programs_pass_the_admission). Frozen launcher check: scripts/freeze_attended_build.py preflight needs the fixture agy and its check puts a sentinel agy first on PATH; freeze_attended_build_contract refuses an image that starts agy (REAL_AGENT_STARTED) and one without the fixture agy (FIXTURE_AGENT_MISSING). The installed-binary half of qualification is BPR-2429's."}}]
---

# BPR-2423: Fixture ACP agent installed as agy, and refusal of a real Antigravity binary

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Extend `tests/support/fixture_agent_main.cpp` to answer ACP v1 (initialize, session/new, session/prompt with streamed updates, permission requests, session/cancel, resume/load/close, configOptions and set_config_option, scripted malformed and stalled behaviors) and install it as `agy`/`agy.exe` in tests-on images. Extend test-build executable admission (including `AdmitCatalogProgram` in `agent_setup_host.cpp`) and the attended freeze preflight (`scripts/freeze_attended_build.py`) to refuse real Antigravity binaries reached through discovery, a saved path or a custom entry.

## Acceptance

- **AC08:** A tests-on image offers fixture-backed Antigravity. The executable admission (including catalog probes) and frozen launcher checks refuse a real binary reached through discovery or a saved or custom path.
