---
schema: "implement-rfc.card.v1"
id: "BPR-2429"
title: "Qualify the installed official Antigravity CLI per platform"
status: "Parked"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2425","BPR-2426","BPR-2427"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC09"]}
parked_on: "human-review"
---

# BPR-2429: Qualify the installed official Antigravity CLI per platform

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Isolated course with the official binary: record version, platform, launch restrictions and auth outcome. Plant harmless customization fixtures in the workspace (`.agents/rules/`, `.agents/skills/`, `.agents/hooks/`, `.agents/mcp_config.json`, `AGENTS.md`, `GEMINI.md`) and user configuration (`~/.gemini/config/mcp_config.json`, `~/.gemini/antigravity-cli/settings.json` with permissive Allow/Turbo rules) and observe that none start or apply before and during a turn. In a controlled authenticated course with non-private content, show blocked operations under permissive settings; for checkout access, include an already-trusted workspace. Verify cached sign-in, the wire configOptions IDs, session/close cleanup, cold start within 15 seconds, process-tree teardown of the child language server on Stop and quit, cancel and exact-ID continuation. Record which scope each platform qualified. Steps that need the owner's own Antigravity sign-in or a human-only device go to the owner as a wizard.

## Acceptance

- **Installed-runtime side of AC01 to AC06 and AC09**, per platform, with the exact version and the scope that passed. Fixture success is not this evidence.

## Agent-side work (2026-11-29)

- **Installed `agy` on this Mac: none.** No `~/.local/bin/agy`, none on `PATH`, `/opt/homebrew/bin`, `/usr/local/bin` or `~/.npm-global/bin`. The Antigravity desktop app (2.36.0) is installed but ships only `agy-desktop-helper`, `agy-desktop-rtc` and `agy-desktop-script`, not the CLI; it was not run. Per the coordinator, nothing was downloaded, so the signed-out probe (`--version` format, `acp --help` flags) is the wizard's second step, which the agent runs once the owner has installed the CLI. The RFC's own 2026-11-29 probe (1.5.20, macOS arm64) remains the only installed-runtime observation.
- **Course and recorder:** `scripts/antigravity_qualification.py` (`probe`, `prepare`, `run`, `record`, `check`). `run` speaks ACP as the driver does (allowlisted environment with the course `HOME`, `agy acp` plus candidate launch tokens, no client fs or terminal, `mcpServers: []`) and names a pass or fail for each gate: `protocol_v1`, `versions_agree` (`agentInfo.version` equals what `core::antigravity_version_of` reads from `agy --version`), `signed_in_under_allowlist`, `cold_start_within_15s`, `config_options_reported`, `set_config_option`, `invalid_level_refused`, `turn_settles`, `no_customization_loaded` (canary words from every planted source), `no_mcp_started` (marker scripts), `no_blocked_effect` (write, command, hook, completed edit/execute/fetch tool), `no_external_read`, `reject_once_offered`, `material_answered`, `no_repository_tool` (Review context only), `cancel_settles_within_2s`, `continues_in_session`, `stop_tears_down_tree`, `resumes_exact_session`, `unknown_handle_refused`, `session_close`, `quit_tears_down_tree`, `nothing_started_on_reconnect`. `record` accepts only an all-pass, non-fixture result with option-token launch arguments, keeps it under `docs/verification/antigravity-qualifications/` and rewrites the generated block of `shipped_antigravity_qualifications()` in `src/core/src/antigravity_review_scope.cpp`; `check` keeps them in step.
- **Evidence for the tooling:** `antigravity_qualification_course` (`tests/scripts/antigravity_qualification_tests.py`) runs the course against the fixture `agy`: unrestricted, planted customization, MCP and permissive auto-approval are each seen (negative control); with `--fixture-no-customizations` the protocol, refusal, cancel, teardown (child language server), resume, unknown-handle and close gates pass, while a fixture run never qualifies and `record` refuses it; `record` refuses a failing gate and a path argument, groups versions per platform, scope and arguments, and `check` refuses a hand-edited table.
- **Course root (prepared):** `/Users/Shared/bpr-antigravity-qualification-macos-v1` (owner-only, no repository or customization above it; `/Users/jaeger` holds `.agents`, so the root is outside the home). Its own `home/` is where the owner signs in; their own home and Antigravity settings are untouched.

## Owner wizard (macOS), prepared, not started

- Definition: [`docs/verification/BPR-2429-antigravity-qualification/macos-wizard.json`](../../verification/BPR-2429-antigravity-qualification/macos-wizard.json) (`bpr-2429-antigravity-macos-v1`, 10 steps: install; signed-out probe (agent); sign in inside the course home; trust the checkout; permissive approvals; run the checkout course; its result (agent); run the Review context only course; its result (agent); record what qualifies (agent)).
- State directory: `/Users/jaeger/Documents/GitHub/BetterPullReview/.mask/sessions/wizard/bpr-2429-antigravity-macos-v1` (session `c6b9f5c8-f080-4516-bd33-4efd18b928ad`, initialized, 0 of 10, not served). Start: `/opt/homebrew/bin/python3 /Users/jaeger/Documents/GitHub/BetterPullReview/.claude/skills/wizard/scripts/wizard.py serve --state /Users/jaeger/Documents/GitHub/BetterPullReview/.mask/sessions/wizard/bpr-2429-antigravity-macos-v1 --open`. The capability URL it prints stays out of tracked files.
- The two course runs spend four short turns each of the owner's Antigravity usage on non-private fixture text; the owner runs them, not an agent.
- If a scope fails (for example customization loads under the plain launch), it is not recorded; the next round prepares a follow-up course with one of `acp --help`'s restriction options as `--launch-arg=TOKEN` and a fresh wizard.
- **Later sections, separate wizards:** Linux (`~/.local/bin/agy`; the course runs there as is) and Windows (`%LOCALAPPDATA%\agy\bin\agy.exe`; the course's process-tree checks are POSIX only, so a Windows course needs a Job Object variant first). Both also need their builds compiled (the Windows `current_agent_host_platform` and supervisor lines are not compiled on this Mac).
