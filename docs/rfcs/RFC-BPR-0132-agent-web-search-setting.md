---
id: "RFC-BPR-0132"
title: "Web search is a per-agent setting the reviewer chooses"
status: "In Progress"
metadata: {"origin":"Owner, 2026-11-30, after RFC-BPR-0131 blocked Antigravity's search: 'I do wonder though if a web search should be an option rather than strictly disabled, for all models, i can imagine it being useful in a code review to research something'","inspected_revision":"791ac091b","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"baseline":"0c53b2089343ea62949c39b0f5e173dcc34c2363","mandate":"owner, 2026-11-30: \"/implement-rfc Implement the RFC at .../docs/rfcs/drafts/RFC-DRAFT-0001-agent-web-search-setting.md.\"; no amendments"}
depends_on: ["RFC-BPR-0104", "RFC-BPR-0107", "RFC-BPR-0131"]
---

# Web search is a per-agent setting the reviewer chooses

## Problem and grounded current behavior

Whether a review agent can search the web today depends on which agent it is
and which run it is, and the reviewer can't see or choose it.

- **Read-only runs** (tour drafting and other `ReadOnlyTools` launches) turn
  search off for both programs:
  - Claude gets `--disallowedTools … WebFetch,WebSearch …`
    ([agent_launch.hpp](../../src/application/include/bpr/application/agent_launch.hpp),
    `claude_read_only_restrictions`).
  - Codex gets `-c tools.web_search=false`
    ([agent_launch.cpp](../../src/application/src/agent_launch.cpp), the
    `codex_app_server` and `codex_jsonl_exec` branches).
- **Ordinary review chats with Claude Code or Codex** pass nothing about web
  tools. The agent's own configuration decides, so whether it searches or
  fetches pages depends on settings BetterPullReview neither reads nor shows.
- **Antigravity CLI** never searches. RFC-BPR-0131 found that 1.5.20's
  `search_web` ignores every permission rule. The owner decided on 2026-11-30
  that search is a blocked network operation, so reviews launch with
  `--agent=bpr-review`, an agent file whose tool list leaves search out
  (`src/core/include/bpr/core/antigravity_review_scope.hpp` on the
  RFC-BPR-0131 lane).
  Every qualification record is made under that file.

Searching can help a review: looking up an API's documented behaviour, a CVE,
or a library's changelog. It also sends query text written from the review's
private code to the search provider. MCP servers had the same "the agent's own
settings decide" gap, and RFC-BPR-0104's 2026-11-12 amendment closed it with a
per-agent **MCP servers** setting that is off by default. This RFC does the
same for web access.

## Proposed behavior and boundaries

### The setting

Each agent entry gets a **Web search** setting, next to **MCP servers** in
**Settings › Agents & context**. It has three values:

- **Off:** the agent has no web search and no web fetch.
- **Search only:** the agent may run web searches. Fetching arbitrary pages
  stays off.
- **Use the agent's own configuration:** BetterPullReview passes nothing about
  web tools, which is today's behaviour for Claude and Codex chats.

**Defaults (owner, 2026-11-30: "Keep own settings").** A new agent starts
with **Off**. A Claude Code or Codex entry carried over from an older version
gets **Use the agent's own configuration**, so nothing changes for an existing
reviewer. A carried-over Antigravity CLI entry gets **Off**, which is what it
does today.

### What each value gives each agent

