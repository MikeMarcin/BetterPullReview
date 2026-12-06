---
schema: "implement-rfc.card.v1"
id: "BPR-2521"
title: "Pin the engine, switch the CTest rows and delete the CMake gate scripts"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2519","BPR-2520"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"pinned-install-and-switch","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC01","AC05","AC07","AC09","AC10"]}
---

# BPR-2521: Pin the engine, switch the CTest rows and delete the CMake gate scripts

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `pinned-install-and-switch` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Replace the dev-link with an ordinary pinned install in `.mask.lock.json` (needs the engine published on AgentSkills `main`, an owner-authorized step); the gate exits 2 naming the skill and `mask repair` when the skill is missing or at another version than the lock. Record that the Mac, the Windows release host, the Ubuntu 26.04 host and the WSL2 guest can install and run the pinned skill before the rows switch. Switch `architecture_boundaries`, `core_dependency_boundary`, both contract rows and `check_boundaries` to the Python checker; bind the exact command in `scripts/verify_test_network_isolation.py` `required_commands`; remove the contract thread pool and `PROCESSORS 4`; keep the always-pass negative control. Delete both `.cmake` gate scripts and update the live documents that name them (`docs/development/build-and-test.md`, `docs/architecture/system-architecture.md`, `ai-agent-boundary.md`, `github-host-implementation.md`, `security-threat-model.md`, `src/adapters/qt/AGENTS.md`, `.gitattributes`, three source comments); release documentation names MASK where it lists Python; `tests/AGENTS.md` gains the new-rule rule.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC01:** On a clean checkout, `architecture_boundaries` and
  `core_dependency_boundary` pass using the Python checker. No
  `cmake -P` boundary script remains in `tests/CMakeLists.txt` or in the
  `required_commands` binding, and `test_network_isolation_manifest` passes.

- **AC05:** These each make the gate exit non-zero and name the cause:
  - an unreadable file
  - an exception raised inside a rule
  - an empty required scope
  - a registered rule left unevaluated

  With the checker replaced by one that always passes,
  `architecture_boundary_contract` fails.

- **AC07:** Recorded observations, not budgets, are kept for:
  - the gate's cold run time on the Mac, the Windows host and the Ubuntu 26.04
    host
  - each contract's serial time on the same three hosts

  `architecture_boundary_contract` declares no `PROCESSORS` above 1.

- **AC09:** The engine package contains no BPR identifier, as enforced by a
  test.
  - `AgentSkills/skills/cpp-architecture-rules` passes the AgentSkills test
    runner and package privacy check.
  - BPR's `.mask.lock.json` pins `cpp-architecture-rules` as an ordinary
    install. No dev-link remains in `.mask.json`.
  - With the skill not deployed, or deployed at a version other than the lock,
    `architecture_boundaries` exits 2 and names the skill and `mask repair`.
    It neither passes nor reports violations.
  - The Mac, the Windows release host and the Ubuntu 26.04 host each record
    the pinned skill installed and the gate passing through it.

- **AC10:** Neither `.cmake` gate script exists. The documentation gate passes,
  and a search of live documents outside historical evidence finds no
  reference to either script.
