---
schema: "implement-rfc.card.v1"
id: "BPR-2467"
title: "A Claude run given a folder starts in that folder under a launcher wrapper: the spaced --add-dir PATH form moves the working folder, so every scratch or skills run is refused as working_directory_mismatch"
status: "Parked"
rfcs: ["RFC-BPR-0104"]
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2467--BPR-2467--3ab17099ea0f.json","kind":"defect","found_by":"owner, 2026-12-02, on macOS with 0.5.5 build 120: every Review this pull request run on a cloned checkout stopped after about a second with the working-folder error; runs on a file-snapshot workspace kept working","related_cards":["BPR-2007","BPR-2306","BPR-2440","BPR-2441","BPR-2463"],"related_rfcs":["RFC-BPR-0104"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "1cf183099e0ca7d7b895528a5fe8e6c2f80aee3a", "evidence": {"kind": "observation", "detail": "qt_agent_steering_fixture. Through the real agent_process_launcher, a Claude Agent tab launch built by build_agent_launch with staged skills and the scratch grant, run against the fixture agent in its new wrapper mode (BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER=1: init cwd is the first separate --add-dir PATH followed by an option), reported the workspace as cwd, loaded /bpr-skills:fixture-voice and answered; with the scratch grant alone it answered too. The same launches with their folders split back into spaced pairs ended in working_directory_mismatch, cwd the staged skills folder and the scratch folder respectively."}}, {"criterion": "AC2", "outcome": "pass", "revision": "1cf183099e0ca7d7b895528a5fe8e6c2f80aee3a", "evidence": {"kind": "observation", "detail": "application_agent_launch + application_agent_invocation_host + qt_agent_steering_fixture. The scratch grant writes one --add-dir=FOLDER; the skill stage writes --add-dir={bpr-skill-stage} and --plugin-dir={bpr-skill-stage} right after -p, before the grant's --add-dir=FOLDER and rules, and the launch passes core::inspect_claude_arguments. No built launch holds a bare --add-dir or --plugin-dir; the launcher substitutes the staged path where the placeholder ends an argument (the fixture loaded the staged plugin from it). Codex launches unchanged."}}, {"criterion": "AC3", "outcome": "pass", "revision": "1cf183099e0ca7d7b895528a5fe8e6c2f80aee3a", "evidence": {"kind": "observation", "detail": "application_agent_launch: a reported folder equal to the scratch folder (trailing slash normalized) gets 'The agent started in the folder BetterPullReview gave it for scratch files, not in this pull request's workspace. Its launcher treats that folder as where to start.'; the staged skills folder gets the same sentence naming this request's skills; any other folder keeps today's wording with its path. qt_agent_steering_fixture: the spaced scratch run's RefusalReason is exactly the scratch wording. qt_markdown_body (1.0/1.25/2.0): a ~~~~text wrap fence (the failed turn's It wrote: box) starts wrapped with no horizontal scroll range, and Wrap still turns it off, kept as the answer grows."}}, {"criterion": "AC4", "outcome": "pass", "revision": "1cf183099e0ca7d7b895528a5fe8e6c2f80aee3a", "evidence": {"kind": "observation", "detail": "dev preset: core_claude_launch_arguments (= spelling accepted for the staged folder; a second plugin folder refused in either spelling), core_agent_grant, application_agent_launch, application_agent_launch_policy, application_agent_invocation_host, application_claude_process_wrapper, application_agent_program_resolution, qt_agent_launch_panel, qt_agent_steering_fixture, qt_sandbox_wrapper, qt_claude_process_wrapper, qt_agent_setup_view, fixture_agent_answers (both --plugin-dir spellings; wrapper mode moves only on a spaced pair followed by an option), qt_markdown_body x3, qt_drawer_surfaces_fit x3: 19/19 passed. architecture_boundaries passed. core-only preset built and passed 413/413. verify_documentation.py: DOCUMENTATION_OK. clang-format 22.1.8 clean on touched files."}}, {"criterion": "Owner step", "outcome": "pending", "revision": "1cf183099e0ca7d7b895528a5fe8e6c2f80aee3a", "evidence": {"kind": "observation", "detail": "Human live check, not run by the agent (no real Claude run): with the Claude entry that failed (launcher wrapper, scratch grant on, a review skill set for the repository), Review this pull request on a cloned-checkout workspace answers, and on a file-snapshot workspace answers too. Needs a tests-off build of this candidate (freeze --live) and the owner's own agent."}}]
parked_on: "human-review"
---

# BPR-2467: A Claude run given a folder starts in that folder under a launcher wrapper