| Program | Off | Search only | Use the agent's own configuration |
|---|---|---|---|
| Claude Code | `--disallowedTools WebSearch,WebFetch` | `WebSearch` allowed, `WebFetch` disallowed | nothing passed |
| Codex | `-c tools.web_search=false -c web_search="disabled"` | not offered (Codex's `web_search` tool bundles `open_page` page fetches) | nothing passed |
| Antigravity CLI | `--agent=bpr-review` (as now) | a second BPR agent file (`--agent=bpr-review-search`) whose tool list adds `search_web` only | not offered |

- **Antigravity, own configuration:** this value is not offered, because
  RFC-BPR-0131 requires BPR's own settings folder and agent file, so the
  user's configuration never applies.
- **Antigravity, Search only:** the second agent file is a separate launch
  argument, so it needs its own qualification record per platform and version.
  Until one exists, choosing it refuses the review the same way an unqualified
  platform does today.
- **Codex, Search only (established 2026-11-30 against Codex CLI 0.167.0):**
  Codex's generated app-server schema (`WebSearchAction`) shows that OpenAI's
  native Responses `web_search` tool includes `search`, `openPage` (fetching an
  arbitrary URL) and `findInPage` under a single toggle, with no config option
  to allow `search` while blocking `openPage`. Per the rule above ("Search only
  must not enable a fetch. If Codex cannot separate the two, Codex offers only
  Off and own configuration"), Codex offers only **Off** and **Use the agent's
  own configuration**. In addition, Codex 0.167.0's `config/read` established
  that `-c tools.web_search=false` alone does not override a top-level
  `web_search = "live"` in `~/.codex/config.toml`; Off passes both
  `-c tools.web_search=false` and `-c web_search="disabled"` (and the matching
  `config` entries on app-server `thread/start` and `thread/resume`).

### Where the setting applies

- **Conversations** (the Agent tab and side chats) follow the setting.
- **Read-only and one-off runs** keep web search off whatever the setting says:
  tour drafting, Enhance, and fresh one-off runs. This is the same rule
  RFC-BPR-0104 keeps for MCP servers.
- **A pull request's own agent settings** never load, as now. A checkout
  cannot turn search on.

### Saying it

- **Agent tab:** the scope line shown before the first send (RFC-BPR-0131) and
  the footer picker's tooltip both say when web search is on for the agent.
  Own configuration is described as "the agent's own settings decide".
- **Turn activity:** each search appears in the turn's tool activity with its
  query, like any other tool, so the reviewer can see what left the machine.
- **Profile Settings:** the setting is exported and imported with the agent
  (RFC-BPR-0107). An older importer ignores it, and so applies its own
  behaviour for that version.

### Boundaries

- **No web fetch except through own configuration.** No value turns on fetching
  arbitrary pages for Claude or Antigravity, apart from **Use the agent's own
  configuration**. Fetching would be a later, separate decision.
- **Off still means Off.** With search on, every other RFC-BPR-0131 and
  RFC-BPR-0104 restriction stays unchanged: writes, commands, outside reads,
  MCP and customization.
- **No per-turn approval.** Each run takes the setting as it stands when the
  turn starts.

### Amendment (2026-12-03, [RFC-BPR-0134](RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md)): the web search expectation is checked

The argument checks gain the web search expectation this RFC left to the
builder ([[BPR-2479]]). Every launch is rendered from the entry's launch
profile and checked: for an effective Off the rendered list denies search and
fetch (Claude) or carries both overrides (Codex) with nothing later undoing
them, and for Search only it denies fetch. A reviewer's own argument in a
profile that allows a web tool or turns Codex's search on is refused at save;
one that only tightens is accepted. The table of what each value writes is
unchanged.

## Acceptance criteria

- **AC01:** For Claude Code and Codex, each of the offered values produces the
  launch described above for a conversation, observed in the launch arguments.
  A read-only, Enhance or one-off run has web search off under every value.
- **AC02:** With **Off**, a Claude Code or Codex conversation asked to search
  the web reports that it cannot, and no search tool call completes. With
  **Search only**, a search completes and appears in tool activity with its
  query, and a page fetch does not complete.
- **AC03:** Antigravity CLI offers **Off** and **Search only**, never own
  configuration. **Search only** launches with the search agent file only where
  a qualification record names it, and otherwise refuses before sending
  anything. Off keeps the existing records valid.
- **AC04:** The Agent tab's scope line and the footer tooltip name the current
  web search value before the first send.
- **AC05:** After the migration, existing Claude Code and Codex entries hold
  **Use the agent's own configuration**, existing Antigravity entries hold
  **Off**, and a newly added agent starts with **Off**. Their other settings
  are unchanged. Profile Settings round-trips
  the value, and an older importer skips only the unknown field.
- **AC06:** The Settings guide, the security overview and the agent boundary
  document describe the setting, its defaults and what each value leaves
  possible.
