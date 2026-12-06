---
id: "RFC-BPR-0135"
title: "The architecture gates are one Python checker over a declared rule table"
status: "Auto-Verified"
metadata: {"origin":"owner, 2026-12-06 (verbatim below)","inspected_revision":"79aa8a652","plan":"Fable 5.2 planning pass, 2026-12-06, folded in below","decided":"owner, 2026-12-06: Python 3.13 is the floor; the reusable engine lives in AgentSkills and follows the clang-split-refactor precedent; BPR consumes it through a MASK link, a dev-link while building; the six remaining recommendations accepted (\"Accept all six\")","open_questions":0,"milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"baseline":"13fabe22fda47869879f23f5af84528ee9479996","mandate":"owner, 2026-12-06: \"Implement the RFC at .../docs/rfcs/drafts/RFC-DRAFT-0001-architecture-gates-python-checker.md.\"","amendments":["owner, 2026-12-06: \"Yes, add D4\" (Declared differences, D4)"],"imported":"2026-12-06 from docs/rfcs/drafts/RFC-DRAFT-0001-architecture-gates-python-checker.md; cards BPR-2516 to BPR-2524"}
depends_on: ["RFC-BPR-0001"]
---

# The architecture gates are one Python checker over a declared rule table

The owner, 2026-12-06, verbatim:

> A while ago we figured out we wasted a large amount of time on our release
> running cmake architecture checks. And just now we wasted a ton of time
> because cmake had a bug where a regex was crashing. I want to find a faster
> and stable alternative or if there isn't one we should build it.

