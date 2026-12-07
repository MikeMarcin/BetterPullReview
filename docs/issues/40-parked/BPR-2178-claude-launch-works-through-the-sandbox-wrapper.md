---
schema: "implement-rfc.card.v1"
id: "BPR-2178"
title: "Claude runs and Check work through the sandbox wrapper"
status: "Parked"
rfcs: ["RFC-BPR-0104"]
depends_on: []
parked_on: "human-review"
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2178--BPR-2178--ee5048d7ae4a.json", "origin": "owner's sandbox-wrapper harness audit, 2026-11-13 (claude-stream-json catalog v2, Claude Code 2.1.314); owner: \"Yes, file it\" (2026-11-14)"}
---

# BPR-2178: Claude runs and Check work through the sandbox wrapper

The owner ran a harness audit of a corporate wrapper ("sandbox-wrapper", Claude only) on 2026-11-13. Two findings break this app through it today; one changes how its sign-in failure must be reported.

## Findings that need work

1. **`-p` must come first** (probe `t-p-late`). The wrapper needs `-p` as the first argument after any fixed leading arguments; any other order fails with a 401 that looks like an expired token. `build_agent_launch` (`src/application/src/agent_launch.cpp`, Claude case) puts `-p` after the grant options, the restrictions and `--append-system-prompt`, so every Claude run through the wrapper fails and looks like a sign-out.
   Fix: `-p --input-format stream-json --output-format stream-json --verbose` first (after the profile's fixed arguments), then everything else, for every Claude launch (chat, resumed, writing-only, read-only, model catalog). Keep each multi-value option (`--add-dir`, `--allowedTools`, `--disallowedTools`) followed by another option (`t-variadic-swallow`); the prompt stays on stdin (`t-stdin-stream-json` works).
2. **`--version` and `--help` fail** (the harness always runs `-p`: "Input must be provided either through stdin or as a prompt argument when using --print"). Check's version probe (`build_agent_status_launches`) and effort detection (`build_agent_help_launch`) fail through it.
   Fix: when either fails that way, fall back to one tiny `-p` stream-json call and read the version and model from its `init` event; if that fails too, show the version as unknown, not Check as failed.
3. **Sign-in failure reads as a sign-in problem.** A 401 / `authentication_failed` (stream JSON or plain text with "Session exited with code 1") is reported as the agent's sign-in failing, and the run stops at the first `authentication_failed` retry instead of waiting minutes (follow-up from the 2026-11-11 wrapper results).

## Confirmed, no change

Inline `--append-system-prompt` applied and cached across changing questions (~$0.0035 per warm call vs $0.0047 pasted); `--append-system-prompt-file` dropped; `--setting-sources user`, empty `--strict-mcp-config`, `--add-dir`, `--model` kept; `Edit(...)` rules allow a scoped write (`Write(...)` alone is ignored: keep emitting both).

## To check before acting

`t-env`: the caller's environment may not reach the agent, but the probe relied on the agent's shell tool, which may have been refused. Recheck without a shell tool before moving the auto-memory hardening or `AllowedEnvironment` to flags.

## Outcome

- A Qt-free test fixes the argument order: `-p` first for every Claude launch kind, each multi-value option followed by another option.
- A stub wrapper that refuses any order but `-p` first, and fails `--version`/`--help` as the real one does, passes a chat run, a resumed run and Check (version from `init` or unknown).
- A stub 401 reports a sign-in failure within one retry.
- The owner reruns the harness audit (or Test E) through the wrapper and a run answers.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. agent_launch.cpp:3704-3732 still places `-p` after the grant, the restrictions and `--append-system-prompt`.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Second audit, 2026-11-19

The owner audited the launcher again with Claude Code 2.1.322. This time
`-p` worked in any position, so the first finding no longer breaks a run
through it. Moving `-p` first is still the shape the audit suggests, but it
would need RFC-BPR-0104 AC11 amended, because AC11 puts the multi-value
options before `-p`. [[BPR-2304]] checked the rest of the launch against the
audit and added core checks for it. The `--version`/`--help` fallback and
the sign-in report remain open here.

## AC11 amended, `-p` first, 2026-11-19

The owner amended RFC-BPR-0104 AC11 ("Amend AC11"): each option that takes
several values is followed by another option, wherever it stands.
[[BPR-2306]] put `-p` first in every Claude launch, right after an added
agent's fixed arguments, and relaxed the core check to match. The first
finding above is done. The `--version`/`--help` fallback, the stub wrapper
course and the owner's rerun remain open here.

## Validity check, 2026-11-29 (main `896b945cf`)

- Finding 1 (`-p` first) is done: [[BPR-2306]] gives `-p` first in
  `build_agent_launch`, `build_round_launch` and `build_claude_stream_probe`,
  right after an added agent's fixed arguments.
- Finding 2 is still open. A Claude Code row's Check runs `auth status
  --json`, then `--version`; a `--version` refused as a `-p` run leaves the
  version empty (Check passes, "Signed in."), and no `init` fallback exists.
  An added Claude agent whose check command is `--version` fails Check at
  that command and never reaches its stream-JSON probe. `--help` failing
  leaves the effort list empty; it does not fail Check.
- Finding 3 is mostly done by [[BPR-2142]]: the first `authentication_failed`
  or 401 `api_retry` ends a run as `not_signed_in`, as does a 401 or
  "Not logged in" result, or a plain-text 401 on standard output. Still open:
  a 401 said only on standard error with a nonzero exit ends as
  `nonzero_exit`, and an added Claude agent's Check probe that ends
  `not_signed_in` is reported as "didn't start".

## Delivered, 2026-11-29 (`7b9adf78a`)

- `refused_as_print_run` tells a check run Claude refused as a `-p` run with
  no prompt ("Input must be provided either through stdin or as a prompt
  argument when using --print", nonzero exit) from any other failure.
- The Claude Code row's Check: when `--version` is refused that way, the
  short tool-free stream JSON turn an added Claude agent's check asks
  (`build_claude_stream_probe`) stands in, and the version is the
  `claude_code_version` its init frame named (`claude_init_version`); when
  that turn fails too, Check passes with no version ("Signed in."). When
  `auth status` is refused that way as well, the turn decides: answered is
  signed in, a failed sign-in is `not_signed_in`.
- An added Claude agent whose check command is refused that way goes on to
  its test turn, which names the version.
- `--help` refused that way still lists no effort and never fails Check; no
  extra call is made for it (`init` names no effort levels).
- A Check test turn that fails its sign-in fails Check as `not_signed_in`
  ("… isn't signed in. Sign in from a terminal, then check again."), not
  "didn't start".
- A Claude run that exits nonzero having named a 401 only on standard error
  ("API Error: 401 … Session exited with code 1") ends `not_signed_in`.
- No new user-visible words; the existing sign-in and version strings are
  reused. `t-env`: nothing was moved to flags, so the recheck the card asks
  for before that is still not needed.

## Evidence (`7b9adf78a`, dev Debug tree, macOS)

- **Argument order (Qt-free).** `application_agent_launch_policy`:
  `test_every_claude_launch_kind_gives_p_first` (Agent tab in the reviewer's
  and the pull request's checkout, granted, writing-only, read-only, the
  tool-free discussion, each resumed where it resumes, and Check's turn
  after a launcher's fixed argument): `-p` first and each several-valued
  option followed by another option. `test_a_version_refused_as_a_print_run_comes_from_init`
  covers the two decoders and the plain-text 401.
- **Stub launcher.** `tests/fixtures/agent/sandbox_wrapper_stub_main.cpp`
  (no product code, no model, no network) refuses any order but `-p` first
  with a 401 on standard error and fails `--version`/`--help` with Claude's
  no-input words. `qt_sandbox_wrapper`, through the real process launcher:
  a chat run and its resumed run answer (`--resume` kept, `-p` first); `-p`
  moved last (the order before [[BPR-2306]]) ends `not_signed_in`; Check of
  the Claude Code row passes with version `2.1.314` from `init` (auth status
  answering, and refused too) and with the version unknown when the turn
  writes nothing; an added Claude agent with `--version` as its check passes
  on its test turn with `2.1.314`.
- **401 within one retry.** `qt_sandbox_wrapper`: the signed-out stub writes
  init and its first `authentication_failed` retry and waits 45 s before the
  second; the run ends `not_signed_in` with the sign-in words in under 20 s
  (the whole course took about 3 s), and an added agent's Check fails
  `not_signed_in`.
- **Red controls.** With `agent_protocol_loop.cpp` and `agent_setup_host.cpp`
  at `7cd4ee559`, `qt_sandbox_wrapper` fails "the launcher's 401 for -p
  late, said only on standard error, is a failed sign-in"; with only the
  loop restored it fails "auth status answers, --version refused: the
  version is 2.1.314, got " (empty).
- Also passing: `core_claude_launch_arguments`, `application_agent_launch`,
  `application_agent_protocol_loop`, `application_agent_setup_host`,
  `application_agent_program_resolution`, `application_claude_process_wrapper`,
  `qt_agent_launch_panel`, `qt_agent_setup_view`, `qt_agent_launch_canary`,
  `qt_claude_process_wrapper`, `qt_custom_agent_check`. clang-format 22
  leaves the changed files unchanged; clang-tidy 22 on the changed
  translation units passes. `verify_documentation.py` passes.
- Not resealed: the composition contract's digest covers `src/app/` only and
  no case inventory's source changed.

## Pending

- **Owner rerun.** The owner reruns the harness audit (or Test E) through
  the real sandbox launcher on a build holding `7b9adf78a`: a chat answers,
  and Check passes with a version (or none) instead of failing. Only the real
  launcher and the owner's account can answer this.

## Parked on human-review (2026-12-07)

Delivered at `7b9adf78a` with its evidence above. Only the owner's rerun
through the real sandbox launcher remains, and only the owner's launcher
and account can answer it. One question:

> On a build holding `7b9adf78a`, through the real sandbox launcher, does a
> Claude chat answer and does Check pass (with a version or none) instead of
> failing? Accept or Reject.
