# RFC-BPR-0135 verification

Plan `architecture-gates-python-checker-v1`
([milestones](../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md)).
Lane `claude/architecture-gates-python-checker-825901`; RFC base
`13fabe22fda47869879f23f5af84528ee9479996`. Execution strategy
`coordinator-implementer` ([selection](RFC-BPR-0135.selection.json)). Mandate
(owner, 2026-12-06): "Implement the RFC at .../docs/rfcs/drafts/RFC-DRAFT-0001-architecture-gates-python-checker.md."
Amendment (owner, 2026-12-06): "Yes, add D4" (the RFC's Declared differences,
D4; AC02 now names D1–D4).

## Import

Imported on 2026-12-06 from the untracked draft
`docs/rfcs/drafts/RFC-DRAFT-0001-architecture-gates-python-checker.md` as
RFC-BPR-0135 (status In Progress), with cards [[BPR-2516]] to [[BPR-2524]]
from reservation `BPR-2516--BPR-2524--d2662f2da8f4`. The draft's text is
unchanged apart from its ID, front matter, the plan pointer and one relative
link depth.

## Milestone `engine-skeleton-and-dev-link` ([[BPR-2516]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. Engine candidate: AgentSkills branch
`claude/cpp-architecture-rules-engine` at `10f70e9` (worktree
`AgentSkills/.claude/worktrees/cpp-architecture-rules-engine`, base AgentSkills
`main` `0651593`), integrated on AgentSkills `main` as `7bfb806` (below).

What was built:

- **Engine** `skills/cpp-architecture-rules` (layout of `clang-split-refactor`:
  `SKILL.md`, `scripts/cpp_architecture_rules/` run with `python3 -m`,
  `references/`, `agents/openai.yaml`, `tests/` with a bundled corpus, MIT
  `LICENSE`, `mask-source.json` and README registration). Lexer by plain
  search through a forward-only cached finder (no regex, no recursion) with
  views `raw`, `compact`, `code`, `code_compact`, `bare`, `bare_compact`;
  CRLF read as LF, hashes over raw bytes, invalid UTF-8 kept as surrogates.
  Rule kinds `EffectOwner`, `Forbid`, `Require`, `Count`, `Exists`, `Sha256`,
  `OnlyFiles`, `CMakeRequire`, `CMakeForbid`, `Procedure`; scopes must start
  inside a declared scan root; required-literal prefilter; D2 (`needs`).
  Engine: every rule runs, each violation said when found, then the count;
  exit 1 violations, exit 2 for an unreadable file, a rule exception, an
  empty required scope or fewer rules evaluated than registered. Harness:
  in-memory `run_check`, `Coverage`, `timing_sweep`. Refuses Python < 3.13.
