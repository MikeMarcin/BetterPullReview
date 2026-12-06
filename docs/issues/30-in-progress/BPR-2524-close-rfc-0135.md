---
schema: "implement-rfc.card.v1"
id: "BPR-2524"
title: "Verify and close RFC-BPR-0135"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2516","BPR-2517","BPR-2518","BPR-2519","BPR-2520","BPR-2521","BPR-2522","BPR-2523"]
closeout_for: ["RFC-BPR-0135"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"multi-host-evidence-and-closeout","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md"}
---

# BPR-2524: Verify and close RFC-BPR-0135

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `multi-host-evidence-and-closeout` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

RFC base: `13fabe22fda47869879f23f5af84528ee9479996`.

Verification and the running checkpoint: [RFC-BPR-0135](../../verification/RFC-BPR-0135.md).

## Closeout checklist

| Criterion | Result |
|---|---|
| **AC01:** On a clean checkout, `architecture_boundaries` and `core_dependency_boundary` pass using the Python checker. No `cmake -P` boundary script remains in `tests/CMakeLists.txt` or in the `required_commands` binding, and `test_network_isolation_manifest` passes. | Pending. |
| **AC02:** The equality record shows identical violation sets from both checkers for every case of both contracts and for each of the 40 history commits. The only exceptions are D1–D4, each named with its recognising check. The same comparison with the prefilter off is also identical. | Pending. |
| **AC03:** The rule-coverage check lists every registered rule as fired by a contract case or exempted with a reason. Adding a rule without either fails `architecture_boundary_contract`. | Pending. |
| **AC04:** These inputs each finish without a crash, under a fixed per-input time limit, on macOS, Windows and Linux: - a 400,000-character comment span - a 1 MB one-line string literal - an unterminated comment - raw strings with delimiters - lone CR - NUL - invalid UTF-8 As a control, the record states what `VerifyArchitectureBoundaries.cmake` at `79aa8a652` does on Windows with a 1 MB one-line literal in a Qt adapter source, which reaches the pattern at line 6475. | Pending. |
| **AC05:** These each make the gate exit non-zero and name the cause: - an unreadable file - an exception raised inside a rule - an empty required scope - a registered rule left unevaluated With the checker replaced by one that always passes, `architecture_boundary_contract` fails. | Pending. |
| **AC06:** After [The comment and literal fix](#the-comment-and-literal-fix), its recorded difference on the current tree is resolved. Contract cases for a `/*` inside a string, an unterminated comment, `//` inside a string, raw strings and digit separators pass, and fail against the legacy views. | Pending. |
| **AC07:** Recorded observations, not budgets, are kept for: - the gate's cold run time on the Mac, the Windows host and the Ubuntu 26.04 host - each contract's serial time on the same three hosts `architecture_boundary_contract` declares no `PROCESSORS` above 1. | Pending. |
| **AC08:** `MINIMUM_PYTHON` and `BPR_PYTHON_MINIMUM_VERSION` say 3.13. - A 3.12 interpreter is refused with the required version, the version found and its path, and exit 2, by the documentation gate and by the checker. - The Windows and WSL2 interpreter versions are recorded. - No live document states a 3.10 requirement. | Pending. |
| **AC09:** The engine package contains no BPR identifier, as enforced by a test. - `AgentSkills/skills/cpp-architecture-rules` passes the AgentSkills test runner and package privacy check. - BPR's `.mask.lock.json` pins `cpp-architecture-rules` as an ordinary install. No dev-link remains in `.mask.json`. - With the skill not deployed, or deployed at a version other than the lock, `architecture_boundaries` exits 2 and names the skill and `mask repair`. It neither passes nor reports violations. - The Mac, the Windows release host and the Ubuntu 26.04 host each record the pinned skill installed and the gate passing through it. | Pending. |
| **AC10:** Neither `.cmake` gate script exists. The documentation gate passes, and a search of live documents outside historical evidence finds no reference to either script. | Pending. |