Afterwards the owner asked whether the result should become a reusable skill
for other C++ projects, named
`AgentSkills/skills/clang-split-refactor` as the precedent, chose Python
3.13 as the floor after reading the
[Python version status page](https://devguide.python.org/versions/), and
chose a MASK link for the engine.

Implementation plan: [architecture-gates-python-checker-v1](plans/architecture-gates-python-checker-v1/MILESTONES.md); cards [[BPR-2516]] to [[BPR-2524]]; verification [RFC-BPR-0135](../verification/RFC-BPR-0135.md).

Observations below were read at `79aa8a652` unless a line says otherwise.

## Problem and grounded current behavior

### The gates are slow, and their contract multiplies the cost

- `cmake/VerifyArchitectureBoundaries.cmake` is 6,687 lines of CMake script.
  - It runs as `cmake -P` in CTest row `architecture_boundaries` and target
    `check_boundaries` (`tests/CMakeLists.txt`, rows near lines 210 and 1300).
  - It reads files about 70 times through `file(READ)` and runs about 93 rule
    helper calls (`verify_effect_owner`, `reject_*_surface`).
  - Most of those rules scan every source file again with CMake's regex
    engine.
  - It took 7–8.5 s in early RFC evidence (`docs/verification/RFC-BPR-0002.md`,
    `RFC-BPR-0003.md`). It takes 29.6–31.2 s on the Mac today.
- `cmake/VerifyCoreBoundary.cmake` (206 lines, about 2.3 s) backs
  `core_dependency_boundary`.
- `tests/scripts/architecture_boundary_tests.py` has 165 cases. Each stages
  its own tree and runs the whole CMake checker as a child.
  - It took 19 minutes on Windows and 32 on Ubuntu in the 0.5.0 release runs
    (commit `cce9aa320`).
  - Since that commit it runs four cases at a time: 113 s on the Mac, against
    425 s serial.
  - `tests/scripts/core_boundary_tests.py` is the core gate's contract
    (15 cases).

### CMake's regex engine crashes and cannot be bounded

- Commit `82db87257` found that CMake's regex engine recurses once per
  repetition of a parenthesised group.
  - A block-comment pattern overflowed the native stack during 0.5.5
    qualification: `0xC00000FD` on Windows, SIGSEGV on Ubuntu.
  - That commit replaced one pattern.
- The same kind of pattern is still live. Line 6475 strips string literals
  with `"([^"\\\n]|\\.)*"`. Today's longest matching literal is 388 bytes, so
  one long one-line literal would crash Windows again.

### The comment stripping hides code and shows comments

The gate strips comments in three places (lines 4316–4333, 4659–4661,
6472–6476) and `//` comments only in two (6516, 6669). It cannot tell a
comment from a string literal:

- Six sources leave a `/*` unterminated, so stripping stops there:
  - `agent_launch.cpp`
  - `prompt_editor.cpp`
  - `review_cycle_ignore.cpp`
  - `prompts_page.cpp`
  - `packaged_syntax_classifier.cpp`
  - `gh_avatar_helper.cpp`
- 64 files hold `//` inside a string literal. The line-comment rules never see
  the rest of those lines.

### Rules depend on CMake's own semantics

A straight translation to another regex engine changes results:

- **`^` matches again at every search position.** `string(REGEX MATCHALL
  "(^|[^a-z])fork[(]" …)` finds two matches in `fork(fork(` under CMake 4.4.4.
  Python finds one.
- **`.` and `[^x]` match a newline. `$` matches only at the end of the input.
  `{` is a literal. A backslash inside `[...]` is a literal member.**
- **CMake lists split on `;`.** The final violation count is inflated by
  messages that embed lists (lines 6682–6686 against 1799–1800).
  `VerifyCoreBoundary.cmake:76-104` relies on the split to drop each match's
  trailing `;` before its `$`-anchored extraction.
- **Most rules read raw text on purpose**, comments and string literals
  included. Many exist to match a literal: lines 1041–1045, 1917 and
  6119–6138.

### Alternatives considered

- **vycor-cpp** was evaluated in BPR-1622
  ([report](../verification/BPR-1622-vycor-evaluation.md)).
  - It gives semantic facts, but costs minutes per run (65 s cold for
    `src/core` alone).
  - It has no native Windows build. Upstream still includes POSIX-only headers
    unconditionally, checked 2026-12-06.
  - Its index exits 0 on a partial parse.
  - That evaluation recommended against building a gate on it, and this RFC
    agrees.
- **ast-grep** cannot read `CMakeLists.txt` rules, and it would add a pinned
  binary to every release host.
- **Semgrep** has weak Windows support.
- **A custom clang-tidy check** needs the LLVM development libraries and a
  full parse per translation unit.
- **IWYU and include-graph tools** see only `#include` edges.
- **Chromium's `checkdeps`** is the closest existing tool, but it checks
  includes only.
- None covers owner-allowlisted effects, CMake target text and pinned code
  shapes together, on native Windows, in seconds.

### A naive port is not faster

A rough Python stand-in over the 1,774 `src` files:

| Step | Time |
|---|---|
| Reading every file and stripping comments | 0.34 s |
| About 100 patterns, each run over every file | 47 s |
| The same patterns, run only on files that contain their required literal | 2.5 s |

Speed comes from scoping and prefiltering, not from the language.

### The Python floor is past end of life

- `BPR_PYTHON_MINIMUM_VERSION` is `3.10` (`cmake/BprDependencies.cmake`, set in
  `bcde3b90d` with no recorded reason).
- `scripts/verify_documentation.py:19` and
  `tests/scripts/verify_documentation_tests.py:17` refuse anything older.
- 3.10 reached end of life on 2026-10-01.
- `scripts/betterleaks/check_local.py:21` already imports `tomllib`, which
  needs 3.11.
- The release set is Ubuntu 26.04
  (`docs/development/release-packaging-maintainers.md:76`).

## Proposed behavior and boundaries

### One checker, two gates

- A Python program run by `Python3::Interpreter` replaces both CMake scripts.
  Its entry point is `scripts/verify_architecture_boundaries.py`, with
  `--gate architecture|core`.
- Rows `architecture_boundaries`, `core_dependency_boundary`,
  `architecture_boundary_contract` and `core_boundary_contract` keep their
  names. So does target `check_boundaries`. The release profile
  (`tests/release_test_profiles.json`) uses row names only and does not change.
- The command binding in `scripts/verify_test_network_isolation.py`
  (`required_commands`, near line 2480) names the new command exactly.
- The checker uses only Python's standard library and runs natively on macOS,
  Windows and Linux. It has no shell launcher and no test that skips on any of
  them.

### What the checker guarantees

- **It never crashes on the shape of its input.**
  - The C++ lexer finds terminators by plain search. It holds no regex and no
    recursion.
  - No rule pattern can backtrack without bound. Patterns use possessive or
    atomic constructs (Python 3.11+) or are proven linear by a timing sweep
    over hostile inputs.
- **It reads each file once.** Each rule names its scope (globs rooted at
  `src/`, `cmake/`, `packaging/` or `tests/network_isolation/`, never the
  repository root) and its view of the text:
  - raw
  - whitespace-compacted
  - the legacy stripped views
  - code without comments
  - code without comments or literals

  Build trees and nested worktrees are excluded because no scan starts at the
  root.
- **It checks a rule's required literal before running its pattern.**
- **It runs every rule.** It prints each violation when found, then the count,
  then exits 1 (BPR-2207's behavior). Exit 2 means a usage or internal error.
- **It fails closed.** Each of these is a failure, never a pass:
  - an unreadable file
  - an exception inside a rule
  - an empty scope that must have files
  - fewer rules evaluated than registered
- **Hash rules read raw bytes.** Text views treat CRLF as LF on every platform
  (BPR-0359, BPR-0371).
- **Messages print paths with forward slashes,** relative to the root where
  today's messages are relative.
- **Rules are declared in a table,** written as Python modules. Each kind of
  rule in the current gate maps to one declared form:

  | Rule kind | Declared form |
  |---|---|
  | Effect owner | `EffectOwner` |
  | Forbidden in a region or file | `Forbid` |
  | Required literal or pattern | `Require` |
  | Exact count | `Count` |
  | Existence | `Exists` |
  | Hash pin | `Sha256` |
  | Set equality over a scan | `OnlyFiles` |
  | CMake target, link or branch ownership | `CMakeRequire`, `CMakeForbid` |

  A rule that does not fit any of these is a named Python function registered
  with a rule ID. About one rule in five is expected to be one.
- **Every rule has a stable ID.** Each existing violation message stays
  byte-identical, except under [Declared differences](#declared-differences).

### Faithful port first

The port reproduces today's results before it changes any of them:

- A translator turns CMake-dialect patterns into Python `re`. It is checked
  against test vectors produced by the real `cmake`.
- It emulates `^` matching again at every search position, and CMake's `;`
  list splitting, wherever a rule depends on them.
- The legacy comment-stripping views stay until the fix described in
  [The comment and literal fix](#the-comment-and-literal-fix).

### Proving equality before switching

The new checker replaces the CMake scripts only after three checks agree:

- **Every contract case reports the same violations.** Every case in both
  contracts is run through both checkers. Each case must report the same set
  of violations, not just contain the asserted message.
- **Recent history agrees.** Both checkers, as they stand at the switch, run
  over the scan roots of the 40 most recent commits that changed either gate,
  exported with `git archive`. The two must agree on each commit. Old trees
  break new rules heavily; that is the signal.
- **Every rule is exercised.** Each rule is fired by at least one contract
  case, or sits in an exemption list with a reason.

While the old and new checkers coexist, a rule change lands in both, and the
comparison run fails on any drift. This window is kept to days.

### Declared differences

Only these differences are allowed, each recorded with the check that
recognises it:

- **D1:** the violation count is the true count, not inflated by `;`
  splitting.
- **D2:** a missing required file is recorded as a violation, and the rules
  that depend on it are skipped. Today the script stops at the first missing
  file it reads. New output is a superset of old up to that point.
- **D3:** CRLF is normalized on POSIX as well as Windows.
- **D4** (owner amendment, below): the core gate reports every violation,
  and reads each `target_link_libraries` call whole. Recognised by its
  comparison check: on a case where `VerifyCoreBoundary.cmake` stops at its
  first `message(FATAL_ERROR)`, the new checker's violations are a superset
  whose first member is the old one; where a core link item holds a
  generator expression with `)` inside it, the new checker's list of link
  items for that call is the whole call, and the old one ends at that `)`.

#### Owner amendment D4 (2026-12-06)

The faithful port found two behaviours of `cmake/VerifyCoreBoundary.cmake`
that D1–D3 do not cover. Asked "Do you approve adding D4 to the RFC for those
two core-gate differences instead of reproducing them in the port?", the
owner answered, verbatim: "Yes, add D4". The port does not reproduce them:

- `VerifyCoreBoundary.cmake` uses plain `message(FATAL_ERROR)`, without the
  architecture gate's BPR-2207 override, so it stops at its first violation.
  The new checker reports them all.
- Its link-target pattern `target_link_libraries[ \t]*\([^)]*\)` stops at the
  first `)`, including one inside a generator expression such as
  `$<$<BOOL:ON>:fmt>`, so the items after it are never checked. The new
  checker reads each call to its own closing parenthesis.

This is an amendment, not an observation: the observations above are
unchanged.

### The comment and literal fix

After the switch, as its own change:

- The three comment-stripping rules and the line-comment rules move to the
  lexer's true views.
- The change records exactly what it changes on the current tree and in the
  contract, triages anything it uncovers, and adds contract cases for:
  - a `/*` inside a string
  - an unterminated comment
  - `//` inside a string
  - raw strings
  - digit separators

Raw-text rules stay raw. Moving any other family of rules to code-only views
is a later change for that family.

### The contract runs inside the checker's process

- `run_check` in both contracts builds an in-memory tree and calls the
  checker directly. It returns the same `returncode`, `stdout` and `stderr`
  shape, so existing assertions stand.
- About five cases still start the command on a staged disk tree: exit codes,
  hash bytes, CRLF and a missing root.
- The thread pool added by `cce9aa320` and the row's `PROCESSORS 4` are
  removed.
- A negative control stays: with the checker replaced by one that always
  passes, the contract fails.

### Python 3.13 is the floor

Owner, 2026-12-06: "3.13 seems like a reasonable stable target".

- `BPR_PYTHON_MINIMUM_VERSION` becomes `3.13`.
- Each refusal check (`MINIMUM_PYTHON` in the documentation gate and its
  tests) moves to `(3, 13)`.
- So do any new entry points, so an older interpreter is refused by name, not
  partway through.
- Every live "3.10" requirement in the development docs and `AGENTS.md`
  becomes 3.13. Contributors on Debian 12 (3.11) or Ubuntu 24.04 (3.12) are
  told how to install a newer Python.
- The Windows release host and the WSL2 guest have their interpreter versions
  confirmed and recorded before the floor moves. Neither was visible from the
  drafting session.

### Reuse: `cpp-architecture-rules` in AgentSkills

The checker is built in two parts from the start:

- **A generic engine** with no BPR names. It holds the tree walker, C++ lexer
  and views, prefilter, rule kinds, engine, reporting, CMake text helpers and
  test harness (in-memory tree, `run_check`, rule coverage).
- **BPR's rules,** including its special cases and the CMake-dialect
  translator.

A test fails if the engine names anything from BPR.

**Where each part lives.**

- **The engine lives in AgentSkills from its first card,** as
  `AgentSkills/skills/cpp-architecture-rules`.
- **BPR's rules live in BPR,** under `scripts/architecture_boundaries/`.

**How BPR consumes the engine (owner, 2026-12-06).** Answering whether to vendor
a copy or use a MASK link: "It should be a mask link if it lives in
AgentSkills. It can be a devlink while we build."

- **While building:** BPR consumes the engine through a scoped MASK
  `source dev-link` to the AgentSkills working tree, so engine changes reach
  BPR's gate without a publish.
- **Before the RFC closes:** the dev-link is replaced by an ordinary pinned
  install recorded in `.mask.lock.json`, like the other AgentSkills packages.
- **At run time:** `scripts/verify_architecture_boundaries.py` imports the
  engine from `.agents/skills/cpp-architecture-rules/scripts`. It uses the same
  path-insertion pattern `scripts/verify_documentation.py` uses for
  `implement-rfc`.
- **When the engine is missing:** if the skill is not deployed, or its version
  does not match the lock, the gate exits 2. It names the skill and says to run
  `mask repair`. It never passes and never reports violations in that case.

**What this changes elsewhere.**

- **Release hosts need MASK.** Every host that runs `architecture_boundaries`
  needs a MASK deployment of this skill: the Mac, the Windows release host, and
  the Ubuntu 26.04 host and WSL2 guest. Before the CTest rows switch, record
  that each host can install and run the pinned skill. Release documentation
  names MASK as a prerequisite where it lists Python today
  (`docs/development/release-packaging-maintainers.md:47,50`).
- **Plain exports don't carry the engine.** A `git archive` export carries no
  MASK deployment, because MASK skills are gitignored links (`.gitignore`). So
  an export cannot run the gate on its own.
  `scripts/freeze_attended_build.py` exports and builds but runs no CTest, so
  it is unaffected.

**What the skill follows from `clang-split-refactor`:**

- folder layout: `SKILL.md`, `scripts/<package>/` run with `python3 -m`,
  `references/`, `agents/`, `tests/` with a bundled corpus
- a per-skill MIT `LICENSE`
- registration in `mask-source.json`
- the AgentSkills test runner and package privacy check
- per-project facts kept in the consumer's `.mask/skill-config/`

**Where it departs from `clang-split-refactor`:**

- No engine test may skip on any platform. `clang-split-refactor`'s corpus
  tests skip without libclang.
- It has no shell-only launcher.
- It refuses Python older than 3.13.

**What the skill teaches** about writing and changing rules:

- the rule kinds
- choosing a view
- writing the hostile fixture first
- running rule coverage
- porting from a grep or CMake gate

**AgentSkills' own process.** Engine work follows AgentSkills' own RFC and board
conventions. BPR's cards that need an engine change name the AgentSkills card
they wait on. Rule churn stays on the BPR side, so the window in which both
checkers must be kept in step is not lengthened by engine work.

### Removed

Both `.cmake` gate scripts are deleted once switched. So are the legacy views
nothing uses after [The comment and literal fix](#the-comment-and-literal-fix),
and the CMake-dialect translator once no rule needs it.

The live documentation that names the scripts is updated:

- `docs/development/build-and-test.md`
- `docs/architecture/system-architecture.md`
- `ai-agent-boundary.md`
- `github-host-implementation.md`
- `security-threat-model.md`
- `src/adapters/qt/AGENTS.md`
- `.gitattributes`
- three source comments

Historical evidence stays as it is. `tests/AGENTS.md` gains a rule: a new
boundary rule needs a rule ID, a contract case that fires it, and no pattern
whose time is unbounded.

### Decided by the owner

The owner answered every question on 2026-12-06, so none is open.

- **How BPR consumes the engine:** a MASK link, a dev-link while building
  (quoted in [Reuse: `cpp-architecture-rules` in AgentSkills](#reuse-cpp-architecture-rules-in-agentskills)).
- **The other six:** "Accept all six" accepted each recommendation below.
  1. **Faithful port first,** then the comment and literal fix as a separate,
     listed change ([Faithful port first](#faithful-port-first)).
  2. **D2:** a missing required file is recorded and the gate carries on
     ([Declared differences](#declared-differences)).
  3. **Raw-text rules stay raw,** so a `QProcess` in a comment still fails the
     gate ([The comment and literal fix](#the-comment-and-literal-fix)).
  4. **The CMake scripts are deleted at the switch.** Git history is the
     reference afterwards ([Removed](#removed)).
  5. **The gate has no cache.** A cold run of 1–3 s is acceptable. If a later
     change needs it under a second, a worker pool comes before a
     content-addressed cache
     ([What the checker guarantees](#what-the-checker-guarantees)).
  6. **Rule data is written as Python modules,** not TOML. Table rows and
     procedural rules sit side by side, with no new parser.

## Acceptance criteria

- **AC01:** On a clean checkout, `architecture_boundaries` and
  `core_dependency_boundary` pass using the Python checker. No
  `cmake -P` boundary script remains in `tests/CMakeLists.txt` or in the
  `required_commands` binding, and `test_network_isolation_manifest` passes.
- **AC02:** The equality record shows identical violation sets from both
  checkers for every case of both contracts and for each of the 40 history
  commits. The only exceptions are D1–D4, each named with its recognising
  check. The same comparison with the prefilter off is also identical.
- **AC03:** The rule-coverage check lists every registered rule as fired by a
  contract case or exempted with a reason. Adding a rule without either fails
  `architecture_boundary_contract`.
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
- **AC06:** After [The comment and literal fix](#the-comment-and-literal-fix),
  its recorded difference on the current tree is resolved. Contract cases for a
  `/*` inside a string, an unterminated comment, `//` inside a string, raw
  strings and digit separators pass, and fail against the legacy views.
- **AC07:** Recorded observations, not budgets, are kept for:
  - the gate's cold run time on the Mac, the Windows host and the Ubuntu 26.04
    host
  - each contract's serial time on the same three hosts

  `architecture_boundary_contract` declares no `PROCESSORS` above 1.
- **AC08:** `MINIMUM_PYTHON` and `BPR_PYTHON_MINIMUM_VERSION` say 3.13.
  - A 3.12 interpreter is refused with the required version, the version found
    and its path, and exit 2, by the documentation gate and by the checker.
  - The Windows and WSL2 interpreter versions are recorded.
  - No live document states a 3.10 requirement.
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