- **AgentSkills wiring**: `scripts/run_tests.py` runs the engine tests with a
  3.13+ interpreter (the running one or `python3.13`+ on `PATH`; fails when
  none); CI installs 3.13 beside 3.11; `check_package_privacy.py` forbids
  `betterpullreview`, `bpr` and `mikemarcin` in the package (the "no BPR
  identifier" test).
- **BPR**: `scripts/verify_architecture_boundaries.py --root R --gate
  architecture|core` refuses Python < 3.13, imports the engine from
  `.agents/skills/cpp-architecture-rules/scripts`, exits 2 naming the skill and
  `mask repair` when it is missing, and refuses (exit 2) a gate listed in
  `architecture_boundaries.UNPORTED` unless `--allow-partial-port`. The core
  gate holds one tracer rule, `core.link-targets` (the owner-approved link
  list, message byte-identical). The CMake scripts remain the CTest rows.

Verification (Mac, 2026-12-06):

| Check | Result |
|---|---|
| Engine tests, `python3.13`/`3.14`/`3.15 -B -m unittest discover -s skills/cpp-architecture-rules/tests` | 35 tests OK each, none skipped |
| AgentSkills `scripts/run_tests.py` from a Python 3.11 venv (CI shape; engine tests through the discovered 3.13+) | exit 0; cpp-architecture-rules 35 OK; privacy `2 package(s), 0 finding(s)` |
| AgentSkills `verify_documentation.py`, `validate_portable_agents.py --source-only` | `0 structural violations`; `portable source valid` |
| Privacy negative control: `BPR` written into `references/porting.md` | finding reported, exit 1; line removed |
| AC04 hostile inputs (engine test, limit 5 s each, all six views): 400,000-character comment 0.001 s; 1 MB one-line literal 0.10 s; 1 MB unterminated literal 0.17 s; unterminated comment 0.003 s; raw strings with delimiters 0.006 s; lone CR 0.004 s; NUL 0.002 s; digit separators 0.17 s; quote/slash run 0.30 s; each also with invalid UTF-8 | Pass on macOS. First draft took 8-15 s on the quote/slash run (bounded finds rescanned to the line end); fixed by the forward-only finder |
| `timing_sweep` rejects `(a+)+$` and accepts a linear include pattern | Pass |
| Read, lex and build four views of every file under BPR's scan roots (2,106 files, 110 MB) | 7.2 s, no failure |
| Python floor: `/usr/bin/python3` 3.9.6 and uv 3.12.15 importing the engine; 3.12.15 running the BPR entry | exit 2, message names 3.13, the version found and its path |
| `tests/scripts/verify_architecture_boundaries_tests.py` (engine missing: exit 2, names the skill and `mask repair`, no violation output) | 1 test OK |
| Entry through a temporary link to the engine (removed afterwards): `--gate core` refuses as unported (exit 2); `--allow-partial-port` passes on the tree in 0.05 s; `--gate architecture --allow-partial-port` passes with no rules | As stated |
| Tracer against `cmake -P cmake/VerifyCoreBoundary.cmake` on a copy of `src/core` with `Qt6::Core` and `$<$<BOOL:ON>:fmt>` linked | Python reports both, exit 1; CMake reports `Qt6::Core` and stops (exit 1). See open items |
| BPR `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

Integration (owner, 2026-12-06: "Yes, merge and push"):

- AgentSkills `main`: `81bc287` reserves ASK-0151 (allocated on `main` with
  explicit paths), `7bfb806` is the engine (the branch commit `10f70e9`
  rebased), `9c0b7c1` finishes [ASK-0151](https://github.com/MikeMarcin/AgentSkills/blob/main/docs/issues/60-done/ASK-0151-cpp-architecture-rules-engine.md).
  The main checkout was fast-forwarded; its uncommitted `clang-split-refactor`
  files were left exactly as they were (status compared before and after).
  `git push origin main` moved `681a01c..9c0b7c1`, which also published four
  earlier unpushed `main` commits (`ba40c97`..`0651593`, RFC-ASK-0024/ASK-0150).
- BPR: `mask update`, then `mask install cpp-architecture-rules` (pinned
  `9c0b7c1`, payload `sha256:97f880ca…` in `.mask.lock.json`, declared in
  `.mask.json`), then `mask skill dev-link agentskills/cpp-architecture-rules
  --project . --authoring-root <AgentSkills checkout>`. MASK accepts only the
  configured authoring checkout (`source.identity_mismatch` for the worktree),
  so `.agents/skills/cpp-architecture-rules` now resolves to
  `AgentSkills/skills/cpp-architecture-rules`. The dev-link is MASK project
  state, not a `.mask.json` entry. Both link paths are gitignored like the
  other MASK skills.
- Through the dev-link: `--gate core` refuses as unported (exit 2);
  `--gate core --allow-partial-port` passes the tree in 0.05 s; the tracer
  copy reports both bad link targets (exit 1); the engine's 35 tests pass
  from `.agents/skills/cpp-architecture-rules/tests`; the missing-engine test
  passes; `DOCUMENTATION_OK`.

Exit status (milestone accepted on macOS):

- Layout, test runner and privacy check; lexer and views; rule kinds,
  scopes, prefilter; fail-closed engine; Python refusal and the
  no-BPR-identifier test: met.
- Hostile inputs: met on macOS; Windows and Linux are recorded by
  `multi-host-evidence-and-closeout` (BPR-2523), as the exit states.
- BPR entry through a scoped MASK dev-link, missing-engine exit 2: met.

Open items carried forward:

1. Windows and Ubuntu 26.04 runs of the engine tests (BPR-2523).
2. For `equality-proof`: `VerifyCoreBoundary.cmake` stops at its first
   violation (plain `message(FATAL_ERROR)`, unlike the architecture gate's
   BPR-2207 override), and its `target_link_libraries\([^)]*\)` stops at the
   first `)` inside a generator expression. Neither is among D1-D3; the port
   must reproduce them or the owner must add a declared difference.
3. `milestone_checkpoint.py bind` refuses the whole board because
   `agent-assistance-v1/MILESTONES.md` has drifted and four older plans carry
   fields the current schema rejects (protected paths, not this RFC's);
   continuation is recorded here instead.
4. Engine changes now happen in the AgentSkills authoring checkout (another
   session has uncommitted `clang-split-refactor` work there); commit them
   with explicit paths.

Commands: the MASK registration of this worktree remains (cleanup: `mask
skill dev-link … --to-pinned` or `mask unregister` before removing the
worktree). No process started by this milestone is running.

## Milestone `faithful-port` ([[BPR-2517]], [[BPR-2518]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. No engine change was needed; AgentSkills is untouched by this
milestone.

Owner amendment D4 (2026-12-06, "Yes, add D4"), committed as `2bc67bf75`: the
core gate reports every violation rather than stopping at the first, and
reads each `target_link_libraries` call to its balanced `)`, not the first `)`
inside a generator expression. The RFC carries D4 with its recognising check
and AC02 names D1–D4; cards BPR-2517, BPR-2518, BPR-2519 and BPR-2524 say
D1–D4. The plan's `milestone-plan.json` still says D1-D3: it is
hash-protected, so it was left as written and the RFC amendment supersedes it.

What was built:

- **[[BPR-2517]] CMake regular-expression dialect**
  (`scripts/architecture_boundaries/cmake_dialect.py`): CMake's regex grammar
  translated to Python `re` (`.` and `[^x]` match a newline, `$` only at the
  end, backslash literal in brackets, more than nine groups with
  `CMAKE_MATCH_0..9`), `MATCHALL`/`REPLACE` repetition with `^` re-anchored
  and empty-match stepping as policy CMP0186 is unset in `-P`, replacement
  back-references, `cmExpandList` lists, `file(STRINGS)`, `STRIP`,
  `TOUPPER`, the message override's `;` handling and the legacy
  `bpr_strip_block_comments`. 93 vectors (`tests/scripts/cmake_dialect_vectors.json`)
  were generated from cmake 4.4.4 by `tests/scripts/generate_cmake_dialect_vectors.py`;
  `--check` reruns them against the installed cmake.
- **[[BPR-2518]] Both gates ported.** `gate.py` is the CMake-command layer
  (`g.read` is `file(READ)`, `g.glob` is `file(GLOB_RECURSE)`, `say` is the
  message override, a missing read is D2, a CMake command error such as
  `string(SUBSTRING)` out of range stops only its rule). `core.py` holds the
  core gate's seven rules. The architecture gate is 173 rules in
  `arch_targets`, `arch_sources`, `arch_designated_live`, `arch_git_process`,
  `arch_github_process`, `arch_credentials`, `arch_environment` and
  `arch_final`, in the script's order, with each `verify_effect_owner` an
  engine `EffectOwner` plus its owner-target rule. Messages are the script's,
  `;` handling included. `UNPORTED` is empty, so both gates run without
  `--allow-partial-port`.
- **Contracts.** `tests/scripts/boundary_checker_support.py` selects the
  checker with `BPR_BOUNDARY_CHECKER` (`cmake`, the default, or `python`).
  Both contracts' `run_check` go through it: in Python mode a case runs in
  process on a memory tree with the same `returncode`/`stdout`/`stderr`
  shape. Three architecture cases run the command over a staged disk tree
  (`on_disk=True`): a pass exiting 0, a violation exiting non-zero, and the
  canary hashes over exact bytes, plus the core contract's on-disk case. The
  contracts have no CRLF or missing-root case; the engine's own tests cover
  those.

Verification (Mac, 2026-12-06, Python 3.15, cmake 4.4.4):

| Check | Result |
|---|---|
| `tests/scripts/cmake_dialect_tests.py` (every vector, prefilter on and off) | 6 tests OK |
| `generate_cmake_dialect_vectors.py --check` | `vectors match cmake version 4.4.4` |
| `BPR_BOUNDARY_CHECKER=python tests/scripts/core_boundary_tests.py` / default (cmake) | 15 OK / 15 OK |
| `BPR_BOUNDARY_CHECKER=python tests/scripts/architecture_boundary_tests.py` | `Ran 170 of 170 tests in 246.196s, 4 at a time`, OK |
| Same contract, default (cmake), after the edits | `Ran 170 of 170 tests in 152.697s, 4 at a time`, OK |
| Negative control: three architecture cases with the checker replaced by an empty rule set | 17 failures (the contract fails) |
| `verify_architecture_boundaries.py --root . --gate architecture` (with, without `--no-prefilter`) | 0 violations, exit 0, 12.1 s / 14.9 s (`cmake -P` 26.5 s) |
| `verify_architecture_boundaries.py --root . --gate core` | 0 violations, exit 0 |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

Open items carried forward:

1. **Equality proof** ([[BPR-2519]]): the violation-set comparison over both
   contracts and the 40 history commits is not run yet. Differences the port
   knows of besides D1–D4, for that record to classify:
   - a CMake command error (`string(SUBSTRING)` out of range after a missing
     anchor) stops the CMake script; the port stops only that rule, as D2;
   - messages are emitted in rule order, and a few blocks that the script
     interleaved (the kept-runner sweep inside the GitHub runner checks) are
     separate rules;
   - the script's `GLOB_RECURSE "${BPR_ROOT}/CMakeLists.txt"` walked every
     `CMakeLists.txt` in the checkout; the port reads the root's own and
     those under the scan roots (RFC: no scan starts at the root). No
     tracked `CMakeLists.txt` outside the scan roots names a forbidden
     runtime or telemetry word today;
   - rules read only what they need, so a missing file stops fewer checks
     than the script's whole-run stop (D2).
2. **Speed** (milestone `speed-and-ctest-switch`): the in-process contract
   takes about 4 minutes (cmake mode: 2.5) because the contract's thread
   pool shares one interpreter; three cases take 37-108 s each.
3. `tests/scripts/cmake_dialect_tests.py` is not yet a CTest row; the CTest
   switch belongs to the same later milestone.
4. Windows, Ubuntu 26.04 and WSL2 runs ([[BPR-2523]], [[BPR-2520]]): not run;
   nothing here is certified off macOS.
5. `milestone_checkpoint.py bind` still refuses the board (older protected
   plans); continuation stays in this file.

## Milestone `equality-proof` ([[BPR-2519]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. Candidate: lane commit `66c05a7b5`. No engine change;
AgentSkills is untouched by this milestone.

What was built:

- **Comparison tooling** (`tests/scripts/boundary_equality.py`,
  `tests/scripts/boundary_equality_capture.cmake`). CMake rewraps what a
  script says, so the gates run unmodified through `include()` under a
  `message()` that logs each message's exact bytes; a `file(READ)` or other
  command error is read from standard error. The Python checker runs over the
  same tree with the prefilter on and off. Messages are compared as sets,
  with each run's root replaced by `<root>`. The only accepted differences
  are D1-D4, each recognised by its own check (the module's docstring names
  them); anything else, a Python exit code that disagrees with CMake's, or an
  incomplete Python check fails the comparison.
  `tests/scripts/boundary_equality_tests.py` (21 tests) proves each
  recogniser accepts its difference and refuses near misses, and runs the
  real core script on a `target_link_libraries` call whose generator
  expression holds `)` (D4, both parts).
- **`BPR_BOUNDARY_CHECKER=compare`** in `tests/scripts/boundary_checker_support.py`:
  every `run_check` of either contract stages its tree, runs both checkers
  and fails the case on any undeclared difference (the drift check while both
  coexist); `BPR_BOUNDARY_EQUALITY_LOG` keeps one JSON line per comparison.
  `boundary_equality.py history` exports the scan roots plus the three files
  the gates read by name (`CMakeLists.txt`, `tests/CMakeLists.txt`,
  `scripts/designated_live_macos_capsule.py`) of each of the 40 most recent
  commits that changed either gate with `git archive`, and runs both current
  checkers over each, the architecture script from inside the tree as in a
  checkout.
- **Rule coverage (AC03)**: when the Python checker runs a contract
  (`python` or `compare`), its full run ends by listing every registered rule
  that no case fired with one of its own messages (a D2 missing-file message
  does not count) and that `tests/scripts/boundary_rule_coverage.py` does not
  exempt with a reason; any such rule, or an exemption naming no rule, fails
  the contract. The first run found 29 architecture rules and one core rule
  fired by no case; ten new architecture cases and one core case fire them
  all, so the exemption lists are empty.
- **Port fixes found by the comparison**:
  - `strip_markdown_resource_denial` said its message from each of the
    script's three loops; the port said it once from a rule of its own
    (`arch.markdown-resource-denial`, removed). The three rules now say it
    where the script did, so the counts agree (172 architecture rules).
  - A CMake command error in a rule (`string(SUBSTRING)` out of range) stops
    that rule; if the rule has said nothing yet the run now fails (exit 2)
    instead of passing silently. Every current call site says a violation
    before it can reach the error.

### Equality record

Record files: [contracts](RFC-BPR-0135-equality/contracts.json) (counts and
every comparison that was not plainly identical) and
[history](RFC-BPR-0135-equality/history.json) (every commit, gate and prefilter
setting). Mac, Python 3.15, cmake 4.4.4, both at `66c05a7b5`.

| Trees | Comparisons (each prefilter on and off) | Identical sets | Declared | Undeclared |
|---|---|---|---|---|
| Architecture contract, 180 tests (1,049 case and subtest identities) | 1,145 | 1,127 (2 of them after a CMake command error) | D2: 18 | 0 |
| Core contract, 16 tests (187 identities) | 189 | 188 | D4: 1 | 0 |
| History: 40 commits `82db87257`..`004910e4b`, architecture and core | 80 | 80 (old trees break current rules: 0-24 architecture violations each, 315 in all, the same in both) | none | 0 |

Each declared difference with the check that recognised it:

- **D2** (18 contract comparisons, the same with the prefilter off): the script
  stopped on `file(READ)` of a file that is absent from the tree; the new set
  holds `required file is missing: <path>` and every message the script said.
- **D4** (`test_qt_provider_and_effect_headers_are_rejected`, the
  `QNetworkAccessManager` header): the core script stopped at its first
  `message(FATAL_ERROR)`; the new list starts with that message and holds one
  more. The generator-expression part is recognised in
  `boundary_equality_tests.py` (no contract case or history tree holds one).
- **D1** and **D3** did not occur: no compared tree counted a `;`-split
  message, and no difference arose from CRLF. Their recognisers are tested.

Negative controls: a changed core message makes the core contract fail in
`compare` mode (4 failures naming both messages); an extra core rule no case
fires makes the core contract fail in `python` mode (`RULE COVERAGE: rule
core.negative-control-unfired ...`, exit 1). An extra architecture rule no
case fires makes the architecture contract fail in `python` mode (`Ran 180 of
180 tests in 240.688s`, then `RULE COVERAGE: rule
arch.negative-control-unfired ...`, `FAILED (problems=1)`). Both rules were
removed afterwards.

### The faithful-port uncertainties, classified

1. **A CMake command error stops the script; the port stops only the rule.**
   It occurs in two contract subcases
   (`test_linux_vault_requires_exact_service_and_session`, fragments
   `secret_service_open_sync` and `secret_collection_for_alias_sync`): the
   script stops at `string(SUBSTRING)` after saying the ordering violation,
   and the sets are identical because no later rule fires on those trees. It
   would differ only on a tree that also violates a rule after the stop; no
   compared tree does. Not a bug in the record; the silent-pass hole it hid is
   fixed (above). It is not a declared difference, so a tree that hits it
   fails the comparison and goes to the owner. Recommendation: no D5.
2. **Message order** (the kept-runner sweep split into its own rule): AC02
   compares sets; order never produced a difference. No action.
3. **`CMakeLists.txt` scope** (the script's recursive glob from the root, the
   port's scan roots): no compared tree differs, and across HEAD and the 40
   history commits no tracked `CMakeLists.txt` outside the root and the scan
   roots (20-25 per tree) matches a runtime or telemetry pattern. The
   narrower scope is the RFC's own rule ("no scan starts at the root"), so it
   is not a port bug. Recommendation: no D5; on a full checkout it only stops
   build trees and nested worktrees from being scanned.
4. **A missing file stops fewer checks**: D2, recognised in all 18 comparisons.
5. **Contract speed**: in `compare` mode the architecture contract took 11 min
   19 s at 4 jobs (two Python runs and a CMake run per case); its slowest
   cases were `test_designated_live_supervisor_observes_before_app_launch`
   (265 s) and `test_cli_runner_requires_explicit_bounded_process_lifecycle`
   (254 s). Not an equality question: the serial time is recorded by
   [[BPR-2521]] (AC07). In `python` mode the contract took 241 s at 4 jobs; its
   slowest case, `test_designated_live_supervisor_observes_before_app_launch`,
   103 s. A profile of `test_cli_runner_requires_explicit_bounded_process_lifecycle`
   run alone (35 s, 107 checks) puts 14 s in `cmake_dialect.replace`'s
   match-by-match loop under `compact()` and `code_compact()` (5.5 million
   pattern searches), mostly from `github_kept_runner`. A fast path for
   anchor-free patterns that cannot match empty, and caching each file's
   compacted text across rules, are the obvious remedies; either changes the
   port, so the comparison above must be rerun after it.

### Verification (Mac, 2026-12-06, `66c05a7b5`)

| Check | Result |
|---|---|
| `BPR_BOUNDARY_CHECKER=compare` architecture contract | `Ran 180 of 180 tests in 678.761s, 4 at a time`, OK, no rule-coverage finding |
| `BPR_BOUNDARY_CHECKER=compare` core contract | 16 tests OK, no rule-coverage finding |
| `boundary_equality.py history` (40 commits, `--jobs 4`) | 160 of 160 identical, exit 0, 7 min 28 s |
| Default (cmake) architecture contract, the CTest row's mode | `Ran 180 of 180 tests in 140.492s, 4 at a time`, OK |
| Core contract in `cmake` and `python` modes | 16 OK each |
| `tests/scripts/boundary_equality_tests.py` | 21 tests OK |
| `tests/scripts/cmake_dialect_tests.py`, `verify_architecture_boundaries_tests.py` | OK, OK |
| `verify_architecture_boundaries.py --root . --gate architecture` / `--gate core` | 0 violations each |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

Exit status (milestone accepted on macOS):

- Every contract case reports the identical violation set from both
  checkers, except D2 and D4, each named with its recognising check: met.
- Both checkers agree on the scan roots of the 40 most recent gate-changing
  commits, prefilter on and off: met.
- Each registered rule is fired by a contract case or exempted with a reason,
  and adding a rule without either fails the contract: met whenever the
  Python checker runs the contract. The CTest row
  `architecture_boundary_contract` still runs the CMake script until
  [[BPR-2521]] switches it, and the check is live in the row from then on.

Open items carried forward:

1. [[BPR-2521]]: the switch makes `python` the contracts' default, which
   turns the rule-coverage check on in both CTest rows; keep `compare` until
   the CMake scripts are removed, and drop it with them.
2. Windows, Ubuntu 26.04 and WSL2 ([[BPR-2523]], [[BPR-2520]]): not run;
   nothing here is certified off macOS.
3. `milestone_checkpoint.py bind` still refuses the board (older protected
   plans); continuation stays in this file.

## Milestone `python-3-13-floor` ([[BPR-2520]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. Candidate: lane commit `1a751616a`. No engine change; AgentSkills is untouched by this milestone.

### Interpreter versions, recorded before the floor moved

Read-only queries over SSH from the Mac (`ssh aito-main-win`, the configured
alias for JaegAW, the signing PC that hosts the `bpr-main-win` and
`bpr-main-linux` stations), 2026-12-06. Nothing else was run on either host.

| Host | Interpreter | Version |
|---|---|---|
| JaegAW, Windows (`hostname` JaegAW; Git Bash `MINGW64_NT-10.0-26300`) | `py -3` -> `C:\Users\mikem\AppData\Local\Python\pythoncore-3.14-64\python.exe` | 3.14.7 |
| | `python3` on the SSH `PATH` (WindowsApps alias, same install) | 3.14.7 |
| | `python` on the SSH `PATH`, `C:\Program Files\Python314\python.exe` | 3.14.6 |
| | `py -0p`: only one registered runtime, `-V:3.14` | 3.14.7 |
| WSL2 guest `Ubuntu` (state Running, version 2; Ubuntu 26.04 LTS, kernel `6.18.33.2-microsoft-standard-WSL2`), `wsl.exe -d Ubuntu --exec bash -lc` | `python3` on the login `PATH` -> `/home/mmarcin/.local/bin/python3` -> `/home/mmarcin/.local/bpr-toolchain/python/bin/python3` | 3.13.15 |
| | `/usr/bin/python3` and `/usr/bin/python3.14` (system) | 3.14.4 |

Every interpreter either host would pick is 3.13 or newer, so the floor
moved. The WSL2 login shell picks the 3.13.15 toolchain interpreter, exactly
at the floor; the system interpreter is 3.14.4.

### What was built

- **One floor.** `BPR_PYTHON_MINIMUM_VERSION` is `3.13`. The three CMake
  files that named their own `3.10` (`cmake/BprReleaseCohort.cmake`,
  `cmake/BprTestIsolation.cmake`, `packaging/Install.cmake`) now use
  `${BPR_PYTHON_MINIMUM_VERSION}`. `MINIMUM_PYTHON` in
  `scripts/verify_documentation.py` and its tests is `(3, 13)`, and so is
  every other interpreter guard under `scripts/` and `tests/` (the RFC-0017
  scripts and tests, the live courses and canaries, `betterleaks.py`,
  `contained_temporary_support.py`, the hash evaluation, the GCC survey).
- **New entry points refuse by name**: `boundary_equality.py`,
  `boundary_equality_tests.py`, `cmake_dialect_tests.py`,
  `generate_cmake_dialect_vectors.py` and
  `verify_architecture_boundaries_tests.py` gained the guard
  `verify_architecture_boundaries.py` already had.
- **`python_floor_contract`** (`tests/scripts/python_floor_tests.py`, a new
  CTest row): the declared floor is 3.13; every `MINIMUM_PYTHON...` tuple and
  `sys.version_info < (x, y)` guard under `scripts/`, `tests/` and
  `packaging/` names it; no CMake file names a literal Python version; the
  documentation gate, its tests, the boundary checker, the five entry points
  above and the contract itself refuse 3.12 with exit 2, `requires Python
  3.13 or newer`, the version found and the interpreter's path, with nothing
  on standard output and no traceback; the floor itself gets through; with a
  real `python3.12` on `PATH` the same refusals are checked on it; no live
  Markdown (all tracked `*.md` except issues, verification, RFCs, vendored
  and coding-standard trees) states a 3.10, 3.11 or 3.12 requirement.
- **Documents**: `AGENTS.md`, `docs/development/build-and-test.md` (with a new
  section, "Python 3.13 on Debian 12 and Ubuntu 24.04": uv for either release,
  the deadsnakes PPA on Ubuntu 24.04, the system `python3` left alone),
  `build-and-test-reference.md`, `betterleaks.md`,
  `release-packaging-maintainers.md`, the `publish-release` Linux and Windows
  references and the `cli-read-v1` fixture README say 3.13.
- `contained_temporary_support.py` keeps its `onerror` adapter, now below the
  floor; its test names that branch `ONERROR_BRANCH` instead of
  `FLOOR_BRANCH` and still runs it.

Kept as it was, deliberately: the managed BetterLeaks hook's own message
("Python 3.10+ is required", printed only when no `python3` exists at all) and
`scripts/betterleaks/check_local.py`'s check of it. `betterleaks.py` compares
an installed hook byte for byte with `hook_text()` and refuses to manage one
that differs, so changing the text would strand every hook already installed
(BPR's own checkouts have one). `betterleaks.py` itself now refuses below
3.13, and `betterleaks.md` says 3.13+ and explains the old message. Changing
the message needs a hook-version migration. `third_party/icu/rebuild/README.md`
("Python3.12 or newer") is the ICU data rebuild's own tool requirement, run on
Ubuntu 26.04, and was left alone.

### Verification (Mac, 2026-12-06, Python 3.15.0, cmake 4.4.4)

| Check | Result |
|---|---|
| `tests/scripts/python_floor_tests.py` | 8 tests OK, 1 skipped (no `python3.12` on `PATH`) |
| Same with uv's CPython 3.12.15 on `PATH` as `python3.12` | 8 tests OK, none skipped |
| uv's 3.12.15 running `scripts/verify_documentation.py --root .` / `scripts/verify_architecture_boundaries.py --root . --gate core` | exit 2 each: `... requires Python 3.13 or newer; this is 3.12.15 at <path>.` |
| Negative controls, one each (then restored): a live course's guard set to `(3, 12)`; `BprTestIsolation.cmake` given `find_package(Python3 3.12 ...)`; `CONTRIBUTING.md` given "Needs Python 3.11 or newer." | 3 failures, each naming its file and line |
| `cmake --preset core-only` (fresh tree in the lane) | configured; `Found Python3: .../python3.15 (found version "3.15.0")` |
| CTest on `core-only`: `python_floor_contract`, `contained_temporary_support_contract`, `documentation_structure`, `documentation_issue_graph_contract`, `skip_report_contract`, `core_dependency_boundary`, `core_boundary_contract`, `test_network_isolation_manifest`, `test_network_isolation_structure_contract` | 9 passed |
| `dependency_modernization_contract` (its floor literal now `"3.13"`) | Passed, 115.40 s (after the cache repair below) |
| `verify_documentation_tests.py`, `contained_temporary_support_tests.py`, `verify_architecture_boundaries_tests.py`, `cmake_dialect_tests.py`, `boundary_equality_tests.py`, `skip_report_tests.py`, `record_rfc0017_anonymous_contracts_tests.py`, `validate_rfc0017_public_preview_decision_tests.py`, `verify_rfc0017_test_inventory_tests.py` | 88, 11, 1, 6, 21, 9, 166, 44, 20 tests OK |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

`dependency_modernization_contract` first failed two cases in the fresh
`core-only` tree: a `core-only` configure never fetches mimalloc, so the
row's sandboxed scratch configure tried to download it, got no network and
left a zero-byte `build/.cpm-cache/mimalloc-3.5.3.tar.gz`, which every later
configure then refused ("does not match pinned 3.5.3"). With that file removed
and the archive fetched once outside the sandbox (1,455,942 bytes, the pinned
size), the row was run again (above). Not a floor question; a fresh lane tree
needs the archive before the row can run offline.

Exit status (milestone accepted on macOS):

- The Windows release host's and the WSL2 guest's interpreter versions are
  recorded before the floor moves: met (above).
- `BPR_PYTHON_MINIMUM_VERSION` and `MINIMUM_PYTHON` say 3.13; a 3.12
  interpreter is refused by the documentation gate and by the checker with
  the required version, the version found, its path and exit 2: met, on a
  simulated and a real 3.12.
- No live document states a 3.10 requirement, and Debian 12 and Ubuntu 24.04
  contributors are told how to install a newer Python: met, except the managed
  BetterLeaks hook's built-in message, kept for the reason above.

Open items carried forward:

1. Windows and Ubuntu 26.04 runs of `python_floor_contract` happen with the
   rest of the off-Mac evidence ([[BPR-2523]]); the queries above only read
   versions.
2. Removing the `onerror` adapter from `contained_temporary_support.py`, and
   moving the BetterLeaks hook to a version 2 whose message says 3.13, are
   follow-ups nobody has filed; neither blocks this RFC.

## Milestone `pinned-install-and-switch` ([[BPR-2521]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. No engine change: AgentSkills is untouched by this milestone and
BPR stays pinned to the engine already on AgentSkills `main` (`9c0b7c1`,
payload `sha256:97f880ca…`). Port commits `01e0bd67a` and `e08eb308e`, then
the switch, `e602546e1`; the checks below ran on that tree.

### Speed, then the equality record again

The equality-proof milestone found the in-process contract slow, mostly in
`cmake_dialect.replace` under `compact()` and `code_compact()`. Two port
changes, each followed by a full rerun of the comparison:

- `01e0bd67a`: a CMake pattern with no `^` that cannot match empty steps
  exactly as Python's own iteration, so `MATCHALL` and `REPLACE` run it
  through `finditer` and `sub` in C; the gate keeps each `REGEX REPLACE`
  result for the run, so rules that compact the same file do it once.
  `test_cli_runner_requires_explicit_bounded_process_lifecycle` went from
  35 s to 18.5 s.
- `e08eb308e`: each pattern also knows a set of literals one of which every
  match contains; with the prefilter on, a text holding none of them is not
  searched, and the effect-owner rules get the same check. The architecture
  gate on the tree went from 9.6 s to 5.7 s.

`cmake_dialect_tests.py` holds the fast path to CMake's stepping on every
plain pattern and replacement form it tries, every match to the literal set,
and the prefilter on and off to the same results.

The comparison was rerun after each change, with the CMake scripts still
present; the [record files](RFC-BPR-0135-equality/) now hold the run at
`e08eb308e` (Mac, Python 3.15, cmake 4.4.4). Both runs gave exactly the
numbers of the equality-proof record:

| Trees | Comparisons (each prefilter on and off) | Identical sets | Declared | Undeclared |
|---|---|---|---|---|
| Architecture contract, 180 tests (1,049 case and subtest identities) | 1,145 | 1,127 (2 after a CMake command error) | D2: 18 | 0 |
| Core contract, 16 tests (187 identities) | 189 | 188 | D4: 1 | 0 |
| History: 40 commits `82db87257`..`004910e4b`, both gates | 80 | 160 of 160 runs identical | none | 0 |

Rule coverage reported nothing in either compare run. The CMake scripts were
deleted only after the run at `e08eb308e`.

### The switch

- **Rows and target.** `architecture_boundaries`, `core_dependency_boundary`
  and `check_boundaries` run `scripts/verify_architecture_boundaries.py
  --root <source> --gate architecture|core` with `Python3::Interpreter`. Two
  new rows: `architecture_boundary_entry_contract`
  (`verify_architecture_boundaries_tests.py`) and `cmake_dialect_contract`
  (`cmake_dialect_tests.py`).
- **Binding.** `scripts/verify_test_network_isolation.py` binds
  `architecture_boundaries` to the exact Python command (sandbox prefix, the
  interpreter, the entry, `--root`, `--gate architecture`). Its `--cmake`
  argument fed only the old binding and is gone, with the one CMake caller.
- **Contracts.** `boundary_checker_support.py` runs the Python checker only:
  in process, or the command over a staged tree for the `on_disk` cases. The
  `cmake` and `compare` modes went with the scripts, and so did
  `boundary_equality.py`, its capture script and its tests (the record above
  stays). The architecture contract runs serially under `unittest`; the
  thread pool, `BPR_CONTRACT_JOBS` and `PROCESSORS 4` are gone, so the row
  declares no `PROCESSORS`. Both contracts' full runs end with the
  rule-coverage check.
- **Negative control (AC05).** `BPR_BOUNDARY_CHECKER=always-pass` replaces the
  checker with one that passes every tree, in process and on disk.
  `verify_architecture_boundaries_tests.py` runs both contracts that way and
  requires each to fail: the architecture contract fails 837 checks, the core
  contract 181.
- **Pinned engine (AC09).** `mask skill dev-link agentskills/cpp-architecture-rules
  --to-pinned` returned this worktree's `.agents/skills/cpp-architecture-rules`
  (and the `.claude` copy) to the store payload `97f880ca…` that
  `.mask.lock.json` pins at `9c0b7c1`; `mask list` shows it `linked` at
  `9c0b7c1`, `mask status` "ready". `.mask.json` holds no dev-link (it never
  did: a dev-link is MASK project state). The entry now hashes the deployed
  files as MASK hashes a payload (path, mode, size and SHA-256 per file,
  canonical JSON; `__pycache__` excluded; every file 100644 on Windows) and
  exits 2 naming the skill and `mask repair` when the skill is missing, when
  the lock pins no payload for it, or when the files are not the pinned
  payload (a dev-link to edited sources included). The entry tests cover
  each, on a copied checkout, with neither a pass nor a violation reported.
- **Removed and rewritten.** `cmake/VerifyArchitectureBoundaries.cmake` and
  `cmake/VerifyCoreBoundary.cmake` are deleted. The live documents the RFC
  lists (`.gitattributes`, `ai-agent-boundary.md`,
  `github-host-implementation.md`, `security-threat-model.md`,
  `system-architecture.md`, `build-and-test-reference.md`,
  `src/adapters/qt/AGENTS.md`, the comments in `linux_secret_service.cpp`,
  `linux_secret_service.hpp` and `system_browser_opener.hpp`) name the gate
  or its rules instead; `build-and-test.md` says what `check_boundaries` runs
  and that the engine is a MASK pin. The rule modules' docstrings cite "the
  former CMake gate" with its line numbers at `79aa8a652`, and `core.py`
  now carries the dependency-approval comments the core script held. The
  architecture rules' skip of the script's own path went with the script.
  Links to the scripts in RFC-BPR-0080, 0082 and 0083 and two of their
  imported drafts became plain names, as BPR-2309 did for removed sources.
  `release-packaging-maintainers.md` names MASK beside Python 3.13 and says
  why. `tests/AGENTS.md` states the new-rule rule (a rule ID, a contract case
  that fires it, no unbounded pattern). `.mask/skill-config/cpp-architecture-rules/project.md`
  tells the engine skill where BPR's entry, rules and contracts are.

### Verification (Mac, 2026-12-06, Python 3.15.0, cmake 4.4.4)

The machine was shared: load average about 8.9 from other work during the
timings.

| Check | Result |
|---|---|
| AC07 gate, cold (`python3 -B`, three runs each) | architecture 5.7-6.1 s; core 0.44 s. `--no-prefilter`: 12.7 s and 1.8 s. The deleted CMake scripts at the same time: 25.7 s and 2.2 s |
| AC07 contracts, serial, one process | `architecture_boundary_tests.py` 138.6 s, 180 tests OK, no rule-coverage finding; `core_boundary_tests.py` 0.20 s, 16 OK. (Before: 425 s serial and 113 s at 4 jobs with CMake; 241 s at 4 jobs in process before the speed work) |
| `architecture_boundary_contract` row properties | no `PROCESSORS` (CTest JSON) |
| Entry tests (missing engine, changed or extra file, lock without the engine, always-pass control) | 4 tests OK |
| `cmake_dialect_tests.py` | 8 tests OK |
| CTest on `core-only` (sandboxed), 14 rows | all passed: `core_dependency_boundary` 0.50 s, `core_boundary_contract` 0.23 s, `architecture_boundaries` 5.82 s, `architecture_boundary_contract` 138.63 s, `architecture_boundary_entry_contract` 0.65 s, `cmake_dialect_contract`, `git_protocol_boundary`, `documentation_structure`, `documentation_issue_graph_contract`, `contained_temporary_support_contract`, `python_floor_contract`, `skip_report_contract`, `test_network_isolation_structure_contract`, `test_network_isolation_manifest` |
| `tests/scripts/verify_documentation_tests.py`, `verify_test_network_isolation_tests.py`, `python_floor_tests.py` | 88, 74, 8 OK (1 skipped: no `python3.12` on `PATH`) |
| Live-document search for either script name outside `docs/verification`, `docs/issues`, `docs/rfcs` | no match |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |
| C++ comment edits, `_coding-standard/scripts/format_check.py` (clang-format 22.1.8) | passed |
| Engine tests from the pinned deployment; AgentSkills `check_package_privacy.py` | 35 OK; `2 package(s), 0 finding(s)` |

### Other hosts (read-only, 2026-12-06)

Read-only queries over `ssh aito-main-win`: MASK is installed on the Windows
host (`C:\Users\mikem\AppData\Local\Programs\MASK\mask`) and in the WSL2
guest (`~/.local/bin/mask`, MASK 0.3.0). The WSL2 checkout
`~/BetterPullReview` is at `1141d164bc` and its lock does not pin
`cpp-architecture-rules`. Nothing was installed or run there: installing the
pinned skill and running the gate through it on the Windows host, the Ubuntu
26.04 host and the WSL2 guest is [[BPR-2523]]'s, as its AC09 scope states.
Until a host runs `mask repair` on a checkout carrying this lock, its
`architecture_boundaries` and `core_dependency_boundary` rows exit 2 naming
the skill; they never pass silently.

Exit status:

- Pinned install, no dev-link, exit 2 when the skill is missing or at
  another version: met on macOS.
- The Windows host, the Ubuntu 26.04 host and the WSL2 guest recording the
  pinned skill installed and running "before the rows switch": not met. The
  coordinator's mandate kept this milestone to the Mac and SSH to read-only;
  the rows switched on this lane first, and the evidence moves to
  [[BPR-2523]] (AC09 there). Nothing of the switch is on `main` yet.
- Rows and binding on the Python checker, no `cmake -P` gate, manifest
  passing: met on macOS.
- No thread pool or `PROCESSORS 4`, the always-pass control fails both
  contracts, the Mac's cold gate time and serial contract times recorded:
  met.
- Neither script exists, the documentation gate passes, no live document
  names either script, release documentation names MASK, `tests/AGENTS.md`
  states the rule: met.

## Milestone `comment-literal-fix` ([[BPR-2522]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. Candidate: lane commit `b48485e34`. No engine change: the
engine's lexer and its `code`, `code_compact` and `bare` views already did
what the fix needs, so AgentSkills is untouched and BPR stays pinned at
`9c0b7c1` (the entry's payload check passed on every run below).

### What changed

- **The rules.** Every rule the RFC names now reads a lexer view through a new
  `Gate.view(path, name)` (`g.read` is `g.view(path, "raw")`):

  | Former CMake lines | Rule | Before | Now |
  |---|---|---|---|
  | 4316-4333 | `arch.github-process-runner-worker`, `-surface`, `-environment` (the runner's `code_compact`) | `bpr_strip_block_comments`, `//[^\r\n]*` to a space, compacted | `code_compact` |
  | 4659-4661 | `arch.github-kept-runner` | the same | `code_compact` |
  | 6472-6476 | `arch.qt-shadowed-members` | the same, then one-character and one-line string literals to a space | `bare` (literals emptied to `""` and `''`) |
  | 6516 | `arch.desktop-notification` | `//[^\n]*` to a space | `code` |
  | 6669 | `arch.sqlite-add-column` | `//[^\r\n]*` removed | `code` |

  The two line-comment rules now also skip block comments. Every other rule
  still reads raw text (RFC: raw-text rules stay raw).
