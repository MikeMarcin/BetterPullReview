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

## Checkpoint

Milestone `faithful-port` is accepted on macOS ([[BPR-2517]] and
[[BPR-2518]] Done). Next eligible: `equality-proof` ([[BPR-2519]]).
`python-3-13-floor` ([[BPR-2520]]) remains eligible once the Windows and WSL2
interpreter versions are known.
