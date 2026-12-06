# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **architecture-gates-python-checker-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## engine-skeleton-and-dev-link

The generic cpp-architecture-rules engine exists in AgentSkills with its lexer, views, rule kinds, fail-closed engine and test harness, and BPR's new entry point runs it through a MASK dev-link while the CMake gates remain the CTest rows.

**Work:** `BPR-2516`

**Prerequisites:** None

**Completion:**

- AgentSkills/skills/cpp-architecture-rules follows the clang-split-refactor layout (SKILL.md, scripts/<package>/ run with python3 -m, references/, agents/, tests/ with a bundled corpus, MIT LICENSE, mask-source.json registration) and passes the AgentSkills test runner and package privacy check with no engine test that skips.
- The C++ lexer finds terminators by plain search with no regex or recursion and yields raw, whitespace-compacted, code-without-comments and code-without-comments-or-literals views; text views read CRLF as LF and hash rules read raw bytes.
- The declared rule kinds (EffectOwner, Forbid, Require, Count, Exists, Sha256, OnlyFiles, CMakeRequire, CMakeForbid) and named procedural rules carry stable IDs, scopes rooted below declared scan roots, views and required-literal prefilters.
- The engine runs every rule, prints each violation then the count, exits 1 on violations and 2 on usage or internal error, and fails closed with a named cause on an unreadable file, an exception inside a rule, an empty required scope and a registered rule left unevaluated.
- The AC04 hostile inputs (400,000-character comment span, 1 MB one-line literal, unterminated comment, raw strings with delimiters, lone CR, NUL, invalid UTF-8) finish without a crash under a fixed per-input time limit on macOS; Windows and Linux are recorded by multi-host-evidence-and-closeout.
- A test fails if the engine names any BPR identifier, and the engine refuses Python older than 3.13 with the required version, the version found, its path and exit 2.
- BPR's scripts/verify_architecture_boundaries.py --gate architecture|core imports the engine from .agents/skills/cpp-architecture-rules/scripts through a scoped MASK dev-link and exits 2 naming the skill and mask repair when the engine is missing; the CMake gates still back the CTest rows.

**Boundary:** AgentSkills engine package on an AgentSkills branch; BPR entry point, MASK dev-link and its tests. No CTest row changes.

## faithful-port

Every rule of both CMake gates is ported to BPR's rule table with a stable ID and byte-identical message, through a CMake-dialect translator checked against vectors from the real cmake, and both contracts can run the new checker in process.

**Work:** `BPR-2517`, `BPR-2518`

**Prerequisites:** engine-skeleton-and-dev-link

**Completion:**