- **Removed from the gate**: `cmake_dialect.strip_block_comments` and
  `arch_common.code_compact`, the only legacy stripped views BPR had (the
  engine never had one). The script's derivations now live only in
  `tests/scripts/boundary_legacy_views.py`, as a control; the `BLOCKS`
  dialect vectors still hold its `strip_block_comments` to the CMake function.
- **Kept**: the CMake regular-expression dialect (`cmake_dialect.py`). Every
  rule still matches and replaces with it (`g.m`, `g.replace`, `g.matchall`),
  so it is still needed; moving a rule family off it is a later change for
  that family, as the RFC says of code-only views.
- **Control** `BPR_BOUNDARY_CHECKER=legacy-views`
  (`boundary_checker_support.py`): every case runs in process with
  `Gate.view`'s `code`, `code_compact` and `bare` replaced by the script's
  derivations (the SQLite rule's removal without a space is written as a
  space there; no case depends on it).
- **Contract cases** (`CommentAndLiteralViewTests` in
  `architecture_boundary_tests.py`, five tests, 17 checks):
  - a `/*` inside a string: the kept-runner and Qt rules see the code before
    a later `*/`;
  - an unterminated comment: what follows it is a comment for the
    kept-runner, Qt, notification and SQLite rules;
  - `//` inside a string: all four rules see the rest of the line;
  - raw strings: a multi-line raw string hides a declaration-like line from
    the Qt rule; a raw string's `"`, `/*` and `//` open nothing;
  - digit separators: a `'` in a number opens no character literal, so the
    rest of the line stays visible to the Qt rule and a block comment after
    it still counts as one for the notification rule.