A Claude agent entry whose Program is a wrapper that runs Claude Code for
the reviewer (a sandbox or managed-environment launcher) fails every run
that BetterPullReview gives a folder to. The run ends after about a second:

```text
The agent started in "<cache>/betterpullreview-agent-scratch-v1/<profile>/<session>"
instead of this pull request's workspace, so it could not read the pull
request's code. Configure its launcher to use the working directory
BetterPullReview sets.
```

BetterPullReview did set the working directory. The launch's own argument
form moved it.

## Observed

The owner, 2026-12-02, macOS, 0.5.5 build 120. Diagnostics for one session:
three `agent.run.failed` lines, each
`protocol=claude_stream_json outcome=protocol_failure failure=working_directory_mismatch stdout_bytes=4619`,
each after a `workspace_materialize` with `clone=1`. The same build, the
same agent entry, an hour earlier: four `agent.run.succeeded` on a
`source=pull_request_files` (`clone=0`) workspace. The entry has the scratch
grant on (`agent_entry_grants.scratch_starts=1`).

The process's working directory was right: the host sets
`launch->WorkingDirectory = workspace->Path`
(`src/application/src/agent_invocation_host.cpp`, around line 1477) and the
launcher passes it to `QProcess::setWorkingDirectory`
(`src/adapters/agent/src/agent_process_launcher.cpp`, around line 585).
Claude's `system`/`init` frame reported the scratch folder as `cwd`.

### What moves it

The owner ran the wrapper by hand from a plain terminal, started in the
pull request's cloned checkout, and read the `cwd` in the `init` frame.
Haiku, one short prompt per case:

