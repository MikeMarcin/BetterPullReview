---
schema: "implement-rfc.card.v1"
id: "BPR-2426"
title: "Antigravity CLI in setup, discovery and Check"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2424"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2422--BPR-2430--6caef5db6322.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-setup","origin":"imported 2026-11-29 from the owner's draft RFC-DRAFT-0001 (Antigravity CLI agent); the draft defined no cards, they were cut at import","criteria":["AC01","AC09"]}
---

# BPR-2426: Antigravity CLI in setup, discovery and Check

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-setup` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md).

## Scope

Offer Antigravity CLI in first-run Agent setup, Settings › Agents & context, the Agent menu and the footer picker after Claude Code and Codex. Discover by file metadata: saved absolute path, `PATH`, then `~/.local/bin/agy` (macOS, Linux) or `%LOCALAPPDATA%\agy\bin\agy.exe` (Windows, falling back to `%USERPROFILE%\AppData\Local`), extending `usual_*_folders` and `locate_agent_program`. Install Antigravity CLI opens the official instructions. Check runs the version command and a bounded `initialize`/`session/new` in an empty BPR-owned directory under review's startup restrictions, closes the session when advertised, sends no prompt, and reports session-ready, signed-out (sign in with `agy` or `agy acp --login`), unsupported version, failed startup and protocol errors separately with redacted diagnostics, within the 15-second bound; an authenticated session's model options populate the catalog.

## Acceptance

- **AC01:** On macOS and Linux, setup discovers a supported Antigravity install without an interactive shell's PATH. Check starts no model turn, closes its probe session when supported, and distinguishes session-ready, signed-out and incompatible responses.
- **AC09:** Windows discovers the official `agy.exe` under `%LOCALAPPDATA%\agy\bin` with a minimal PATH. Check and review start the validated executable under the existing Windows supervisor.