- **Required failure**: `verify_architecture_boundaries_tests.py` (row
  `architecture_boundary_entry_contract`) runs those tests under
  `legacy-views` and requires all five to fail with 16 failing subcases (the
  one remaining check, separators beside a `'"'` literal, is a plain pass
  both views get right).
- Documents: `tests/AGENTS.md` (a rule that ignores comments or literals
  reads a lexer view, never a stripping pattern), the engine skill's
  `.mask/skill-config/cpp-architecture-rules/project.md`, the dialect and
  gate docstrings, the vector generator's `BLOCKS` note.

### What it changes on the current tree

Recorded at `b48485e34` against the port as it stood at `935fe8d49`
([record file](RFC-BPR-0135-comment-literal/tree.json), every file with its
causes):

- **Verdicts**: none. Both gates report 0 violations before and after. A trace
  of every pattern check the architecture gate makes (`g.m` and `g.matchall`,
  keyed by rule, file and pattern: 98,692 keys) is identical before and
  after, so no check on any file changed its answer, hidden or not.
- **Texts the rules read** (whitespace runs made one space on both sides):

  | Rule (view) | Files in scope | Text differs | Causes (files) |
  |---|---|---|---|
  | runner rules (`code_compact`) | 1 | 0 | |
  | `arch.github-kept-runner` (`code_compact`) | 1,758 | 66 | `//` in a string 63, `//` in a raw string 3, `/*` in a string 2, `*/` in a string 3 |
  | `arch.qt-shadowed-members` (`bare`, literals written as one space as the script did) | 458 | 13 | encoding prefix (`u'x'`, `U'x'`) left behind 7, raw string 4, `//` in a string 3, `/*` in a string 1 |
  | `arch.desktop-notification` (`code`) | 1,758 | 143 | block comment now skipped 80, `//` in a string 63, `//` in a raw string 3, `/*` in a string 2, `*/` in a string 1 |
  | `arch.sqlite-add-column` (`code`) | 55 | 0 | |

  Every differing file has an identified cause; in each the script's text
  had lost code after a `//` or `/*` inside a literal, or kept a comment.
