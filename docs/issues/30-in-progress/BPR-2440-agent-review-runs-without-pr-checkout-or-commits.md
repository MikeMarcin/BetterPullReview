---
schema: "implement-rfc.card.v1"
id: "BPR-2440"
title: "Investigate and fix Agent tab PR review running where neither base nor head commit is available"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","origin":"owner report, 2026-11-30","reservation":"docs/issues/_reservations/BPR-2440--BPR-2440--a041b14e48d9.json","related_cards":["BPR-2178","BPR-2305","BPR-2307","BPR-2320","BPR-2348","BPR-2364"],"related_rfcs":["RFC-BPR-0092","RFC-BPR-0096","RFC-BPR-0104"]}
acceptance: []
---

# BPR-2440: Investigate and fix Agent tab PR review running where neither base nor head commit is available

## Report

Owner report, 2026-11-30:

> I ran a review this pull request prompt from the agents tab which appeared to be set up and then the report said:
>
> > This report has no verdict because the PR's code was not available to read. Neither the base (efe6d14) nor the head (c93aa52) exists in `{repo path redacted}` or its worktrees, and the scratch folder is not a checkout.

Owner follow-up, 2026-11-30:

> It was a custom sandbox launcher.
> But it ended up running claude in that sandbox

## Initial Codebase Analysis

BetterPullReview's Git workspace layer guarantees that a disposable agent workspace (`bpr-agent-...`) holds the PR head and has no worktrees before any agent starts:

- `materialize_agent_workspace` (`src/adapters/git/src/installed_git_process.cpp:6113-6125, 6187-6195`) writes `head` to `.git/HEAD`, verifies `git rev-parse --verify HEAD^{commit}` equals `head`, and refuses any `.git/worktrees`.
- `inspect_agent_workspace_locked` (`src/adapters/git/src/installed_git_process.cpp:6645-6798`) verifies `head^{commit}`, `head^{tree}`, `HEAD^{commit}`, and `HEAD^{tree}` (plus `RequiredBase` when set) before launching on a retained workspace.
- Desktop Agent tab chat sends pass `aExistingCheckoutChosen = false` (`src/app/src/github_application/window_construction.cpp:1274`) and desktop profiles clear `ExistingCheckout` (`src/app/src/profile_desktop.cpp:1803`).

Therefore, the agent could not have observed a `bpr-agent-...` checkout as `{repo path redacted}`. The report points to the agent executing in (or being confined/redirected to) a different repository directory `{repo path redacted}` that has worktrees and lacks both PR commits, while only knowing the `scratch_folder` path from the prompt.

Contributing gaps identified in the current launch and setup paths:

1. **Working directory is passed only via child process CWD and never named or enforced for the harness.**
   - `agent_invocation_host::implementation::run` (`src/application/src/agent_invocation_host.cpp:1476`) sets `launch->WorkingDirectory = workspace->Path`, and `agent_process_launcher` (`src/adapters/agent/src/agent_process_launcher.cpp:509-510`) passes it only through `QProcess::setWorkingDirectory` (inherited across `unix_agent_supervisor.cpp` into `execv`).
   - `encode_brief_into` (`src/application/src/agent_launch.cpp:3033-3047`) sends `brief.workspace` kind and `brief.diff` (`git diff <base>...<head>`), never the workspace path. Unless builds are allowed (`agent_launch.cpp:3948-3950`), `scratch_folder` (`agent_launch.cpp:3945-3947`) is the only absolute path in the payload.
   - Neither `codex exec` (`-C`/`--cd`), `codex app-server` (`thread/start` and `thread/resume` `cwd`, `agent_launch.cpp:3660-3668, 4223`), nor Claude (`--add-dir`, `agent_launch.cpp:3584-3616`, which adds only `ScratchFolder`) passes the workspace directory explicitly.
   - If a wrapper/sandbox launcher (such as a corporate sandbox launcher), shell shim, container mount, or session resume changes/ignores process CWD or restricts access to BetterPullReview's `Application Support` workspace directory, the agent lands in another checkout (e.g., `{repo path redacted}`) with no knowledge of `bpr-agent-...`.
