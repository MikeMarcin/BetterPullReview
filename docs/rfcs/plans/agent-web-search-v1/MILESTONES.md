# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **agent-web-search-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## web-search-core-and-storage

Core vocabulary, per-protocol options, SQLite migration, and Profile Settings sharing carry the Web search setting cleanly with exact defaults.

**Work:** `BPR-2436`

**Prerequisites:** None

**Completion:**

- core::agent_web_search (off, search_only, own) exists with stable names, parser, per-protocol availability (Claude: all three; Codex: off and own; Antigravity: off and search_only), effective run-path resolution (fresh/read-only always off), and migration defaults.
- SQLite stores web_search in agent_entry_web_search, migrates existing Claude Code and Codex entries to own and existing Antigravity entries to off without disturbing other settings, and starts newly added agents with off.
- Profile Settings export/import round-trips web_search (agent_field::web_search), and an older importer skips only the unknown field.

**Boundary:** Core, SQLite store, and Profile Settings serialization/tests.

## web-search-launch-and-activity

Claude Code, Codex, and Antigravity CLI launches enforce each offered Web search value, turn activity reports search queries, and Antigravity Search only requires its own qualification record.

**Work:** `BPR-2437`

**Prerequisites:** web-search-core-and-storage

**Completion:**

- Claude Code conversations emit --disallowedTools WebSearch,WebFetch for Off, --allowedTools WebSearch and --disallowedTools WebFetch for Search only, and no web flags for own; read-only/Enhance/one-off runs always keep web search off.
- Codex conversations emit -c tools.web_search=false and -c web_search="disabled" (plus matching app-server thread config) for Off and no web flags for own; read-only/Enhance/one-off runs always keep web search off.
- Antigravity CLI writes bpr-review-search (tools: [read_file, search_web]) beside bpr-review, launches with --agent=bpr-review-search only where a qualification record names it, refuses before sending otherwise, and keeps existing Off records valid.
- Turn activity decodes WebSearch, Codex webSearch/web_search, and Antigravity search_web queries; live AC02 probes confirm Claude/Codex Off refusal and Claude Search only query completion with WebFetch blocked.

**Boundary:** Application launch/protocol decoding, invocation host, Antigravity scope/qualification gating, and live AC02 verification.

## web-search-ui-and-docs

Settings › Agents & context exposes the per-agent Web search control, the Agent tab scope line and footer tooltip name the current value before the first send, documentation reflects the setting, and RFC-BPR-0132 closes on full evidence.

**Work:** `BPR-2438`, `BPR-2439`

**Prerequisites:** web-search-launch-and-activity

**Completion:**

- Agent entry dialog shows Web search next to MCP servers with the protocol's offered options, and Profile Settings dialogs show web_search diffs.
- Agent tab scope line (agentReviewScope) and footer picker tooltip name the current web search value before the first send, describing own as 'the agent's own settings decide'.
- Settings guide, security overview, and agent boundary document describe the setting, defaults, and boundaries; documentation gate and all focused tests pass.

**Boundary:** Qt adapter, app composition wiring, documentation, and closeout verification.