- **The RFC's recorded difference**, recounted over the 1,758 `src` sources:
  the script's stripping stops at an unterminated `/*` in the same six
  sources the RFC names (five hold it in a literal; `review_cycle_ignore.cpp`
  holds it in a `//` comment), and 64 files hold `//` inside a literal, as
  the RFC says. The lexer finds no real unterminated comment. Resolved: the
  rules no longer read the script's text for any of them.
- **Triage**: nothing was uncovered. With the hidden text visible no rule
  reports a violation and no check changes, so there is no finding in `src`
  to fix or report.

### What it changes in the contract

Under `legacy-views` the whole architecture contract fails exactly the 16
new subcases (`Ran 185 tests`, `FAILED (failures=16)`); the 180 earlier cases
give the same verdict either way. Against a scratch copy of the engine lexer
with the digit-separator branch removed (a `'` after a digit always opens a
character literal; not committed), the five tests fail only in the two
digit-separator subcases meant to catch it.

### Verification (Mac, 2026-12-06, Python 3.15.0, cmake 4.4.4, `b48485e34`)

| Check | Result |
|---|---|
| `verify_architecture_boundaries.py --root . --gate architecture` / `--gate core` | 0 violations each, exit 0; architecture 5.8 s |
| `architecture_boundary_tests.py` (serial, one process) | `Ran 185 tests in 145.716s`, OK, no rule-coverage finding |
| Same with `BPR_BOUNDARY_CHECKER=legacy-views` | `FAILED (failures=16)`, all in `CommentAndLiteralViewTests` |
| `core_boundary_tests.py` | 16 OK |
| `verify_architecture_boundaries_tests.py` (with the new legacy-views test) | 5 OK |
| `cmake_dialect_tests.py`; `generate_cmake_dialect_vectors.py --check` | 8 OK; `vectors match cmake version 4.4.4` |
| `python_floor_tests.py` | OK (1 skipped: no `python3.12` on `PATH`) |
| CTest on `core-only` (sandboxed): `core_dependency_boundary`, `core_boundary_contract`, `architecture_boundaries`, `architecture_boundary_contract`, `architecture_boundary_entry_contract`, `cmake_dialect_contract`, `documentation_structure`, `python_floor_contract`, `test_network_isolation_structure_contract`, `test_network_isolation_manifest` | 10 of 10 passed, 158.8 s |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