| Case | Arguments after `-p` (prompt on stdin) | Reported `cwd` |
|---|---|---|
| No folder | none | the checkout |
| Folder last, text prompt | `--output-format stream-json --verbose --model … --add-dir A` | the checkout |
| Folder last, JSON prompt | `--input-format stream-json … --model … --add-dir A` | the checkout |
| Folder first, JSON prompt | `--add-dir A --input-format stream-json …` | **A** |
| Folder before `-p` | `--add-dir A -p --input-format stream-json …` | **A** |
| `=` form first, JSON prompt | `--add-dir=A --input-format stream-json …` | the checkout |
| Scratch grant (BPR's) | `--add-dir A --allowedTools … --disallowedTools …` | **A** |
| + `--setting-sources user` | as above | **A** |
| Skills + scratch (BPR's) | `--add-dir S --plugin-dir S --add-dir A --allowedTools …` | **S** |
| Skills only | `--add-dir S --plugin-dir S` | **S** |

The spaced `--add-dir PATH`, followed by any other option, starts Claude in
the first such PATH. `--add-dir=PATH` in the same place does not, and
neither does a spaced one that comes last. The allow and deny rules and
`--setting-sources` make no difference. Claude Code run directly was not
measured (the owner's machine has no unwrapped `claude`); a wrapper that
reads the command line for folders to expose and reorders them is the
likely mechanism.

### Why a cloned checkout and not a snapshot

Not established. Either case can carry the scratch grant and staged skills,
and the failing runs had both. Why the snapshot runs passed was not traced;
the fix does not depend on it, and the implementer should confirm it from
the launch arguments of a snapshot run. Before [[BPR-2440]] (0.5.4) the same runs passed: Claude ran in the
scratch folder and read the pull request through absolute paths in the
brief, or not at all, and nothing checked.

## Cause

BetterPullReview writes every folder it gives Claude as two arguments:

- The scratch grant, `append_claude_grant`
  (`src/application/src/agent_launch.cpp`, around line 3741):
  `aArguments.emplace_back("--add-dir"); aArguments.push_back(aGrant.ScratchFolder);`
- The staged skills, `claude_skill_stage_arguments`
  (`src/application/include/bpr/application/agent_launch.hpp`, around
  line 693): `{ "--add-dir", placeholder, "--plugin-dir", placeholder }`,
  inserted right after `-p` (`agent_launch.cpp`, around line 4043).

[[BPR-2306]] put `-p` first and every variadic option before another option
so no option takes the prompt. That order is exactly the one that moves the
working folder.

## Change

### 1. One argument per folder

- Write each folder Claude is given as `--add-dir=PATH` and
  `--plugin-dir=PATH`. A small helper (`claude_folder_option(option, path)`)
  keeps the scratch grant and the skill stage on one spelling.
- `claude_skill_stage_arguments` becomes
  `{ "--add-dir={bpr-skill-stage}", "--plugin-dir={bpr-skill-stage}" }`.
  The launcher's placeholder substitution
  (`agent_process_launcher.cpp`, around line 517, today an exact-match
  `std::ranges::replace`) replaces the placeholder where it ends an
  argument, not only where it is the whole argument.
- Keep the order [[BPR-2306]] set: `-p` first, then the folders, then the
  other options.
- The core inspection (`plugins_as_expected` and `values_of`,
  `src/core/src/agent_run_policy.cpp`) already reads the `=` spelling. Its
  tests gain the `=` spelling for the staged folder.
- Codex launches are untouched.

### 2. Say what moved it

- The `working_directory_mismatch` reason
  (`agent_working_directory_mismatch_reason`, `agent_launch.cpp` around
  line 5231) tells the reviewer what to change. When the reported folder is
  one this launch gave the agent (the scratch folder or the staged skills
  folder), say so: "The agent started in the folder BetterPullReview gave
  it for scratch files, not in this pull request's workspace. Its launcher
  treats that folder as where to start." When it is neither, keep today's
  wording.
- The details box keeps the line it ended at, but wraps it (today it is
  cut off at the card's edge, so the `cwd` that explains the failure is not
  visible).

### 3. Tests

- Application: a Claude launch with a scratch grant holds one
  `--add-dir=<scratch>` argument and no bare `--add-dir`.
- Application: a Claude launch that stages skills holds
  `--add-dir=<stage>` and `--plugin-dir=<stage>` after `-p`; the launcher
  substitutes the staged path into both.
- Core: the claude-argument inspection accepts the `=` spelling for the
  staged folder and still refuses a second plugin folder in either
  spelling.
- Fixture agent (`tests/support/fixture_agent_main.cpp`,
  `load_staged_skills`): reads `--plugin-dir=PATH` as well as
  `--plugin-dir PATH`; `tests/scripts/fixture_agent_tests.py` covers both.
- Fixture agent gains an opt-in mode that, like the wrapper, reports the
  first spaced `--add-dir` value as its `init` `cwd`. A course with that mode,
  the scratch grant and staged skills reaches its answer. The same course
  with the spaced form ends in `working_directory_mismatch`, so the
  regression is caught without the wrapper.
- Mismatch wording: a reported folder equal to the scratch folder gets the
  scratch wording; any other folder gets today's.

## Acceptance

- AC1. A Claude review run with the scratch grant on and review skills
  staged, through a launcher that moves the working folder to a spaced
  `--add-dir`, starts in the pull request's workspace and answers.
- AC2. No Claude launch BetterPullReview builds holds a bare `--add-dir` or
  `--plugin-dir` followed by a separate path.
- AC3. A run that still starts elsewhere says which folder and, when it is
  one BetterPullReview made, that the launcher started there; the line it
  ended at is readable in full.
- AC4. The tests above, `core-only`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner step

With the Claude entry that failed, scratch grant on and a review skill set
for the repository: open a pull request whose workspace is a clone and run
Review this pull request. It answers. Open a second pull request on a
snapshot workspace: it answers too.

## Out of scope

- Changing the launcher wrapper itself.
- Codex `--cd` handling (it already passes one `--cd PATH` pair the
  wrapper was not shown to move).
- The scratch folder's location or the grant's rules.

## Implementation (2026-12-02)

- `application::claude_folder_option` writes `OPTION=PATH`; the scratch
  grant uses it and `claude_skill_stage_arguments` is
  `{ "--add-dir={bpr-skill-stage}", "--plugin-dir={bpr-skill-stage}" }`.
  The agent adapter substitutes the staged path where the placeholder ends
  an argument and records it as `agent_launch_request::SkillStageFolder`.
- `agent_working_directory_mismatch_reason` takes the launch's scratch and
  staged folders; the protocol loop passes both.
- The failed turn's "It wrote:" box is the details box: its fence is now
  `~~~~text wrap`, and a framed code box whose info string says `wrap` after
  its language starts wrapped (Wrap still turns it).
- Fixture agent: `--plugin-dir=PATH` is read, and
  `BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER=1` reports the first spaced
  `--add-dir PATH` followed by an option as the init `cwd`.
- Not established: why the snapshot runs passed. The host grants the
  scratch folder and stages skills the same way for both workspace kinds
  (`agent_invocation_host.cpp`); no snapshot run's launch arguments were
  captured, since that needs the owner's wrapper. The fix does not depend
  on it, and the owner step covers both kinds.

## Parked on human-review (2026-12-07)

Already Parked on human-review. The run goes through the owner's own Claude
launcher, which only the owner has. One question:

> With the Claude entry that failed, the scratch grant on and a review skill
> set for the repository, on a current release build: does Review this pull
> request answer on a pull request whose workspace is a clone, and again on
> one whose workspace is a snapshot? Accept or Reject.
