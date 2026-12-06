---
schema: "implement-rfc.card.v1"
id: "BPR-2521"
title: "Pin the engine, switch the CTest rows and delete the CMake gate scripts"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2519","BPR-2520"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"pinned-install-and-switch","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC01","AC05","AC07","AC09","AC10"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"e602546e1","evidence":{"kind":"command","detail":"macOS, core-only tree reconfigured at e602546e1, sandboxed CTest: architecture_boundaries (Python3::Interpreter scripts/verify_architecture_boundaries.py --root <source> --gate architecture) passed 5.82 s, core_dependency_boundary (--gate core) passed 0.50 s, test_network_isolation_manifest passed with required_commands binding the exact Python command (sandbox prefix, interpreter, entry, --root, --gate architecture); test_network_isolation_structure_contract and verify_test_network_isolation_tests.py (74) OK. Neither cmake -P gate script exists, and no cmake -P boundary command remains in tests/CMakeLists.txt or required_commands. Windows and Ubuntu 26.04 rows are BPR-2523's."}},{"criterion":"AC05","outcome":"pass","revision":"e602546e1","evidence":{"kind":"command","detail":"BPR_BOUNDARY_CHECKER=always-pass replaces the checker with one that passes every tree; verify_architecture_boundaries_tests.py (row architecture_boundary_entry_contract, passed) runs both contracts that way and requires failure: architecture contract FAILED (failures=837), core contract FAILED (failures=181). The four fail-closed causes (unreadable file, exception in a rule, empty required scope, unevaluated rule) are the engine's tests, 35 OK from the pinned deployment (9c0b7c1). Off-Mac runs: BPR-2523."}},{"criterion":"AC07","outcome":"pass","revision":"e602546e1","evidence":{"kind":"observation","detail":"Mac part (observations, load average about 8.9 from other work): gate cold, python3 -B, three runs: architecture 5.7-6.1 s, core 0.44 s (prefilter off 12.7 s / 1.8 s; deleted CMake scripts at the same time 25.7 s / 2.2 s). Contracts serial in one process: architecture_boundary_tests.py 138.6 s (180 OK, CTest row 138.63 s), core_boundary_tests.py 0.20 s. architecture_boundary_contract declares no PROCESSORS (CTest JSON); the thread pool, BPR_CONTRACT_JOBS and PROCESSORS 4 are removed. Windows and Ubuntu 26.04 timings are BPR-2523's."}},{"criterion":"AC09","outcome":"pass","revision":"e602546e1","evidence":{"kind":"command","detail":"Mac part: .mask.lock.json pins cpp-architecture-rules at AgentSkills 9c0b7c1 (payload sha256:97f880ca...), .mask.json holds no dev-link, and mask skill dev-link --to-pinned returned this worktree's deployment to the store payload (mask list: linked 9c0b7c1; mask status: ready). The gate passes through it (CTest rows above). The entry hashes the deployed files as MASK hashes a payload and exits 2 naming the skill and mask repair, with no pass and no violation output, when the skill is missing, when the lock pins none, or when a file is changed or added (entry tests, 4 OK). Engine tests 35 OK from the pinned deployment; AgentSkills check_package_privacy.py: 2 package(s), 0 finding(s). The Windows release host, Ubuntu 26.04 host and WSL2 guest installs are carried by BPR-2523 (read-only: MASK present on Windows and WSL2; WSL2 checkout not yet pinned)."}},{"criterion":"AC10","outcome":"pass","revision":"e602546e1","evidence":{"kind":"command","detail":"cmake/VerifyArchitectureBoundaries.cmake and cmake/VerifyCoreBoundary.cmake deleted after the equality comparison passed again at e08eb308e (contracts 1,127+2 identical, D2 18, D4 1, 0 undeclared; history 160 of 160). git grep for either name outside docs/verification, docs/issues and docs/rfcs: no match. scripts/verify_documentation.py --root .: DOCUMENTATION_OK (also the documentation_structure row). release-packaging-maintainers.md names MASK beside Python 3.13; tests/AGENTS.md states the new-rule rule."}}]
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