2. **Setup Check passes without verifying the agent actually runs in BetterPullReview's working directory.**
   - `probe_workspace` (`src/application/src/agent_invocation_host.cpp:2569-2678`) only verifies BetterPullReview's own Git process can materialize `bpr-agent-...`.
   - `build_claude_stream_probe` and `build_codex_instructions_probe` (`src/application/src/agent_launch.cpp:4904-4953`) run tool-free (`WritingOnly = true`) in a temporary `bpr-writing-*` directory and check only protocol/canary text, never the agent's observed working directory or ability to read a workspace under `WorkspaceParent`.
3. **Runtime launch does not validate the agent's reported `cwd`.**
   - `record_runtime_report` (`src/application/src/agent_launch.cpp:2378-2386`) parses `session_id`, `model`, and `claude_code_version` from Claude's `system/init` frame, ignoring `cwd`. A turn that starts in the wrong directory runs to completion and returns a "no verdict" report as a successful review.
4. **Separate workspace edge case to verify during investigation.**
   - On sparse reviews borrowing a linked clone, `acquire_workspace_delta` (`src/application/src/epoch_host_materialization.cpp:781`) fetches only `HeadOid` (not `BaseOid`), and `borrowed && present(headText)` (`src/adapters/git/src/installed_git_process.cpp:5890-5894`) does not check `present(baseText)`. While this alone would only lose `base` (not `head`), check whether any workspace or retained-workspace path can also fail to provide both commits.

## Investigation Scope

1. Determine the exact custom sandbox launcher behavior with Claude (`claude_stream_json`) from logs/reproduction:
   - What launcher arguments were configured on the custom Claude agent entry.
   - What `WorkingDirectory` BetterPullReview materialized and passed to the child process (`bpr-agent-...`), versus what `cwd` Claude reported in its `system/init` frame inside the sandbox launcher.
   - Whether the sandbox launcher resets/overrides process CWD to its own configured/default repository (`{repo path redacted}`) when launched from `~/Library/Application Support/BetterPullReview/...`, whether its sandbox blocks reading BetterPullReview's `Application Support` workspace path (note: check whether Claude could read the scratch folder or only saw its path in the prompt), and whether a launcher flag, workspace placement, or `--add-dir` / CWD handling lets Claude in that sandbox read the PR checkout.
2. Audit all Agent tab and setup check launch paths (`claude_stream_json`, `codex_jsonl_exec`, `codex_app_server`, custom agents/wrappers) for CWD propagation, sandbox/working-folder visibility, and protocol-reported `cwd` validation (`system/init` `cwd` on Claude is available immediately on the first frame, both during Check and before a review turn runs).

## Fix Direction (Confirm Against Investigation Findings)

1. **Prevent silent wrong-directory runs.**
   - Pass the workspace directory explicitly where the protocol supports it (e.g., Codex `exec -C` / `app-server` `cwd`, and check whether Claude or custom launchers need explicit directory handling or flags without widening trust/write grants).
   - Check the agent's reported working directory at run start (e.g., Claude `system/init` `cwd` against canonical/opened spellings of `launch->WorkingDirectory`, reusing `agent_checkout_spellings`) and fail fast with a clear actionable error before spending a full review turn if the agent did not start in the PR workspace.
2. **Catch CWD / workspace visibility failures during Agent Setup Check.**
   - Extend setup checks so an agent/wrapper that ignores `WorkingDirectory` or cannot reach BetterPullReview's workspace directory fails Check with a clear diagnosis rather than appearing set up.
3. **Ensure workspace commit availability if any Git workspace bug is also uncovered.**
   - Fix any confirmed materialization/reattach/move path where `base` or `head` can be absent when `brief.diff` tells the agent to diff them.

## Acceptance

- AC1. Root cause is confirmed with concrete evidence (reproduction and/or diagnostic trace) explaining why neither `base` nor `head` existed in the directory the agent inspected while the Agent tab appeared set up.
- AC2. Launch and protocol handling prevent an Agent tab review from silently running in a directory other than the materialized PR workspace (failing fast with a clear diagnosis when the harness/launcher starts elsewhere, and passing explicit CWD where supported without weakening trust/sandbox boundaries).
- AC3. Agent setup Check catches a harness/wrapper that ignores BetterPullReview's working directory (or cannot access the PR workspace) instead of reporting the agent as set up.
- AC4. Any confirmed workspace materialization/base-or-head availability defect uncovered during investigation is fixed with regression tests.
- AC5. Focused unit/host/launcher/Qt tests, `architecture_boundaries` (if applicable), clang-format 22, and `python3 scripts/verify_documentation.py --root .` pass.
