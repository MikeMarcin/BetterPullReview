---
schema: "implement-rfc.card.v1"
id: "BPR-2423"
title: "Fixture ACP agent installed as agy, and refusal of a real Antigravity binary"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2422"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-acp-driver","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC08"]}
---

# BPR-2423: Fixture ACP agent installed as agy, and refusal of a real Antigravity binary

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-acp-driver` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Extend `tests/support/fixture_agent_main.cpp` to answer ACP v1 (initialize, session/new, session/prompt with streamed updates, permission requests, session/cancel, resume/load/close, configOptions and set_config_option, scripted malformed and stalled behaviors) and install it as `agy`/`agy.exe` in tests-on images. Extend test-build executable admission (including `AdmitCatalogProgram` in `agent_setup_host.cpp`) and the attended freeze preflight (`scripts/freeze_attended_build.py`) to refuse real Antigravity binaries reached through discovery, a saved path or a custom entry.

## Acceptance

- **AC08:** A tests-on image offers fixture-backed Antigravity. The executable admission (including catalog probes) and frozen launcher checks refuse a real binary reached through discovery or a saved or custom path.
