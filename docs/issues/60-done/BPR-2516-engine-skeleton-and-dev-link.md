---
schema: "implement-rfc.card.v1"
id: "BPR-2516"
title: "The cpp-architecture-rules engine in AgentSkills, consumed by BPR through a dev-link"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: []
external_depends_on: ["AgentSkills:ASK-0151"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"engine-skeleton-and-dev-link","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC04","AC05","AC09"],"agentskills":{"package":"skills/cpp-architecture-rules","card":"ASK-0151","commit":"9c0b7c12a5c09cecb1de9a8e5f21f84221c3ec4b"}}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"8c58144b6","evidence":{"kind":"command","detail":"macOS part only (Windows/Linux are BPR-2523): engine HostileInputTests with ASK-0151 at AgentSkills 9c0b7c1 - 400,000-character comment, 1 MB one-line literal, unterminated comment, raw strings with delimiters, lone CR, NUL, invalid UTF-8 (plus digit separators and quote/slash runs) each finish in <=0.30 s against a 5 s per-input limit across all six views; 35 engine tests OK on Python 3.13/3.14/3.15, none skipped."}},{"criterion":"AC05","outcome":"pass","revision":"8c58144b6","evidence":{"kind":"command","detail":"Engine part (contract negative control belongs to BPR-2521): FailClosedTests - unreadable file, exception inside a rule, empty required scope and unevaluated rule each exit 2 naming the cause."}},{"criterion":"AC09","outcome":"pass","revision":"8c58144b6","evidence":{"kind":"command","detail":"Dev-link part (pinned-only lock, version-mismatch check and host records belong to BPR-2521/BPR-2523): package privacy check forbids betterpullreview/bpr/mikemarcin in skills/cpp-architecture-rules (0 findings; negative control exit 1); AgentSkills run_tests.py exit 0; engine on AgentSkills main 9c0b7c1 (ASK-0151); mask install + mask skill dev-link in this checkout; scripts/verify_architecture_boundaries.py runs through .agents/skills/cpp-architecture-rules and exits 2 naming the skill and mask repair when it is missing (tests/scripts/verify_architecture_boundaries_tests.py OK)."}}]
---

# BPR-2516: The cpp-architecture-rules engine in AgentSkills, consumed by BPR through a dev-link

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `engine-skeleton-and-dev-link` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Build the generic engine as `AgentSkills/skills/cpp-architecture-rules` on an AgentSkills branch, following the `clang-split-refactor` layout (`SKILL.md`, `scripts/<package>/` run with `python3 -m`, `references/`, `agents/`, `tests/` with a bundled corpus, a per-skill MIT `LICENSE`, registration in `mask-source.json`):

- tree walker over declared scan roots, never the repository root;
- C++ lexer that finds terminators by plain search (no regex, no recursion) and its views: raw, whitespace-compacted, code without comments, code without comments or literals; CRLF read as LF for text views, raw bytes for hashes;
- required-literal prefilter;
- the declared rule kinds (`EffectOwner`, `Forbid`, `Require`, `Count`, `Exists`, `Sha256`, `OnlyFiles`, `CMakeRequire`, `CMakeForbid`) and named procedural rules with stable IDs;
- the engine: every rule runs, each violation prints when found, then the count; exit 1 on violations, 2 on usage or internal error; fail closed on an unreadable file, an exception in a rule, an empty required scope and fewer rules evaluated than registered;
- CMake text helpers and the test harness (in-memory tree, `run_check`, rule coverage);
- a test that fails if the engine names anything from BPR; refusal of Python older than 3.13; no test that skips on any platform.

On the BPR side, add `scripts/verify_architecture_boundaries.py --gate architecture|core`, which imports the engine from `.agents/skills/cpp-architecture-rules/scripts` the way `scripts/verify_documentation.py` imports `implement-rfc`, and exits 2 naming the skill and `mask repair` when the engine is missing. Consume the engine through a scoped MASK `skill dev-link` to the AgentSkills working tree. The CMake gates stay the CTest rows until the switch.

The engine is AgentSkills work and follows its board: its ASK card is allocated by AgentSkills' integrator on its `main`, and this card names it once it exists.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC04:** These inputs each finish without a crash, under a fixed per-input
  time limit, on macOS, Windows and Linux:
  - a 400,000-character comment span
  - a 1 MB one-line string literal
  - an unterminated comment
  - raw strings with delimiters
  - lone CR
  - NUL
  - invalid UTF-8

  As a control, the record states what `VerifyArchitectureBoundaries.cmake`
  at `79aa8a652` does on Windows with a 1 MB one-line literal in a Qt adapter
  source, which reaches the pattern at line 6475.

- **AC05:** These each make the gate exit non-zero and name the cause:
  - an unreadable file
  - an exception raised inside a rule
  - an empty required scope
  - a registered rule left unevaluated

  With the checker replaced by one that always passes,
  `architecture_boundary_contract` fails.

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

## Progress

- Engine: AgentSkills [ASK-0151](https://github.com/MikeMarcin/AgentSkills/blob/main/docs/issues/60-done/ASK-0151-cpp-architecture-rules-engine.md), commits `81bc287` (reservation), `7bfb806` (engine), `9c0b7c1` (card) on AgentSkills `main`, pushed 2026-12-06 on the owner's "Yes, merge and push".
- BPR: `mask install cpp-architecture-rules` pinned `9c0b7c1` in `.mask.lock.json`; `mask skill dev-link` points `.agents/skills/cpp-architecture-rules` at the AgentSkills authoring checkout. `scripts/verify_architecture_boundaries.py` runs through it. Evidence: [verification](../../verification/RFC-BPR-0135.md#milestone-engine-skeleton-and-dev-link-bpr-2516).
- Windows and Linux runs of the engine's hostile-input tests are BPR-2523's, as the plan's exit says.
