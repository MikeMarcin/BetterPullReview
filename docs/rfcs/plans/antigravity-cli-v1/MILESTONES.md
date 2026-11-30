# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **antigravity-cli-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## antigravity-vocabulary-and-storage

BPR's core and stored settings know Antigravity CLI: the protocol, program, setup agent and built-in profile exist with their stable names and identities, entries validate their model and effort, the deferred grants and settings cannot apply to it, and the SQLite migration and Profile Settings sharing carry it without disturbing existing data.

**Work:** `BPR-2422`

**Prerequisites:** None

**Completion:**

- agent_protocol::antigravity_acp (4), agent_program::antigravity (2), setup_agent::antigravity_cli (3) and built-in profile 5 exist with the RFC's stable names, plain name and harness name; existing values, profile IDs and entry profile IDs are unchanged.
- Model and effort pickers can be enabled for an Antigravity entry while scratch, builds, personal MCP, the system-prompt delivery and the launcher sandbox do not apply to it (grant resolution keeps Applies false).
- One SQLite transaction widens chosen, protocol, preset, effort and the kept check failure; pre-change data, entry identities, settings and native sessions survive and load.
- A Profile Settings export with an Antigravity entry imports in the new build without program paths or credentials, and an importer that does not know the protocol skips only that entry.
- No Antigravity launch, discovery or setup row is reachable before the driver milestone: a launch of the protocol is refused.

**Boundary:** Core, SQLite store and the configuration import/export only. No ACP driver, fixture agent, discovery folders, setup UI, workspace scope or documentation beyond the cards.

## antigravity-acp-driver

Against a fixture agent installed as agy, BPR runs an ACP v1 conversation end to end: initialize, session/new with no client capabilities and mcpServers [], the native handle persisted before the first prompt, streamed text, thinking and tool activity, findings, settlement on the matching prompt response, Stop through session/cancel with the two-second cooperative bound, resume or load without replay, and model and effort applied with session/set_config_option on the kept connection.

**Work:** `BPR-2423`, `BPR-2424`, `BPR-2425`

**Prerequisites:** antigravity-vocabulary-and-storage

**Completion:**

- A tests-on image offers fixture-backed Antigravity, and executable admission (including catalog probes) and the frozen launcher check refuse a real agy reached by discovery, a saved path or a custom entry.
- Fixture courses cover streaming, findings, the stop reasons, malformed and unexpected messages, output bounds, a pending permission request at Stop, cooperative cancellation and stalled-server termination of the process tree.
- Fixture courses cover second-message reuse, restart with the stored handle, load replay kept out of the new turn, a missing handle attaching nothing, and a mid-turn follow-up queuing.
- Fixture courses cover config options: model first, refreshed options, an effort invalidated by a model change refused by name, and a configured selection applied before the first prompt and revalidated after resume.

**Boundary:** Fixture-only evidence of BPR behavior. No installed Antigravity binary runs; runtime qualification belongs to the qualification card.

## antigravity-setup

First-run setup, Settings, the Agent menu and the footer picker offer Antigravity CLI after Claude Code and Codex, discover agy without an interactive PATH (LOCALAPPDATA on Windows), and Check runs the version command and a bounded initialize and session/new (closing the session when advertised) that tells session-ready, signed-out, unsupported-version and other failures apart.

**Work:** `BPR-2426`

**Prerequisites:** antigravity-acp-driver

**Completion:**

- On macOS and Linux discovery finds agy at the saved path, on PATH and at ~/.local/bin/agy; on Windows at %LOCALAPPDATA%\agy\bin\agy.exe with a minimal PATH, falling back to %USERPROFILE%\AppData\Local.
- Check starts no model turn, closes its probe session when advertised and distinguishes session-ready, signed-out and incompatible answers within the 15-second bound, with redacted diagnostics; Install Antigravity CLI opens the official instructions.
- The composed setup and Settings surfaces show the new agent and its model and effort pickers from the session's configOptions.

**Boundary:** Setup, discovery and Check. Review launch authority is the next milestone.

## antigravity-review-authority

A review chat with Antigravity runs only under a qualified scope: a read-only BPR-owned workspace, or Review context only with the brief, selections and diff hunks as text in an empty directory, both with MCP Off, customization discovery suppressed and server requests correlated and rejected out of scope; with neither scope BPR sends nothing.

**Work:** `BPR-2427`

**Prerequisites:** antigravity-acp-driver

**Completion:**

- core::brief_workspace exists; the scope is shown before the first send, bound to the conversation across queued turns and exact-ID resume, and a chat whose scope became unavailable refuses resume and keeps its history.
- Permission requests are correlated to the active session and turn; malformed, stale and out-of-scope requests are rejected with the agent's reject_once option or cancelled with the connection retired, and the refusal appears in activity.
- Scratch, builds, local draft check execution, personal MCP, ReadOnlyTools drafting and WritingOnly cannot launch or apply on Antigravity, and an entry using the agent's own MCP configuration must select Off before running.
- A platform and version with no qualified scope sends no review content.

**Boundary:** Fixture evidence of BPR's enforcement and refusals. Which scope the installed runtime qualifies for is established by the qualification card.

## antigravity-qualification-and-docs

The installed official Antigravity CLI is qualified per platform under an isolated course, the published capability row, security overview, Settings guide and removal notices state the qualified controls and Antigravity-owned data, and the RFC closes on its full acceptance.

**Work:** `BPR-2428`, `BPR-2429`, `BPR-2431`, `BPR-2432`, `BPR-2430`

**Prerequisites:** antigravity-setup, antigravity-review-authority

**Completion:**

- An isolated course records version, platform, launch restrictions and auth outcome; customization fixtures and permissive user settings do not start MCP, rules or hooks; cached sign-in, wire configOptions IDs, session/close cleanup, the 15-second cold start, process-tree teardown, cancel and exact-ID continuation are observed with the owner's signed-in account where only it can do so.
- The documentation reflects the qualified scope, auth requirements and Antigravity-owned data, and the documentation gate passes.
- Every criterion AC01 to AC10 has direct evidence on the closeout card.

**Boundary:** Live qualification uses the owner's own Antigravity sign-in and non-private fixture content; nothing here contacts live GitHub beyond BPR-Test.
