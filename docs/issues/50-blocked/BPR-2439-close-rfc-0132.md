---
schema: "implement-rfc.card.v1"
id: "BPR-2439"
title: "Verify and close RFC-BPR-0132"
status: "Blocked"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2436","BPR-2437","BPR-2438"]
closeout_for: ["RFC-BPR-0132"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-ui-and-docs","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md"}
blocked_by: "rfc-bpr-0131-closeout"
---

# BPR-2439: Verify and close RFC-BPR-0132

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-ui-and-docs` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

RFC base: `0c53b2089343ea62949c39b0f5e173dcc34c2363`.

## Closeout checklist

| Criterion | Check | Result | Revision |
|---|---|---|---|
| **AC01:** For Claude Code and Codex, each of the offered values produces the launch described above for a conversation, observed in the launch arguments. A read-only, Enhance or one-off run has web search off under every value. | `application_agent_launch`, `application_agent_launch_policy`, `qt_agent_launch_canary` | Pass | `7f5965201` |
| **AC02:** With **Off**, a Claude Code or Codex conversation asked to search the web reports that it cannot, and no search tool call completes. With **Search only**, a search completes and appears in tool activity with its query, and a page fetch does not complete. | Live probes on Claude Code 2.1.319 (Off & Search only) and Codex 0.167.0 (Off & `--strict-config --print-startup-config` for `features.apps=false`); `application_agent_launch`, `application_antigravity_acp_decoder` | Pass | `7f5965201` |
| **AC03:** Antigravity CLI offers **Off** and **Search only**, never own configuration. **Search only** launches with the search agent file only where a qualification record names it, and otherwise refuses before sending anything. Off keeps the existing records valid. | `core_antigravity_agent`, `application_agent_invocation_host`, `qt_agent_antigravity_fixture`, `application_fixture_agent_guard_public_path`, `application_agent_antigravity_setup_public_path`, `antigravity_qualification_course` (`scripts/antigravity_qualification.py check`: `kept: 2, ok: true`) | Pass | `7f5965201` |
| **AC04:** The Agent tab's scope line and the footer tooltip name the current web search value before the first send. | `qt_agent_setup_view`, `qt_agent_footer`, `qt_composed_github_scale_100` | Pass | `c9cea3005` |
| **AC05:** After the migration, existing Claude Code and Codex entries hold **Use the agent's own configuration**, existing Antigravity entries hold **Off**, and a newly added agent starts with **Off**. Their other settings are unchanged. Profile Settings round-trips the value, and an older importer skips only the unknown field. | `core_agent_configuration`, `core_agent_setup`, `sqlite_agent_setup_storage` | Pass | `bd7be7f51` |
| **AC06:** The Settings guide, the security overview and the agent boundary document describe the setting, its defaults and what each value leaves possible. | `docs/development/settings.md`, `docs/security/corporate-security-overview.md`, `docs/architecture/ai-agent-boundary.md`; `scripts/verify_documentation.py` (`DOCUMENTATION_OK`), `tests/scripts/verify_documentation_tests.py` (88/88 OK) | Pass | `c9cea3005` |

## Checkpoint

- 2026-11-30: All implementation cards (`BPR-2436`, `BPR-2437`, `BPR-2438`) finished on branch `agy/rfc-bpr-0132-agent-web-search-setting` (worktree `.claude/worktrees/agent-web-search-0132`) and verified across all six acceptance criteria (AC01–AC06).
- Verification passes: `coding-format-check` (2,521 files, clang-format 22.1.8), `architecture_boundaries`, `core-only` build (1,331/1,331 targets) + 214/214 functional `core_*`/`sqlite_agent*`/`application_agent*`/`application_antigravity*` tests, `qt_agent_setup_view`, `qt_agent_footer`, `qt_agent_launch_canary`, `qt_agent_antigravity_fixture`, `qt_composed_github_scale_100`, `application_fixture_agent_guard_public_path`, `application_agent_antigravity_setup_public_path`, `antigravity_qualification_course`, `scripts/verify_documentation.py` (`DOCUMENTATION_OK`), and `tests/scripts/verify_documentation_tests.py` (88/88 OK).
- Blocked on `rfc-bpr-0131-closeout`: `RFC-BPR-0132` depends on `RFC-BPR-0131` (`claude/antigravity-cli-agent-afec81`, still `In Progress` pending `BPR-2430`/`BPR-2432`). Once `RFC-BPR-0131` closes and this lane integrates to `main`, close `BPR-2439` and mark `RFC-BPR-0132` `Auto-Verified`.
- Pre-existing findings outside RFC-BPR-0132 scope noted for the owner:
  1. `core_dependency_boundary` fails on pre-existing `// BEGIN RECORDED QUALIFICATIONS` / `// END RECORDED QUALIFICATIONS` comments introduced in `RFC-BPR-0131` (`src/core/src/antigravity_review_scope.cpp`), because `VerifyCoreBoundary.cmake`'s `Q[A-Z]` pattern matches `QUALIFICATIONS`.
  2. On Codex CLI 0.167.0, `-c mcp_servers={}` merges into `~/.codex/config.toml`'s `[mcp_servers]` instead of clearing it (pre-existing RFC-BPR-0104 behaviour).