- The CMake-dialect translator reproduces committed test vectors produced by the real cmake, including ^ matching at every search position, newline-matching . and [^x], end-only $, literal { and literal backslash inside brackets, and ; list splitting where a rule depends on it.
- Every rule of VerifyArchitectureBoundaries.cmake and VerifyCoreBoundary.cmake has a stable rule ID, a scope below src/, cmake/, packaging/ or tests/network_isolation/, a view and its existing message byte-identical.
- run_check in both contracts builds an in-memory tree and calls the checker in process with the same returncode/stdout/stderr shape; about five cases still start the command on a staged disk tree (exit codes, hash bytes, CRLF, missing root).

**Boundary:** scripts/architecture_boundaries/, the translator and its vectors, and the two contract harnesses. The CMake gates remain the CTest rows.

## equality-proof

The equality record shows both checkers agree on every contract case and on the 40 most recent gate-changing commits, with and without the prefilter, except D1-D3, and rule coverage is enforced.

**Work:** `BPR-2519`

**Prerequisites:** faithful-port

**Completion:**

- Every case of both contracts reports the identical violation set from both checkers, except D1-D3 each named with its recognising check.
- Both checkers agree on the scan roots of each of the 40 most recent commits that changed either gate, exported with git archive, and the same comparison with the prefilter off is identical.
- Each registered rule is fired by a contract case or exempted with a reason, and adding a rule without either fails architecture_boundary_contract.

**Boundary:** Comparison tooling, the equality record and rule coverage. No CTest row switch.

## python-3-13-floor

Python 3.13 is the declared floor everywhere BPR states one, after the Windows release host and WSL2 guest interpreter versions are recorded.

**Work:** `BPR-2520`

**Prerequisites:** engine-skeleton-and-dev-link

**Completion:**

- The Windows release host's and the WSL2 guest's interpreter versions are recorded before the floor moves.
- BPR_PYTHON_MINIMUM_VERSION and MINIMUM_PYTHON say 3.13; a 3.12 interpreter is refused by the documentation gate and by the checker with the required version, the version found, its path and exit 2.
- No live document states a 3.10 requirement, and Debian 12 and Ubuntu 24.04 contributors are told how to install a newer Python.

**Boundary:** CMake dependency floor, documentation gate refusal, development docs and AGENTS.md.

## pinned-install-and-switch

The engine is an ordinary pinned MASK install, every host can run it, the CTest rows and required_commands run the Python checker, and both CMake gate scripts and their live references are gone.

**Work:** `BPR-2521`

**Prerequisites:** equality-proof, python-3-13-floor

**Completion:**

- BPR's .mask.lock.json pins cpp-architecture-rules as an ordinary install, no dev-link remains in .mask.json, and with the skill not deployed or at a version other than the lock architecture_boundaries exits 2 naming the skill and mask repair without passing or reporting violations.
- The Mac, the Windows release host, the Ubuntu 26.04 host and the WSL2 guest record installing and running the pinned skill before the rows switch.
- On a clean checkout architecture_boundaries and core_dependency_boundary pass with the Python checker, no cmake -P boundary script remains in tests/CMakeLists.txt or required_commands, and test_network_isolation_manifest passes.
- The contract thread pool and PROCESSORS 4 are gone, architecture_boundary_contract declares no PROCESSORS above 1, the always-pass negative control fails the contract, and the Mac's cold gate time and serial contract times are recorded.
- Neither .cmake gate script exists, the documentation gate passes, live documents name neither script, release documentation names MASK where it lists Python, and tests/AGENTS.md states the new-rule rule.

**Boundary:** MASK lock, CTest rows, required_commands, contract harness, removal and live documentation. Publishing the engine on AgentSkills main is an owner-authorized step.

## comment-literal-fix

The comment-stripping and line-comment rules read the lexer's true views, with the recorded difference on the current tree resolved and hostile contract cases proving it.

**Work:** `BPR-2522`

**Prerequisites:** pinned-install-and-switch

**Completion:**

- The change records exactly what it changes on the current tree and in the contract, and anything it uncovers is triaged and resolved.
- Contract cases for a /* inside a string, an unterminated comment, // inside a string, raw strings and digit separators pass on the true views and fail against the legacy views.
- Legacy views nothing uses and the CMake-dialect translator once no rule needs it are removed; raw-text rules stay raw.

**Boundary:** BPR rule table views, contract cases and removal of unused legacy views.

## multi-host-evidence-and-closeout

Windows and Ubuntu 26.04 evidence for hostile inputs, timings and the pinned install is recorded, and RFC-BPR-0135 closes on every criterion.

**Work:** `BPR-2523`, `BPR-2524`

**Prerequisites:** comment-literal-fix

**Completion:**

- The AC04 hostile inputs finish under the fixed per-input limit on Windows and Linux, and the record states what VerifyArchitectureBoundaries.cmake at 79aa8a652 does on Windows with a 1 MB one-line literal in a Qt adapter source.
- Cold gate time and each contract's serial time are recorded on the Windows host and the Ubuntu 26.04 host.
- The Windows release host and the Ubuntu 26.04 host each record the pinned skill installed and the gate passing through it.
- Every AC01-AC10 row of the closeout card has direct evidence at a recorded revision, the documentation gate passes, and RFC-BPR-0135 is Auto-Verified on main.

**Boundary:** Native host evidence and RFC closeout.
