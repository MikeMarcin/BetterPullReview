# RFC-BPR-0135 verification

Plan `architecture-gates-python-checker-v1`
([milestones](../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md)).
Lane `claude/architecture-gates-python-checker-825901`; RFC base
`13fabe22fda47869879f23f5af84528ee9479996`. Execution strategy
`coordinator-implementer` ([selection](RFC-BPR-0135.selection.json)). Mandate
(owner, 2026-12-06): "Implement the RFC at .../docs/rfcs/drafts/RFC-DRAFT-0001-architecture-gates-python-checker.md."
No amendments.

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

## Checkpoint

Milestone `engine-skeleton-and-dev-link` is accepted on macOS ([[BPR-2516]]
Done). Next eligible: `faithful-port` ([[BPR-2517]], then [[BPR-2518]]);
`python-3-13-floor` ([[BPR-2520]]) is also eligible but needs the Windows and
WSL2 interpreter versions first.
