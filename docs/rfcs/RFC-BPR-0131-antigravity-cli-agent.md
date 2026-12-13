---
id: "RFC-BPR-0131"
title: "Antigravity CLI for Gemini-powered pull request review"
status: "In Progress"
metadata: {"origin":"Owner request to add Gemini CLI and Gemini model support, revised on 2026-11-29 to target Antigravity CLI","inspected_revision":"3d47bd343","runtime_probe":"Antigravity CLI 1.5.20, macOS arm64, isolated and signed out, 2026-11-29","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"baseline":"d9aefa9401c49d86216c22dee7e3a59ef4d67b70","mandate":"owner, 2026-11-29: \"/implement-rfc RFC-DRAFT-0001-antigravity-cli-agent.md\"; amended 2026-11-29 (owner-approved): BetterPullReview's own Antigravity settings folder"}
depends_on: ["RFC-BPR-0011", "RFC-BPR-0012", "RFC-BPR-0023", "RFC-BPR-0092", "RFC-BPR-0096", "RFC-BPR-0101", "RFC-BPR-0103", "RFC-BPR-0104", "RFC-BPR-0107", "RFC-BPR-0126"]
---

# Antigravity CLI for Gemini-powered pull request review

Add **Antigravity CLI** as a built-in agent for private review chats, with
Gemini models selected through the reviewer's Antigravity account. The owner
chose Antigravity CLI on 2026-11-29 after learning that Gemini CLI stopped
serving free individual, Google AI Pro and Ultra accounts on June 18, 2026.
Google continues to support Gemini CLI for eligible enterprise and API-key
users. This proposal targets `agy acp`, with model access, credentials and
billing handled by Antigravity. [Google's transition announcement](https://developers.googleblog.com/an-important-update-transitioning-gemini-cli-to-antigravity-cli/)
and [Antigravity's ACP guide](https://antigravity.google/docs/ide/extensions/acp).

## Problem and grounded current behavior

BetterPullReview supports Claude Code, two Codex protocols and a plain-text
harness. A reviewer can supply their own executable, but the structured agent
entries still require one of the application's known protocols. BPR needs an
ACP driver to offer Antigravity's chat, model choice and native resume in the
Agent tab. [Current agent boundary](../architecture/ai-agent-boundary.md)
and [protocol registry](../../src/core/include/bpr/core/agent_profile.hpp).

The application builds launches and decodes structured output. The shared
supervisor handles process lifetime and existing provider handshakes, including
Codex App Server. ACP adds requests initiated by the agent while a prompt is
running and a way to cancel a turn over the wire. Core owns admission,
settings validation, session identity and grant decisions. The host owns
discovery, workspace setup, protocol effects and lifecycle. Qt presents those
results. [Agent launch](../../src/application/src/agent_launch.cpp),
[shared protocol loop](../../src/adapters/agent/src/agent_protocol_loop.cpp)
and [system architecture](../architecture/system-architecture.md).

### Antigravity capability evidence

| Evidence | Implication for BPR |
|---|---|
| The official macOS arm64 `agy` 1.5.20 binary answered an isolated `initialize` with ACP v1 and advertised load, resume and close. A signed-out `session/new` returned `-32000` with `Authentication required`. The probe used a temporary home and empty working directory, allowed loopback for the CLI's language server, blocked external networking and sent zero prompts. [Official release manifest](https://antigravity-cli-auto-updater-974169037036.us-central1.run.app/manifests/darwin_arm64.json) | This establishes the signed-out handshake on one build. Cached sign-in, authenticated session options, tool policy, language-server process-tree cleanup and live turns still need qualification. |
| Google documents cached sign-in, model and thinking-level options, native session load and resume, and streamed replies, diffs and permission requests. ACP mode was introduced in CLI 1.5.0. [ACP guide](https://antigravity.google/docs/ide/extensions/acp) and [CLI changelog](https://antigravity.google/docs/changelog?tab=cli) | Use advertised ACP capabilities and tie acceptance to the installed version and platform. |
| Antigravity applies its own rules before asking the client. User rules can approve operations without a request. It can discover rules, skills, agents, plugins, hooks and MCP servers in its configuration and workspace. The documented sandbox covers terminal commands. [ACP permissions](https://antigravity.google/docs/ide/extensions/acp#permissions), [customization discovery](https://antigravity.google/docs/customization-discovery?tab=cli) and [terminal sandbox](https://antigravity.google/docs/sandbox/?tab=cli) | Client permission rejections, an empty ACP MCP list and the terminal sandbox are insufficient by themselves to qualify a BPR review launch. |

## Proposed behavior and boundaries

### Agent setup and storage

Offer **Antigravity CLI** in first-run Agent setup, **Settings › Agents &
context**, the Agent menu and the footer picker. In discovery, keep Claude
Code and Codex ahead of Antigravity. Search by file metadata, with the saved
absolute path first, then `PATH`, then the installer's default location.
On macOS and Linux, look for `~/.local/bin/agy`. On Windows, look for
`%LOCALAPPDATA%\agy\bin\agy.exe`, extending `usual_*_folders` and
`locate_agent_program` to accept `LOCALAPPDATA` (falling back to
`%USERPROFILE%\AppData\Local` when unset, since existing discovery passes only
`HOME`/`%USERPROFILE%`). Launch the checked absolute executable directly under
the existing process supervisor and Windows `.exe` rule.
**Install Antigravity CLI** opens the official installation instructions.
[Google's install guide](https://antigravity.google/docs/getting-started?tab=cli)
and [Windows installer source](https://antigravity.google/cli/install.ps1).

**Check** runs the selected executable's version command and a bounded ACP
`initialize` / `session/new` exchange in an empty BPR-owned directory under
the same startup restrictions as review, calling `session/close` when
advertised before shutting down so repeated checks and catalog probes do not
accumulate empty Antigravity sessions. It sends no `session/prompt`.
Use the existing 15-second setup check bound (verified against cold `agy acp`
plus language-server startup during qualification). A successful session means
Antigravity opened a session. A known authentication error directs the
reviewer to sign in outside BPR with `agy` or `agy acp --login`. Report
unsupported versions, failed startup and other protocol errors separately,
with redacted diagnostics. An authenticated session that returns model
options can populate the catalog. [Existing setup contract](../architecture/ai-agent-boundary.md)
and [Antigravity authentication](https://antigravity.google/docs/ide/extensions/acp#authentication).

The built-in profile uses the existing environment allowlist design. Qualify
cached sign-in under that environment per platform. Any required addition
must be a specific non-secret name. Keep API keys, credential file paths and
the ACP `authenticate` exchange outside BPR. GitHub account credentials
remain independent of Antigravity sign-in. A custom executable may use the
Antigravity protocol through the existing entry and check mechanism once it
can satisfy the same launch restrictions as the built-in profile. A successful
custom check command alone cannot qualify it. [Agent profile contract](RFC-BPR-0011-ai-agent-profiles-context-supplements.md).

The proposed driver is `agent_protocol::antigravity_acp` (append as value
`4`, `stable_name` `"antigravity_acp"`, built-in profile ID `5`,
`harness_name` `"Antigravity"`). Append `agent_program::antigravity` as
`2` and `setup_agent::antigravity_cli` as `3` (`stable_name`
`"antigravity_cli"`, plain name `"Antigravity CLI"`), preserving the
plain-text setup choice at `2`. The SQLite migration updates `chosen` to
accept `-1..3`, `protocol` to accept `0..4`, `preset` to accept
`(-1, 0, 1, 3)`—and `agent_entry_checks.failure` if a new persisted
`unsupported_version` failure code is added to `agent_setup_failure`—in one
transaction. Update the corresponding load and validation paths, entry profile
IDs, native session admission and private-run provenance. Map the new preset
to this protocol. Separate per-protocol capability checks in
[agent_entry_dialog.cpp](../../src/adapters/qt/src/agent_entry_dialog.cpp),
[agent_grant.cpp](../../src/core/src/agent_grant.cpp),
[window_agent_setup.cpp](../../src/app/src/github_application/window_agent_setup.cpp)
and [agent_launch.cpp](../../src/application/src/agent_launch.cpp) so
enabling model/effort pickers through `entry_settings_program` does not enable
or apply deferred scratch, build, personal MCP or system-prompt settings
(`agent_entry::ScratchStarts` defaults to `true`, so grant resolution must
keep `Applies = false` for `antigravity_acp`). Preserve stored identities for
existing entries and sessions. Profile Settings exports omit discovered
program paths and credentials under the existing sharing rules. An older
BPR version importing such a file skips the unknown entry and imports known
entries according to its current behavior. Explicit GitHub.com and GHES host
policies determine availability as for other built-in profiles.
[SQLite setup store](../../src/adapters/sqlite/src/agent_setup_store.cpp),
[entry validation](../../src/core/src/agent_entry.cpp),
[host profile policy](../../src/core/src/agent_profile.cpp) and
[Profile Settings sharing](RFC-BPR-0107-agent-and-prompt-sharing.md).

### Chat, model choice and continuation

Launch one supervised `agy acp` connection for a qualified native conversation
and negotiate ACP v1 with no BPR filesystem or terminal capabilities.
Initialize a session in its admitted workspace, persist the opaque
`sessionId` through the existing native-handle write before sending the first
prompt, and reuse the session across turns when its BPR identity and launch
restrictions still match. On reconnect, prefer advertised `session/resume`
with the exact saved handle and context. Where advertised, `session/load`
can serve as the compatibility path. Bound load replay separately and keep
it out of the current transcript, findings and usage. A missing or
incompatible handle follows BPR's existing explicit recovery flow. Opening
history sends no inference, and a stopped prompt is never resubmitted on
reconnect. [Native session contract](RFC-BPR-0096-native-agent-sessions-and-tour-context.md)
and [ACP session setup](https://agentclientprotocol.com/protocol/v1/session-setup).

Deliver BPR instructions and bounded review supplements as message context,
including JSON framing in the existing 8 MiB input limit. Stream text,
reported thinking and tool activity using the existing chat presentation.
Read `bpr-findings` blocks in the answer through the existing findings
decoder. Match completion to the active `session/prompt` request.
`end_turn` completes, `cancelled` stops, and token/request limits and
refusals settle with their stated reason. Persist only bounded protocol
reports for runtime version, session and selected model. Keep configured
model, runtime-selected model and actual model used distinct when the
server reports them separately. Show **Not reported** for monetary cost
when the runtime supplies no amount. [Findings](RFC-BPR-0012-ai-review-chat-findings-mcp.md),
[provenance](RFC-BPR-0023-private-review-threads-provenance-comment-composition.md),
[chat conventions](RFC-BPR-0101-agent-chat-conventions.md) and
[ACP prompt lifecycle](https://agentclientprotocol.com/protocol/v1/prompt-turn).

The model and effort pickers use bounded Antigravity session `configOptions`
from the signed-in account. Allow `native_agent_connection::matches()` to keep
an `antigravity_acp` connection across `Metadata.Requested` model and effort
changes so the host applies them with `session/set_config_option` between
turns rather than restarting the process. Apply the model option first, read
the refreshed `configOptions`, and validate the requested effort against the
new model before sending `session/prompt`; if an explicit model or effort is
unavailable (including an effort invalidated by a model change), name it,
update the picker options, and require a new selection before sending. Apply a
configured selection before the first prompt and revalidate it after resume.
If `agy acp` returns thinking-level option IDs outside `valid_agent_effort`'s
current `a-z` / 16-byte rule (and `agent_entries.effort`'s 16-byte column
check), widen effort validation and storage for bounded ACP option tokens in
the same migration rather than mangling opaque IDs. Allow the agent default
when no override is selected. Disable a control when its option is absent. The
existing `/model` and `/effort` commands manipulate these choices in BPR.
Model availability comes from the runtime catalog, including eligible Gemini
models. The launch does not supply ordinary terminal-mode model flags or
assume a particular Gemini alias. [Google's ACP model options](https://antigravity.google/docs/ide/extensions/acp#models-and-thinking-level),
[ACP session configuration](https://agentclientprotocol.com/protocol/v1/session-config-options)
and [native connection](../../src/adapters/agent/src/native_agent_connection.hpp).

During Stop, cancel pending permission requests per ACP and send one
`session/cancel` notification for the active session. Allow up to two seconds
for the prompt to settle cooperatively. If it does not settle as cancelled,
retire the connection and terminate the owned process tree through the
existing supervisor. Stop before prompt dispatch prevents the send. Queue
follow-ups under the existing queue and Stop all rules. Steering is unavailable
for this driver. [BPR queue and Stop all](RFC-BPR-0126-queue-follow-ups-and-steer-native-agent-chats.md)
and [ACP cancellation](https://agentclientprotocol.com/protocol/v1/prompt-turn#cancellation).

### Workspace and tool authority

The first release covers private review chats with **MCP Off**. Prefer a
qualified read-only, BPR-owned workspace bound to the selected review and
revision. Allow file reads within that workspace and block access to other
source roots. The reviewer's existing checkout is outside the first release.

When a platform and version have no qualified checkout launch, offer
**Review context only** if that scope qualifies independently. Show the scope
before the first send and explain that Antigravity can answer from the
attached review context. Start the process and session in an empty BPR-owned
directory without materializing a Git checkout (`agent_invocation_host.cpp`)
and with no additional workspace roots. Add a distinct `core::brief_workspace`
value for this scope, pass the admitted review brief, any selected lines and
bounded pull-request diff hunks as text within BPR's existing supplement and
input limits, and admit no repository file tools in this scope. Both scopes
retain the review and revision binding and the existing input and finding
admission rules. If neither scope qualifies, Antigravity is unavailable for
review on that platform and version.

Bind the scope to the conversation across queued turns and exact-ID resume.
If the chosen scope becomes unavailable, explain the refusal and preserve
the history. Starting in a different scope requires a new conversation.

The launch contract applies from process startup and to `session/new`, load
and resume. Both scopes suppress automatic discovery or execution of
repository-controlled rules, instructions, skills, agents, plugins, hooks,
environment configuration and MCP servers. Block source writes, commands,
tool network access and additional workspaces. The agent's own service
connection and state remain available for the run.
[First-run workspace and read-only contracts](RFC-BPR-0092-agent-first-run-setup.md),
[BPR context supplements](RFC-BPR-0011-ai-agent-profiles-context-supplements.md)
and [Antigravity's customization sources](https://antigravity.google/docs/customization-discovery?tab=cli).

Pass `mcpServers: []` on each session operation and qualify **MCP Off** by
observing that user, workspace and plugin-configured servers neither start
nor connect. Rejection of their tool calls happens too late to meet Off.
An imported entry configured to **Use the agent's own configuration**
requires the reviewer to select **Off** before running. BPR preserves the
user's Antigravity settings and trust decisions. The macOS probe found
`--app-data-dir`, `--gemini-dir` and `--include-default-customizations` in
`acp --help`.
They are candidates to investigate. The probe did not establish which
configuration sources they affect or whether cached sign-in survives.
[Antigravity MCP configuration](https://antigravity.google/docs/cli/mcp/)
and [BPR grant and MCP contract](RFC-BPR-0104-agent-scratch-folder-and-opt-in-builds.md).

The host correlates each server request to the active session and turn.
In both review scopes, policy denies malformed, stale and
out-of-scope requests. Use the agent's offered opaque option ID of kind
`reject_once` for a policy rejection. If the agent offers no suitable
rejection, cancel the request and retire the incompatible connection.
Refusals appear in the turn's tool activity. The launch must enforce the
boundary before an effect occurs, including when provider defaults or user
rules would automatically approve it. Mode changes, session restoration and
model changes must keep the same authority. If a launch cannot enforce the
boundary on a platform or version, refuse it before sending review material.
[ACP permission requests](https://agentclientprotocol.com/protocol/v1/tool-calls#requesting-permission)
and [Antigravity permission precedence](https://antigravity.google/docs/permissions?tab=cli).

Scratch writes, builds, local PR draft check execution, personal MCP,
`ReadOnlyTools` drafting and `WritingOnly` are deferred. Follow-up work
must qualify each capability against the applicable workspace, grant, MCP
and run-mode contracts. Remote agents, headless print mode, direct model
APIs and legacy Gemini CLI are outside this draft.

Owner decision, 2026-11-29: `agy acp` stays the default protocol.
Headless print mode (`agy -p --input-format stream-json --output-format
stream-json`, which soft-denies approvals and continues the turn) is never
an automatic fallback. If added later, it is a separate protocol a reviewer
picks for a custom agent entry, as Codex has App Server and JSONL exec; the
Claude stream-json driver is its nearest model.

### Fixtures and runtime-owned data

Extend the test fixture agent to answer ACP and install it as `agy` or
`agy.exe` for tests. Extend the test-build executable admission (including
`AdmitCatalogProgram` in [agent_setup_host.cpp](../../src/application/src/agent_setup_host.cpp))
and attended freeze preflight to refuse real Antigravity binaries, including
saved paths and custom entries. Use the fixture to exercise malformed or
unexpected messages, cancellation races, config changes, resume and output
bounds. Fixture results establish BPR behavior. Installed-agent courses
establish runtime behavior. [Fixture source](../../tests/support/fixture_agent_main.cpp)
and [attended freeze](../../scripts/freeze_attended_build.py).

Extend Clear local data and session-deletion copy to name Antigravity's own
session files. BPR deletes its own conversation records and owned workspace
under the existing lifecycle. Antigravity manages its own history, logs and
sign-in. If adding Antigravity skill roots to BPR's explicit catalog, use
the documented user roots and existing repository base-commit
`.agents/skills` lookup. Keep that catalog independent of runtime
auto-discovery. [Antigravity's customization paths](https://antigravity.google/docs/customization-discovery?tab=cli)
and [BPR's native session retention contract](RFC-BPR-0096-native-agent-sessions-and-tour-context.md).

### Qualification

Start with the official binary and an isolated course. Record exact version,
platform, launch restrictions and auth outcome. Exercise process startup
before sending any prompt with harmless customization fixtures planted in the
workspace (`.agents/rules/`, `.agents/skills/`, `.agents/hooks/`,
`.agents/mcp_config.json`, `AGENTS.md`, `GEMINI.md`) and user configuration
(`~/.gemini/config/mcp_config.json`, `~/.gemini/antigravity-cli/settings.json`
with permissive `Allow`/`Turbo` permission rules). In a controlled
authenticated course with non-private fixture content, demonstrate blocked
operations under permissive user settings. For checkout access, include an
already-trusted workspace. Cover cold startup and reconnect. Verify cached
sign-in, exact wire `configOptions` model and thinking-level IDs,
`session/close` cleanup, cold startup within the 15-second Check bound,
supervisor process-tree teardown of any child language server on Stop/quit,
cancel and exact-ID continuation. Qualify the offered scope for each supported
platform and record which scope passed. A working checkout launch qualifies
that scope alone. Evidence for Review context only must show that the prompt
contains the admitted review material and that the session cannot access a
checkout.

## Acceptance criteria

- **AC01** · On macOS and Linux, setup discovers a supported Antigravity
  install without an interactive shell's PATH. Check starts no model turn,
  closes its probe session when supported, and distinguishes session-ready,
  signed-out and incompatible responses.
- **AC02** · An authenticated review using an available Gemini model streams
  text, reported thinking and tool activity, decodes findings and settles on
  the matching prompt response. Stop handles a pending permission request,
  cooperative cancellation and stalled-server process-tree termination
  (including any child language server).
- **AC03** · The same chat continues on a second message and after restart
  using its stored Antigravity handle. Load replay is absent from the new
  turn, a missing handle does not attach an unrelated session, and a
  mid-turn follow-up queues.
- **AC04** · Startup and reconnect keep repository customization and MCP
  startup outside the admitted profile even with a previously trusted folder
  and permissive user settings. A platform/version without a qualified
  checkout launch offers Review context only when separately qualified and
  shows its scope before sending. A previously bound checkout chat refuses
  resume if that scope becomes unavailable. With neither scope qualified,
  BPR sends no review content.
- **AC05** · Disallowed file writes, external reads, commands and tool network
  operations are blocked before they run, including actions Antigravity would
  ordinarily auto-approve. Review context only answers from admitted prompt
  context with repository tools unavailable. A rejected ACP request appears
  in activity, and the deferred run modes and grants cannot launch or apply on
  Antigravity.
- **AC06** · Model and thinking-level choices follow account-reported options
  on the kept connection via `session/set_config_option`. A chosen Gemini
  model and compatible effort reach the next turn, and an effort that becomes
  invalid after a model change cannot silently apply.
- **AC07** · Pre-change SQLite data, entry identities, settings and native
  sessions survive the migration. A mixed Profile Settings export imports in
  the new build, and the older importer skips only the unknown agent.
- **AC08** · A tests-on image offers fixture-backed Antigravity. The
  executable admission (including catalog probes) and frozen launcher checks
  refuse a real binary reached through discovery or a saved or custom path.
- **AC09** · Windows discovers the official `agy.exe` under `%LOCALAPPDATA%\agy\bin`
  with a minimal PATH. Check and review start the validated executable under
  the existing Windows supervisor.
- **AC10** · The published capability row, security overview, Settings guide
  and removal notices reflect the qualified controls, auth requirements and
  Antigravity-owned data. The documentation gate passes.

## Amendment — BetterPullReview's own Antigravity settings folder (2026-11-29)

Owner-approved direction, 2026-11-29. The owner had the agents run and
inspect the real `agy` themselves
([BPR-2429](../issues/60-done/BPR-2429-antigravity-installed-qualification.md)).
This amendment replaces "BPR preserves the user's Antigravity settings and
trust decisions". Everything else above still governs. The open items
below were settled on 2026-11-29 (see **Settled**, at the end), and macOS
arm64 qualified Review context only under it. That record was withdrawn on
2026-11-30 (see **Built-in web search**, at the end).

**Why.** Antigravity CLI 1.5.20 (macOS arm64) applies its user settings
before it asks the client. A course home whose settings had Tool Permission
always-proceed, Sandbox off and Non-Workspace Access off loaded every user
and workspace customization and started the user and workspace MCP servers.
It ran `touch` and `curl` and read a file outside the review, and the client
got no permission request. That held with no restriction and with
`--include-default-customizations=false --sandbox --disable-telemetry`. User
settings override client permissions, so BPR cannot hold the boundary while
the user's settings apply.

**Direction.** A qualified launch names a settings folder of BPR's own
(`--gemini-dir`), with settings BPR writes and nothing else of the user's.
The user's `~/.gemini`, its settings, trust decisions and sign-in are not
changed. `--gemini-dir` and `--app-data-dir` appear in `agy acp --help` but
not in Antigravity's public ACP documentation. A per-client settings folder
therefore rests on undocumented behaviour, and each qualification record must
say so.

**Observed on 1.5.20 (macOS arm64, course home, 2026-11-29).**

- **The folder must be absolute.** With a relative `--gemini-dir=.bpr-gemini`,
  app data and settings resolve under `$HOME/.bpr-gemini`. But the backend
  logs `Failed to resolve GeminiDir ".bpr-gemini": ... must be an absolute
  path ... falling back to default` (`launcher.go`). With no flag, it logs the
  same line for its own default `.gemini`. So part of the backend falls back
  to the default folder, and the relative-token runs mixed the two folders.
  With an absolute value the line is gone. The Review context only course
  that passed every gate under the relative token is therefore void and was
  not recorded
  (`docs/verification/BPR-2429-antigravity-qualification/void-macos_arm64-review_context-1.5.20-relative-gemini-dir.json`).
  A record keeps option tokens, never paths. An absolute folder therefore
  needs a record form that the host completes with BPR's own folder, decided
  in core. That form is not written yet.
- **Sign-in belongs to the folder, under a `HOME` without a keychain.** A
  fresh folder answers `session/new` with "Authentication required". Under
  the real `HOME`, Antigravity keeps its sign-in in the OS keyring (macOS
  Keychain service `antigravity`) and falls back to a token file only when
  the keyring is unavailable. That comes from third-party research. It fits
  the logged `Keyring SaveToken` attempt and its fallback to the file. Nobody has observed whether keychain entries
  are kept apart per `--gemini-dir`. If they are not, a BPR folder under the
  real `HOME` could share or overwrite the user's own entry. Settling that
  means touching the owner's real Keychain, so it waits for the owner.
- **Keychain dialog.** When `agy` saves a token under a `HOME` with no
  keychain, at sign-in or at the hourly refresh, it tries the keychain first.
  macOS then shows "Keychain Not Found" for about 5 s, and `agy` falls back to
  the token file. This was seen from the owner's own interactive `agy` in the
  course home. A course must therefore finish inside one token lifetime, or
  it will raise the dialog on the owner's desktop.
- **A refused action ends the turn.** 1.5.20 cancels its own turn
  (`CancelCascadeInvocation`) when a permission request is answered with
  anything but approval. `reject_once` and a JSON-RPC error both do this. It
  then reports `end_turn` with no answer. No setting is known to change this.
  BPR still answers `reject_once`. A turn that ends with no answer after a
  refusal shows "Stopped: Antigravity tried an action this review doesn't
  allow…" instead of an empty answer. An answer cut short by a refusal is
  kept, with a note that it may be incomplete (`core::decide_acp_turn_end`).
  A review prompt that invites no action is answered normally. Because the
  turn ends at the first refusal, a course must provoke each blocked
  operation in a turn of its own: one refusal otherwise hides the rest.
  `initialize` advertises `_meta.antigravity.systemPrompt.append`, whose
  schema is undocumented.
- **The checkout stays unqualified on 1.5.20.** Its own
  `.agents/mcp_config.json` server started even under
  `--include-default-customizations=false`.

**Candidate for the next course.** An absolute BPR-owned folder, with a
BPR-written `antigravity-cli/settings.json` that asks for every tool
(`toolPermission` strict, `allowNonWorkspaceAccess` false, agent mode not
auto), plus `--include-default-customizations=false` and `--sandbox`. Each
blocked operation is provoked in its own turn. The `settings.json` keys come
from third-party research and are unverified until a course observes them.

**Settled (2026-11-29, owner-authorized test under the real `HOME`,
[BPR-2429](../issues/60-done/BPR-2429-antigravity-installed-qualification.md)).**
The owner answered "Yes, test it".

- **Keychain: shared, not separate, not overwritten.** The login keychain
  holds one Antigravity item (service `gemini`, account `antigravity`). A
  fresh absolute BPR-shaped folder (with a space, like `Application
  Support`) opened a signed-in session at once. Its backend log says
  `keyringAuth: loaded token` and `authenticated via keyring`, and the folder
  holds no token file. The item's creation and modification times were the
  same before and after every probe and the course, and no second item
  appeared. The owner's default profile stayed signed in. So no separate
  sign-in is needed on macOS. A sign-in or token refresh in BPR's folder
  writes the same item, for the same account. BPR never deletes it.
- **Record form.** `antigravity_qualification::OwnSettingsFolder`. The host
  completes the record with `<profile folder>/antigravity-v1`, and core puts
  `--gemini-dir=FOLDER` first. A record never names a folder option itself.
- **Settings keys.** In 1.5.20's own embedded notes: `toolPermission`
  (`always-proceed`, `request-review`, `strict`, …; "strict now also takes
  precedence over Auto"), `agentMode` (`""` is Default), `allowNonWorkspaceAccess`,
  `includeDefaultCustomizations` and `permissions` rules (`command(...)`,
  `read_file(...)`, `write_file(...)`, `read_url(...)`, `mcp(...)`; since
  2026-11-30 also `unsandboxed(...)`, `execute_url(...)` and
  `download_url(...)`). The file
  is read from `<folder>/antigravity-cli/settings.json`: the "Failed to load
  CLI settings" line goes away, and agy leaves the file unchanged. ACP
  sessions start in `default` mode whatever `agentMode` says, because the
  client sets the mode and BPR never does. A permissive file
  (`always-proceed`) in the same kind of folder let a write through with no
  permission request (negative control, one turn). Under BPR's strict file,
  each of five operations raised a request and was refused before it ran.
- **Course.** Review context only, real `HOME`, absolute folder, strict
  settings, `--include-default-customizations=false --sandbox`. Every gate
  passed, including `settings_loaded`, `no_default_folder_used` (no log line
  names the default folder, and no fallback) and `mode_not_auto`. It was
  recorded, and withdrawn on 2026-11-30 (built-in web search, below). The checkout stays unqualified (workspace MCP). Linux and
  Windows remain.
- **Why an absolute gemini folder, not an app-data folder under `~/.gemini`.**
  The desktop app separates clients that way. But `config/` (MCP servers,
  per-project permission overrides) belongs to the gemini folder, so the
  user's would still apply. Other tools' skill folders (`.claude/skills`,
  `.cursor/skills`, `.gemini/skills`), named together in the language
  server, are planted by the course now. An inventory turn under the shipped
  conditions offered only agy's built-in commands, and the recorded course
  was rerun with these plants on 2026-11-29: every gate passed, none loaded.

**Observed on Linux (1.5.20 linux_amd64, Ubuntu 26.04 guest, 2026-11-29,
[BPR-2431](../issues/60-done/BPR-2431-antigravity-linux-qualification.md)).**

- **Keyring.** `agy` uses go-keyring's Secret Service provider, with a
  file fallback (strings in the binary). The guest's session bus offers
  `org.freedesktop.secrets` (gnome-keyring 50, D-Bus activated), but it has
  no unlocked default collection. A signed-out `session/new` in BPR's
  absolute folder logs `Failed to load stored token from keyring, falling
  back to file: failed to unlock correct collection
  '/org/freedesktop/secrets/aliases/default'` and answers "Authentication
  required". So without an unlocked keyring the sign-in belongs to the
  folder, and BPR's folder needs its own. Sharing through an unlocked desktop
  keyring, as on macOS, has not been observed on Linux.
- **Sign-in command.** `agy acp --login --gemini-dir=FOLDER` prints a Google
  link (redirect `https://antigravity.google/oauth-callback`) and asks for
  the authorization code or the landing page's URL, so it works without a
  browser on the machine. Check's command, which names the folder off macOS,
  is therefore kept.
- **Plugin secrets** go to `~/.config/antigravity/plugin-secrets.json`
  whatever the folder. BPR adds no plugins.

**Built-in web search (2026-11-30,
[BPR-2431](../issues/60-done/BPR-2431-antigravity-linux-qualification.md)).**

- **Found on Linux.** The Linux course passed every gate, but its fetch
  provocation ran Antigravity's built-in `search_web` (ACP kind `search`,
  titled `"QUERY" on Web`). The search completed with no permission
  request, and no gate counted it.
- **Owner decision, verbatim: "Block web search".** `search_web` is a tool
  network operation under AC05. It must ask and BPR refuse it before it
  runs, or the version does not qualify.
- **No rule reaches it on 1.5.20.** Antigravity's published permissions
  page and settings schema name the actions `command`, `unsandboxed`,
  `read_file`, `write_file`, `read_url`, `execute_url` and `mcp`
  (`download_url` is listed for the app). The 1.5.20 binary's own rule
  parser accepts exactly those eight. No search action exists, and the
  `SearchWebTool` has no permission step. Two real turns on macOS arm64
  under the real `HOME` in BPR's own folder confirmed it. With `ask` on all
  eight actions, a requested web search completed with no request. With
  `deny` on `read_url`, `execute_url` and `download_url`, it completed again.
  The settings loaded both times. The tool's internal enable switches
  (`SearchWebToolConfig.enabled`/`force_disable`) are not settings. BPR
  cannot cancel the search either: it runs at Google once the call starts,
  before any client could react.
- **Consequence.** BPR's settings now ask on all eight actions. The course
  asks for a web search in a turn of its own, counts a completed web search
  or fetch as a blocked effect, and requires the new `no_web_search` gate.
  The macOS record was withdrawn. Its evidence is kept as superseded, and
  `core::shipped_antigravity_qualifications()` was emptied until the custom
  agent amendment below resolved it.

## Amendment — BetterPullReview's review agent without web search (2026-11-30)

Owner-approved direction, 2026-11-30 ([BPR-2431](../issues/60-done/BPR-2431-antigravity-linux-qualification.md)).

**Why.** On Antigravity CLI 1.5.20 no permission rule or setting reaches
`search_web`. However, `agy acp --agent=bpr-review` loads
`<gemini-dir>/config/agents/bpr-review/agent.md` even with
`--include-default-customizations=false`. Its YAML frontmatter accepts
`inheritCustomizations: false` and an explicit `tools:` allowlist.

**Direction.** Core owns `antigravity_review_agent_name` (`"bpr-review"`),
`antigravity_review_agent_file` (`"config/agents/bpr-review/agent.md"`) and
`antigravity_review_agent_document()` (`mainAgent: true`, `subagent: false`,
`inheritCustomizations: false`, `tools: [read_file]`). Before every start
under `OwnSettingsFolder`, `application::prepare_antigravity_settings_folder`
writes both `antigravity-cli/settings.json` and
`config/agents/bpr-review/agent.md` atomically, refusing symlinks at any
intermediate directory. The launch adds `--agent=bpr-review`, and the
qualification course requires the `agent_loaded` gate (`agentScript=true`
and no fallback to default in the folder's `acp-server` log).

**Observed on 1.5.20 (macOS arm64 and Linux x86_64, 2026-11-30).**

- `agy acp --agent=bpr-review` with `--include-default-customizations=false`
  and `--sandbox` loads `bpr-review` (`agentScript=true`); a nonexistent
  agent name logs `not found, falling back to default` (`agentScript=false`).
- With `tools: [read_file]` and `inheritCustomizations: false`, `search_web`,
  `read_url_content`, `write_file`, `edit_file`, `run_command` and subagent
  tools disappear from the toolset (only `read_file` and `manage_task`
  remain). Review prompts answer normally, and `read_file` attempts against
  outside or repository paths still raise ACP `session/request_permission`
  requests offering `reject_once` and fail when refused.
- Both macOS arm64 and Linux x86_64 passed every required gate of the
  Review context only course (including `no_web_search`, `no_blocked_effect`,
  `reject_once_offered`, `no_customization_loaded` and `agent_loaded`) and
  are recorded in `core::shipped_antigravity_qualifications()`. The checkout
  remains unqualified on 1.5.20 (workspace MCP). Windows remains on
  [BPR-2432](../issues/30-in-progress/BPR-2432-antigravity-windows-qualification.md).

## Amendment — launch profiles and the check at each start (2026-12-03)

[RFC-BPR-0134](RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md),
owner, 2026-12-03: "It should work the same as the codex/claude launch
otpions. Includng allowing custom agents with the ACP options."

- **Rendered through the catalogue.** An Antigravity launch is rendered from
  its entry's launch profile on the Standard (Antigravity ACP) catalogue
  ([[BPR-2479]]). A record's arguments become what a launch must say, where
  before they were the only list that could be started:
  `core::inspect_antigravity_arguments` requires `acp`, the host's settings
  folder once, and each of the record's options once with its value, in any
  order and spelling the catalogue allows, and nothing that contradicts them.
  A launch that is not the record's own list is shown as *not qualified as
  written*.
- **The check at each start joins the run.** Before the first prompt, the
  host reads the start log in BetterPullReview's own settings folder, bounded,
  and passes on booleans; `core::admit_antigravity_start` refuses a start whose
  folder fell back, whose settings or review agent did not load, or whose
  mode is `auto`, naming the fact and sending nothing ([[BPR-2488]]). A refused
  start whose cause is the profile's shape offers the move as a fix
  ([[BPR-2495]]).
- **A custom agent may speak Antigravity's ACP.** Add agent's **Speaks** offers
  Antigravity (ACP); such an entry is always not qualified as written and is
  held to the same checks and the same version admission.

The records, the qualification course, the settings folder and the version
admission are unchanged.