Exit status (milestone accepted on macOS):

- What the change does to the current tree and the contract is recorded, and
  what it uncovered is triaged (nothing): met.
- The five contract cases pass on the lexer views and fail against the legacy
  views, enforced by a CTest row: met.
- Legacy stripped views removed from the gate; the CMake dialect kept because
  every rule still uses it; raw-text rules raw: met.

Open items carried forward: Windows, Ubuntu 26.04 and WSL2 runs of these
contracts are [[BPR-2523]]'s; nothing here is certified off macOS.

## Milestone `multi-host-evidence-and-closeout` ([[BPR-2523]], [[BPR-2524]])

Implementer: `rfc-implementer` (Claude Opus 5.5, coordinator-implementer),
2026-12-06. Candidate: lane commit `4aa8749db`, pushed to `origin` as branch
`claude/architecture-gates-python-checker-825901` (owner, 2026-12-06: "Push
the lane instead", answering whether to carry the commits by bundle; that
branch only, no pull request). No engine change; BPR stays pinned at
AgentSkills `9c0b7c1` (payload `sha256:97f880ca…`).

### Which hosts

Both off-Mac hosts are JaegAW, reached as `ssh aito-main-win`: Windows 11
(`10.0.26300`, Git Bash `MINGW64_NT-10.0-26300`, Python 3.14.7 through
`py -3`, cmake 4.4.2) and its WSL2 guest `Ubuntu` (Ubuntu 26.04 LTS, kernel
`6.18.33.2-microsoft-standard-WSL2`, glibc 2.43, Python 3.13.15 from the
login `PATH`, cmake 4.4.2; 20 logical processors, 62 GB). The release
documents make the WSL2 guest the Ubuntu 26.04 host:
`release-packaging-maintainers.md` ("The tested Linux environment is Ubuntu
26.04 under WSL2/WSLg"), the `publish-release` skill ("the signing PC's native
Windows station and Ubuntu 26.04 WSL2 producer") and RFC-BPR-0038 (a native
Ubuntu desktop left the matrix). An independent native Ubuntu 26.04 producer
is preferred "when one is actually available"; none is configured (no SSH
alias, no station). So the RFC's "Ubuntu 26.04 host" and "WSL2 guest" are one
machine here, and no separate host is pending.

