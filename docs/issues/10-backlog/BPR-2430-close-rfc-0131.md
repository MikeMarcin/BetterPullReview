---
schema: "implement-rfc.card.v1"
id: "BPR-2430"
title: "Verify and close RFC-BPR-0131"
status: "Backlog"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2422","BPR-2423","BPR-2424","BPR-2425","BPR-2426","BPR-2427","BPR-2428","BPR-2429"]
closeout_for: ["RFC-BPR-0131"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import"}
---

# BPR-2430: Verify and close RFC-BPR-0131

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

RFC base: `d9aefa9401c49d86216c22dee7e3a59ef4d67b70`.

## Closeout checklist

| Criterion | Result | Revision |
|---|---|---|
| **AC01** · On macOS and Linux, setup discovers a supported Antigravity install without an interactive shell's PATH. Check starts no model turn, closes its probe session when supported, and distinguishes session-ready, signed-out and incompatible responses. | Pending | `d9aefa940` |
| **AC02** · An authenticated review using an available Gemini model streams text, reported thinking and tool activity, decodes findings and settles on the matching prompt response. Stop handles a pending permission request, cooperative cancellation and stalled-server process-tree termination (including any child language server). | Pending | `d9aefa940` |
| **AC03** · The same chat continues on a second message and after restart using its stored Antigravity handle. Load replay is absent from the new turn, a missing handle does not attach an unrelated session, and a mid-turn follow-up queues. | Pending | `d9aefa940` |
| **AC04** · Startup and reconnect keep repository customization and MCP startup outside the admitted profile even with a previously trusted folder and permissive user settings. A platform/version without a qualified checkout launch offers Review context only when separately qualified and shows its scope before sending. A previously bound checkout chat refuses resume if that scope becomes unavailable. With neither scope qualified, BPR sends no review content. | Pending | `d9aefa940` |
| **AC05** · Disallowed file writes, external reads, commands and tool network operations are blocked before they run, including actions Antigravity would ordinarily auto-approve. Review context only answers from admitted prompt context with repository tools unavailable. A rejected ACP request appears in activity, and the deferred run modes and grants cannot launch or apply on Antigravity. | Pending | `d9aefa940` |
| **AC06** · Model and thinking-level choices follow account-reported options on the kept connection via `session/set_config_option`. A chosen Gemini model and compatible effort reach the next turn, and an effort that becomes invalid after a model change cannot silently apply. | Pending | `d9aefa940` |
| **AC07** · Pre-change SQLite data, entry identities, settings and native sessions survive the migration. A mixed Profile Settings export imports in the new build, and the older importer skips only the unknown agent. | Pending | `d9aefa940` |
| **AC08** · A tests-on image offers fixture-backed Antigravity. The executable admission (including catalog probes) and frozen launcher checks refuse a real binary reached through discovery or a saved or custom path. | Pending | `d9aefa940` |
| **AC09** · Windows discovers the official `agy.exe` under `%LOCALAPPDATA%\\agy\\bin` with a minimal PATH. Check and review start the validated executable under the existing Windows supervisor. | Pending | `d9aefa940` |
| **AC10** · The published capability row, security overview, Settings guide and removal notices reflect the qualified controls, auth requirements and Antigravity-owned data. The documentation gate passes. | Pending | `d9aefa940` |

## Checkpoint

Kept by the implementer as work proceeds; see the latest dated entry below.
### 2026-11-29: milestone 1 (antigravity-vocabulary-and-storage) in progress

- Lane `claude/antigravity-cli-agent-afec81` (worktree `release-0-5-0-process-f30b44`), RFC base `d9aefa940`; plan and cards committed on main at `5c688998f`, BPR-2422 claimed at `ce269f6ea`.
- Candidate `72c1b34f7` (BPR-2422): core `agent_protocol::antigravity_acp` (4), `agent_program::antigravity` (2), `setup_agent::antigravity_cli` (3), built-in profile 5 (`agy`), `agent_setup_failure::unsupported_version` (12), ACP option tokens as efforts, `core::protocol_capabilities` (model/effort apart from grants, personal MCP and system prompt); `widen_agent_tables` in `agent_setup_store.cpp` (one transaction); launch, catalog and status probes refuse the protocol until milestone 2.
- Tests: `core_antigravity_agent` (new), `core_agent_configuration` (`test_antigravity_shares`), `sqlite_agent_setup_storage` (store from before RFC-BPR-0131), `core_agent_profile`, `core_agent_setup`.
- Verified on `72c1b34f7`: full dev build; 168/168 `agent|architecture_boundar|configuration|setup|profile_settings|qt_composed`; core-only 53/53; format and tidy; documentation gate. BPR-2422 finished; milestone 1 exits met (AC07 evidence on BPR-2422; AC05 keeps its remaining share on BPR-2427).
- Next: milestone 2 `antigravity-acp-driver` (BPR-2423 fixture agy and admission refusal, then BPR-2424, BPR-2425).

### 2026-11-29: milestone 2 (antigravity-acp-driver) done

- Lane commits: `374cac350` claim BPR-2423; `bfee204c3` BPR-2423 (fixture `agy acp`, tests-on admission and frozen-launcher refusal of a real `agy`); `0a4455f99` BPR-2424 and BPR-2425 together (one decoder serves both): the ACP driver, cooperative Stop, continuation, session options; `b36af7028`, `9d4c0dfd7`, `c3c594bcb` finish BPR-2423, BPR-2424, BPR-2425 (evidence revision `0a4455f99`); BPR-2426 and BPR-2427 moved to Ready.
- Where it lives: `tests/support/fixture_agent_main.cpp` (`namespace acp`); `src/application/src/agent_launch.cpp` (`push_acp`, `decode_acp_frame`, `continue_acp_options`, `begin_acp_cancel`); `src/core/src/agent_session_options.cpp` (`plan_agent_session_options`); `src/adapters/agent/src/agent_protocol_loop.cpp` (`cancel_cooperatively`, transport `begin_grace`/`end_grace` on Unix and Windows); `native_agent_connection::matches()`; `fixture_agent_admission(bool aStrict)` in `window_agent_setup.cpp`; `scripts/freeze_attended_build.py`.
- Gate: a tests-off build starts no `agy` (`agent_process_launcher::run`) until BPR-2427 and BPR-2429 qualify a review scope; BPR-2427 lifts it. A permission request is refused with `reject_once` by default; BPR-2427 owns per-scope correlation and policy.
- Verified on `0a4455f99` (macOS arm64): full dev build; 190 of 191 of `agent|architecture_boundar|configuration|setup|profile_settings|qt_composed|fixture|freeze|steer`, the one failure a source-text check of the renamed cancellation probe, then fixed (`tests/scripts/architecture_boundary_tests.py`) and the focused 29 (`antigravity|fixture_agent|agent_setup_host|architecture_boundar|agent_protocol_loop|steering_fixture|agent_finding_protocol|agent_launch|agent_program_resolution|agent_invocation`) passing after formatting; `qt_agent_antigravity_fixture` repeated 3 times; core-only 406/406; clang-format 22 clean on changed files; clang-tidy clean on changed translation units (Windows file not compiled here); documentation gate.
- Fixture-side shares: AC08 (BPR-2423), AC02 (BPR-2424), AC03 and AC06 (BPR-2425). Installed-runtime shares stay with BPR-2429; picker options from `configOptions` with BPR-2426.
- Not run here: Windows and Linux builds of `windows_agent_process.cpp` and the ACP course; the language-server teardown check is POSIX-only.
- `milestone_checkpoint.py bind` refuses with "generated MILESTONES.md has drifted" from the unrelated plan `agent-assistance-v1`; this plan checks valid with `milestone_plan.py check --plan`. Recorded, not repaired.
- Next: milestone 3 `antigravity-setup` (BPR-2426) and milestone 4 `antigravity-review-authority` (BPR-2427), both Ready.

### 2026-11-29: milestone 3 (antigravity-setup) done

- Lane commits: `3c3bf165b` claim BPR-2426 (main mirror `590867bd6`); `213a78076` BPR-2426 (evidence revision); the finish commit follows.
- Where it lives: `core::usual_antigravity_folders`, `core::antigravity_version_of`/`antigravity_version_supported` (1.5.0), setup order Claude Code, Codex, Antigravity CLI, harness (`agent_setup.cpp`, `agent_entry.cpp`); `adapters::agent::locate_agent_program(..., aLocalAppData)`; `agent_launch_purpose::session_check`, `build_antigravity_session_check_launch`, `decode_antigravity_session_catalog`, `agent_protocol_failure::unsupported_version` (decoder phase 5: `session/close`); `check_antigravity` and `start_antigravity_catalog` in `agent_setup_host.cpp` (one 15 s bound, redacted detail, `AdmitAntigravityProgram`); `AntigravitySearch` fixture option; Qt install button, Add agent… item, check and failure words, picker listing; fixture `agy` `acp-script` words (`signed-out`, `old-version`, `acp-v2`, `no-close`, `no-start`).
- Verified on `213a78076` (macOS arm64): full dev build; 190 of 192 of `agent|architecture_boundar|configuration|setup|profile_settings|qt_composed|fixture|freeze|steer`. The two failures: `architecture_boundaries` (LOCALAPPDATA read, then fixed through `environment_directory`), and `application_agent_workspace_entry_limit`, which timed out under the load of a parallel core-only run. That file is untouched. Both pass alone, with `application_agent_antigravity_setup_public_path`, after the fix. Focused: `core_antigravity_agent`, `core_agent_setup`, `core_agent_wrapper`, `application_antigravity_acp_decoder`, `application_agent_setup_host`, `application_agent_finding_protocol`, `application_agent_launch`, `qt_agent_setup_view`, `qt_agent_antigravity_fixture`, `application_agent_antigravity_setup_public_path`. Core-only 404 of 406, the same two (boundary fixed, timeout under load). clang-format 22 clean, clang-tidy clean on changed translation units, documentation gate.
- Fixture and portable shares: AC01 and AC09 (BPR-2426). Installed-runtime and Windows shares stay with BPR-2429. The Windows-only lines are not compiled here.
- Kept: a tests-off build's Check of a real `agy` reports failed_to_start under BPR-2424's launcher gate until BPR-2427 lifts it. Check uses the profile's environment allowlist and an empty folder; suppressing repository customization and MCP is BPR-2427's (AC04).
- Look-and-judge: none required by AC01 or AC09. If the owner wants to see the new Antigravity card, Install button and Add agent… item, that is an attended look for a later round: a tests-on freeze with the fixture `agy` on an `AntigravitySearch` path, which needs a launch flag not yet written. Recorded here, not opened.
- Next: milestone 4 `antigravity-review-authority` (BPR-2427, Ready).