### How it ran

On each host a new clone of the pushed branch (`git clone --single-branch`,
at `4aa8749db`, clean), with every helper in a new scratch directory beside
it. The existing checkouts (WSL2 `~/BetterPullReview` at `1141d164bc`) and
the hosts' MASK state were not touched.

`mask repair` could not run through either host's own MASK:

- Both installed MASKs fail every command, `mask status --user` included,
  with `state.invalid` ("Unexpected or missing fields") on their default
  home (`~/.mask`). Both run from source checkouts behind MASK `origin/main`:
  Windows `C:/code/git/ManageAgentSkills` at `c0d508c` (its `origin/main`
  `165ca56`, 2026-11-10), WSL2 `~/ManageAgentSkills` at `c5291a5`. The Mac
  runs `70182b5`, which is `origin/main` `f44b9d5` plus two lock-only commits.
- With a scratch home (`--home`) the Windows MASK gets further, then refuses
  BPR's lock: `workflow.invalid`, "Native roles require a supported agent"
  (`agent: gemini`), from a pinned package's workflow descriptor.

So each host ran MASK `origin/main` `f44b9d5` from a scratch clone with a
scratch home: `tap agentskills`, `tap fetch` (the first `register` hit
MASK's own `git.timeout` while the tap's first fetch ran), `register` with
its reviewed plan (22 skill links and `implement-rfc`'s role setup in the
scratch checkout), then `mask repair` ("Repair: nothing to change"). `mask
list` shows `agentskills/cpp-architecture-rules 9c0b7c1 linked`, and the
deployed directory resolves to the store payload `97f880ca…`. Afterwards each
checkout was unregistered with the same MASK and home, and the clone, the
MASK clone, the homes and the helpers were deleted.

### Results

| Check | Windows 11 (JaegAW) | Ubuntu 26.04, WSL2 guest |
|---|---|---|
| Gate before the engine is deployed, `--gate architecture` and `--gate core` | exit 2 each: "the cpp-architecture-rules skill is not deployed at .agents/skills/cpp-architecture-rules …; run `mask repair` …", no pass, no violation | the same |
| Gate with the lock's payload digest for the skill changed in place (then restored) | exit 2: "… is not the version .mask.lock.json pins (payload sha256:97f880ca…, pinned sha256:000…); run `mask repair` …" | the same |
| Pinned skill installed (`mask repair` after `register`) | `9c0b7c1`, payload `97f880ca…`, status ready | the same |
| AC07 gate, cold, through the pinned skill, three runs | architecture 20.4 s (first run, cold file cache), 9.5 s, 10.5 s, 0 violations; core 0.83, 0.80, 0.80 s, 0 violations. `--no-prefilter`: 21.5 s | architecture 8.5, 8.6, 8.6 s, 0 violations; core 0.59, 0.56, 0.56 s, 0 violations. `--no-prefilter`: 19.3 s |
| AC07 contracts, serial, one process | `architecture_boundary_tests.py` `Ran 185 tests in 226.360s`, OK, no rule-coverage finding; `core_boundary_tests.py` 16 OK, 0.36 s | 185 OK in 205.195 s, no rule-coverage finding; 16 OK, 0.21 s |
| Former CMake gate on the same host (79aa8a652's scan roots, `cmake -P`), for scale | 68.4 s, passes | 50.8 s, passes |
| Engine tests (`unittest discover` in the deployed skill, AC04's `HostileInputTests` included) | 35 OK, 17.7 s | 35 OK, 12.5 s |
| AC04 inputs, each timed through `run_check` and all six views, valid and invalid UTF-8 (limit 5 s) | 400,000-character comment 0.003/0.011 s; 1 MB one-line literal 1.45/1.32 s; 1 MB unterminated literal 1.68/2.00 s; unterminated comment 0.008/0.032 s; raw strings with delimiters 0.016/0.078 s; lone CR 0.026/0.106 s; NUL 0.017/0.055 s; digit separators 1.69/1.45 s; quote/slash run 2.83/2.85 s. Worst 2.85 s | 0.005/0.029; 0.95/1.15; 1.12/1.28; 0.010/0.035; 0.021/0.206; 0.023/0.254; 0.012/0.160; 0.97/1.13; 2.17/2.33 s. Worst 2.33 s |
| The current gate with a 1 MB one-line literal added to `src/adapters/qt/` | 0 violations, exit 0, 9.4 s | 0 violations, exit 0, 8.6 s |
| AC04 control: `VerifyArchitectureBoundaries.cmake` at `79aa8a652` with that file added to its scan roots | crashes after 56 s with `0xC00000FD` (stack overflow), no output; lines 6472-6475 alone on the file crash at line 6475 with `0xC00000FD` after printing the line before it | crashes after 48 s with SIGSEGV (exit 139); lines 6472-6475 alone: SIGSEGV at line 6475 |
| `verify_architecture_boundaries_tests.py` (missing engine, other version, lock without the engine, always-pass control, legacy-views control) | 5 OK, 5.4 s | 5 OK, 3.8 s |
| `cmake_dialect_tests.py` | 8 OK | 8 OK |
| `generate_cmake_dialect_vectors.py --check` against cmake 4.4.2 | failed at `4aa8749db` (below); `vectors match cmake version 4.4.2` with `d817071a7` | `vectors match cmake version 4.4.2` (also with `d817071a7`) |
| `python_floor_tests.py` | 8 OK, 1 skipped (no `python3.12` on `PATH`) | the same |
| `scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` | `DOCUMENTATION_OK` |

The Mac's own times, from the `pinned-install-and-switch` and
`comment-literal-fix` records: architecture gate 5.7-6.1 s cold, core 0.44 s;
contracts 145.7 s (185 tests) and 0.20 s. The timing helper above gives
1.12 s worst on the Mac today (Python 3.15.0).

### Found on Windows and fixed

`generate_cmake_dialect_vectors.py --check` failed on Windows: six vectors
whose results hold a newline came back with CRLF. Every difference was only
that (checked across all 93 vectors), and WSL2's cmake 4.4.2 matched the
committed vectors exactly: `file(WRITE)` on Windows writes a newline as CRLF,
so the generator, not CMake's matching, differed. `d817071a7` has the script
return each result through `string(HEX)`; `--check` then passes on the Mac
(4.4.4), Windows and WSL2 (4.4.2). The vectors file is unchanged.

### Exit status

- The AC04 inputs finish under the fixed 5 s limit on Windows and Linux, and
  the record states what `VerifyArchitectureBoundaries.cmake` at `79aa8a652`
  does on Windows with a 1 MB one-line literal in a Qt adapter source (stack
  overflow `0xC00000FD` at line 6475): met.
- Cold gate time and each contract's serial time on the Windows host and the
  Ubuntu 26.04 host: met.
- The Windows release host and the Ubuntu 26.04 host each record the pinned
  skill installed and the gate passing through it: met, through MASK
  `origin/main` from a scratch clone. The hosts' own MASK installs cannot do
  it today (above): until they are brought to MASK `origin/main` and their
  `~/.mask` state is repaired, `architecture_boundaries` and
  `core_dependency_boundary` on those hosts exit 2 naming the skill, once
  this lane is on `main`. That is the gate's designed refusal, not a silent
  pass, and it is an operational step on JaegAW for the owner, not a gap in
  the criterion.

### Closeout reconciliation ([[BPR-2524]])

Integration pass on the Mac at `d817071a7` (Python 3.15.0, cmake 4.4.4),
CTest on the lane's `core-only` tree, sandboxed: `core_dependency_boundary`
0.55 s, `core_boundary_contract` 0.21 s, `architecture_boundaries` 5.89 s,
`architecture_boundary_contract` 135.56 s, `architecture_boundary_entry_contract`
2.68 s, `cmake_dialect_contract`, `git_protocol_boundary`,
`documentation_structure`, `documentation_issue_graph_contract`,
`python_floor_contract`, `test_network_isolation_structure_contract`,
`test_network_isolation_manifest`: 12 of 12 passed, 151.5 s. Neither
`cmake/VerifyArchitectureBoundaries.cmake` nor `cmake/VerifyCoreBoundary.cmake`
exists; `git grep` for either name outside `docs/verification`, `docs/issues`
and `docs/rfcs` finds nothing; `tests/CMakeLists.txt` holds no `-P` boundary
row and `architecture_boundary_contract` no `PROCESSORS`.

| Criterion | Result | Revision | Evidence |
|---|---|---|---|
| AC01 | Met | `d817071a7` (Mac); `4aa8749db` (Windows, WSL2) | Both gates pass through the Python checker on the Mac's CTest rows and on fresh clones on both off-Mac hosts; no `cmake -P` boundary script in `tests/CMakeLists.txt` or the `required_commands` binding (switch `e602546e1`); `test_network_isolation_manifest` passes |
| AC02 | Met | `e08eb308e` | [Equality record](#equality-record), rerun after the speed changes: 1,145 architecture and 189 core contract comparisons and 160 history runs (40 commits, both gates), prefilter on and off; undeclared 0; declared D2 (18) and D4 (1), each by its recognising check; D1 and D3 recognisers tested, never occurring |
| AC03 | Met | `d817071a7` | Both contracts end with the rule-coverage check (no finding on any host); an unfired added rule fails each contract (negative controls, `equality-proof`) |
| AC04 | Met | `4aa8749db` | Each input under the 5 s limit on macOS (`engine-skeleton-and-dev-link`), Windows (worst 2.85 s) and Linux (worst 2.33 s); control: the former gate at `79aa8a652` overflows the stack (`0xC00000FD`) at line 6475 on Windows with a 1 MB one-line literal in a Qt adapter source |
| AC05 | Met | `9c0b7c1` engine; `4aa8749db` | Engine tests: unreadable file, rule exception, empty required scope and an unevaluated rule each exit 2 naming the cause; the always-pass checker fails both contracts (`architecture_boundary_entry_contract`, all three hosts) |
| AC06 | Met | `b48485e34` | [The comment and literal fix](#milestone-comment-literal-fix-bpr-2522): recorded difference resolved; five contract cases pass on the views and fail under `legacy-views` (16 subcases), enforced by a CTest row; passing on all three hosts |
| AC07 | Met | `4aa8749db`, `d817071a7` | Cold gate and serial contract times on the Mac, Windows and the Ubuntu 26.04 WSL2 host (tables above); `architecture_boundary_contract` declares no `PROCESSORS` |
| AC08 | Met | `1a751616a`; `4aa8749db` | Floor 3.13 in `BPR_PYTHON_MINIMUM_VERSION` and `MINIMUM_PYTHON`; a real 3.12 refused by the documentation gate and the checker with exit 2, the version and the path; Windows (3.14.7) and WSL2 (3.13.15) versions recorded; `python_floor_contract` passes on all three hosts and finds no live 3.10 requirement (the managed BetterLeaks hook's built-in message is kept, with its reason, in `python-3-13-floor`) |
| AC09 | Met | `9c0b7c1` engine; `4aa8749db` | No BPR identifier (AgentSkills `check_package_privacy.py`, 0 findings, and its negative control); AgentSkills runner passes; `.mask.lock.json` pins the skill, `.mask.json` holds no dev-link; missing or mismatched engine exits 2 naming the skill and `mask repair` (entry tests on all hosts, and live on Windows and WSL2); pinned skill installed and the gate passing through it on the Mac, Windows and the Ubuntu 26.04 WSL2 host |
| AC10 | Met | `d817071a7` | Neither script exists; `DOCUMENTATION_OK`; no live document names either script |

The RFC's scoped diff from `13fabe22f` to `d817071a7` holds the eight
delivered cards' work and this milestone's generator fix; nothing in it is
outside the RFC. Every criterion is met on the lane. The RFC becomes
Auto-Verified on `main` only when the lane merges, which the owner has not
authorized: [[BPR-2524]] stays In Progress until then.

### Owner decisions and merge

Owner, 2026-12-06, answering three questions: "Merge and push main"; "Yes,
fix both" (update the MASK installs on JaegAW, Windows and WSL2, repair their
`~/.mask` state and run `mask repair` in their BPR checkouts); "Accept" (AC09's
Windows and Ubuntu evidence made with a scratch copy of MASK `origin/main`
rather than each host's own install). The lane merged as `main` `b3f55b5f2`;
the one conflict, this file, took the lane's version and the merged tree
equals the lane's `797766b35`. `mask repair` in the main checkout deployed the
pinned skill (payload `97f880ca…`); both gates then passed there (architecture
6.1 s, core 0.43 s, 0 violations). RFC-BPR-0135 is Auto-Verified and
[[BPR-2524]] Done.

### JaegAW after the merge

Owner, 2026-12-06, "Yes, fix both". Both MASK installs were source checkouts
behind MASK `origin/main` with four local "upgrade skills" commits each,
touching only that repository's own `.mask.json` and `.mask.lock.json`. On
each, a branch `backup/pre-origin-main-20261206` keeps the old head, and a
merge of `origin/main` (`f44b9d5`) whose tree equals `origin/main` was
committed (Windows `0439657`, WSL2 `c9af1e6`; nothing pushed). The `~/.mask`
JSON files were copied to `~/mask-home-backup-20261206` first. With the
current program both homes read as they are: the `state.invalid` came from
the old program, and no home state needed changing. The ManageAgentSkills
project was then repaired to its new lock (its generated role files backed
up and replaced); `mask tap fetch agentskills` brought each tap to `9c0b7c1`.

`mask repair` in the BPR checkouts (Windows `C:/code/git/BetterPullReview`,
WSL2 `~/BetterPullReview`): "nothing to change". Neither checkout was moved
to the new `main`: each has local "chore(mask): upgrade skills" commits
(Windows `c58228232`, WSL2 `1141d164bc`), so it is no fast-forward. A fresh
clone of `main` `12d7a32ab` on each host, registered with the host's own MASK
and default home, then unregistered and removed, deployed the pinned skill
and passed both gates: Windows architecture 18.0 s, core 0.78 s; WSL2 8.98 s
and 0.57 s; 0 violations each.

Left as found: the release-source projects `D:/BetterPullReview-release-v053/source`
(Windows) and `~/bpr-v053-release` (WSL2) report implement-rfc role files
needing setup, as before this round.

## Checkpoint

RFC-BPR-0135 is Auto-Verified on `main` (merge `b3f55b5f2`); every card
[[BPR-2516]] to [[BPR-2524]] is Done. JaegAW's MASK runs the gate through its
own install. Remaining outside the RFC: the Windows and WSL2 BPR checkouts
carry local MASK-upgrade commits and need a merge with `main`, then `mask
repair`, before their boundary rows run the Python checker. BPR stays pinned
at AgentSkills `9c0b7c1`. The lane worktree is pinned (no dev-link); before
removing it, `mask unregister` it.
