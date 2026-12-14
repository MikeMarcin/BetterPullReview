# RFC-BPR-0143 verification

**Superseded (2026-12-10, [[BPR-2606]]).** Check tools were removed on the owner's call; this record describes what was built and verified before the removal, not current behaviour. The rows it names (`core_check_tools`, the check-tools tests of `application_agent_launch_policy`, `qt_agent_setup_view` and `sqlite_agent_setup_storage`, and the check-tools course of `application_check_failure_public_path`) are deleted or replaced; [[BPR-2606]] records their replacements.

Pack `babysit-pr-v1`, card [[BPR-2565]]. Frontend-design was loaded before
the Qt work. Debug timings are nongating; nothing below is a timing claim.

## What was established

The card asks to establish, not assume, how each protocol limits a launch to
named servers or tools of the agent's own configuration. Both were run on a
scratch configuration with stub MCP servers (no credential; the model API
unreachable, so nothing past the start report was spent).

- **Claude Code 2.1.319** can. `--settings` with
  `"allowedMcpServers":[{"serverName":"teamcity"}]` starts only that server.
  `--agents '{"bpr-check-tools":{…,"tools":["mcp__teamcity__get_build_log"]}}'`
  with `--agent bpr-check-tools` gives exactly the listed tools and no
  built-in; a whole-server rule `mcp__teamcity` gives all of that server's
  tools. A deny rule wins over an allow; `--tools` does not filter MCP
  tools. The start report (`system/init`) lists `tools` and `mcp_servers`
  with each server's status before the model is asked.
- **The owner's launcher wrapper** can drop or replace arguments. When only
  the last `--settings` counts or `--agent` is dropped, the start report
  shows the other servers or tools, so the read-back stops the run (AC05).
  A custom agent gets no writing settings from BPR, so its launcher's other
  servers may start; they are given no tool.
- **Codex 0.167.0** cannot without BPR reading definitions: `exec --json`
  reports no servers or tools at its start; the App Server's
  `mcpServer/startupStatus/updated` gives names only, and
  `mcpServerStatus/list` starts every server and exposes its address.
  Per-server `enabled_tools` and `enabled` need the server names and tool
  names in Codex's own configuration, which BPR does not read. Codex,
  Antigravity CLI and the plain-text harness therefore have no Check tools
  setting, and the dialog says why.

## What was built

- **Core** (`bpr/core/check_tools.hpp`): a name is a server or
  `server/tool` of letters, digits, `-` and `_` (at most 16, 64 bytes a
  part, no duplicates, no tool of a server already named whole);
  `check_tools_for` gives names only to a check question's first answer
  (`assistance_first_answer` with `ask_about_check`) on Claude's stream JSON;
  the Claude restrictions (`--tools ""`, a deny list of shell, editing, web
  and agents, `--allowedTools` rules, the `bpr-check-tools` agent, user
  setting sources, no slash commands, no session persistence) and the
  `allowedMcpServers` settings; the brief's statement; and the read-back of
  the start report. `agent_entry::CheckTools`, refused on a protocol that
  cannot carry it (`invalid_check_tools`). Exported as `check_tools`, names
  only, left out when empty.
- **Storage**: `agent_entry_check_tools` (one row per agent with names,
  bound to its identity); a profile from before it reads back empty.
- **Launch**: `build_agent_launch` refuses check tools on any other run or
  protocol; with them the tool-free restrictions give way to exactly the
  named tools, no MCP definition is passed, and the request gains a
  `check_tools` field. The decoder reads the start report back: a tool not
  named stops the run (relaxed checks too); a server started but not named
  stops it under strict checks and is named under relaxed ones; a named
  server absent or not connected is a harness warning and the run goes on; a
  use of a tool not named stops it.
- **Qt**: Launch Options › The agent's own tools gains **Check tools**
  (`agentEntryCheckTools`) with its warning, or, on Codex and the others, the
  reason in place of the field.
- **Fixture agent**: its own configuration (`teamcity`, `other`, `leaky`);
  it starts the servers the settings allow and lists the tools the agent
  names, except `leaky`, which stands for a launcher that drops the limit.

## Criteria

| Criterion | Evidence | Result |
|---|---|---|
| AC01 | `qt_agent_setup_view` (`test_check_tools_setting`): in The agent's own tools on Launch Options, empty for a new agent, warning shown, names kept, an address refused, absent with the reason on Codex. `sqlite_agent_setup_storage`: empty for a carried-over agent, read back after a restart, Codex refused at save, a reused slot's row applies to none. `core_check_tools` (`the_export_carries_names_only`): names only, no server definition, empty left out | pass |
| AC02 | `application_agent_launch_policy` (`test_a_check_question_runs_with_exactly_its_check_tools`): no name gives `--tools ""`, deny `*`, the empty strict MCP configuration and nothing about tools, identical under Off and own configuration | pass |
| AC03 | Same test: one server gives `--allowedTools mcp__teamcity` through the `bpr-check-tools` agent, a deny list of shell, web and editing, no MCP definition and `allowedMcpServers` naming only it, identical under either MCP value; one tool gives only that tool | pass |
| AC04 (amended 2026-12-10, [[BPR-2604]]) | `core_check_tools` (`only_the_check_question_carries_them`): every other run path and entry point gets no names, and MCP servers alone decides every run; (`a_conversation_continued_from_a_check_answer_carries_them`): an Agent tab turn carries the names only when core marked its conversation as continued from a check answer; another or a new conversation, Ask more on another answer and every other path get none. `application_agent_launch_policy`: refused on another conversation path, a read-only run and another first answer | pass |
| AC05 | `application_agent_launch_policy` (`test_a_check_tools_start_report_is_read_back`): an extra tool or built-in stops the run at the start report; an unnamed server stops it under strict checks and is named under relaxed; an absent server is a warning and the run answers; a use of an unnamed tool stops it. `application_check_failure_public_path`: `jenkins` absent is in the turn's warnings and answered; `leaky/read_log` stops the run with no answer | pass |
| AC06 | `core_check_tools`, `application_agent_launch_policy`: the request's `check_tools` field says what the tools are for and that their results are quoted data. Course: with `teamcity/get_build_log` the fixture agent reads build 88's log through it and the answer cites it; with `jenkins` absent the answer says what it could not read | pass |
| AC07 | Course: the account's GitHub reads do not move across the three questions. BPR passes no server definition (`--mcp-config` absent), no credential and no address; core and storage hold names only | pass |
| AC08 | Frozen build `bpr-2565-check-tools-v001` (`scripts/freeze_attended_build.py freeze --name bpr-2565-check-tools-v001 --fixture check-failure-v1 --open-pull-request`): exit 0, `CHECK_OK (first head): ATTENDED_PULL_REQUEST_OPENED`, `CHECK_OK fixture agent`, no real agent program started. Root `/Users/jaeger/bpr-2565-check-tools-v001.0ih0k31q`, executable sha256 `a6a240cb6aaf3e3bc44d21ae2bfcb0ede5c9e2ba1ba0d63bc4311a0378c5f487`. Session line: Frozen from 085a6d2ae527 “BPR-2565: record RFC-BPR-0143's verification” (2026-12-09T15:45:07-08:00), HEAD of worktree-agent-a95e7a2e604c81ad4 at freeze. Owner accepted the field and an answer that read build 88's log in attended session `2d1c5af48444aeb7841f14035f14d7a3`; the warning, rejected there, was reworked in `417af19e2` and accepted in session `e5ef42388bc4d3a1eb6e80d78c941935` (2026-12-10) | pass |
| AC09 ([[BPR-2604]]) | `core_check_tools` (`a_conversation_continued_from_a_check_answer_carries_them`, `a_continued_turn_keeps_the_agent_tabs_own_tools`). `application_agent_launch_policy` (`test_a_continued_turn_carries_the_check_tools`): no name leaves the turn as it was under Off and own configuration; one server gives `bpr-check-tools-turn` with the Agent tab's built-ins and `mcp__teamcity`, the rule in `--allowedTools`, `--settings` naming only that server, `--setting-sources user`, no MCP configuration, no `--no-session-persistence`, identical under either MCP value; one tool gives only that tool; Codex refused; the decoder accepts built-ins, stops on an unnamed MCP tool or server, records an absent one, stops on a use of an unnamed MCP tool. `qt_babysitting_preparation_widgets` (`test_prepared_ask_more`): a prepared check answer's Ask more says it is one, What changed's does not. `application_check_failure_public_path`: Ask more is offered on the check's answer and takes its chip away; the typed question after it carries the earlier question and answer and reads build 88's log through `teamcity/get_build_log`; the conversation's next turn reads it again without the seed; with `leaky/read_log` the next turn stops at its start report with no answer; also under `--jitter-seed 2604 --time-scale 3 --contend 2` | pass |

## Settled with the owner

- **Ask more**: the owner chose an Agent tab turn with the check tools
  added (session `2d1c5af48444aeb7841f14035f14d7a3`), carded as [[BPR-2604]],
  which amended AC04 for that case and added AC09 before it was built (see
  below).

## Ask more on a check answer ([[BPR-2604]])

What was established, against Claude Code 2.1.319 on a scratch
configuration (`CLAUDE_CONFIG_DIR` and `HOME` in a scratch folder, two stub
stdio servers `teamcity` and `other` each with `get_build_log` and
`start_build`, a placeholder key and an unreachable or capturing local API,
so nothing was spent), reading each launch's `system/init` frame:

- `--settings '{"allowedMcpServers":[{"serverName":"teamcity"}]}'` on an
  otherwise unrestricted launch starts only `teamcity`, and its two tools
  join every built-in.
- A deny rule cannot leave one tool of a server: `--disallowedTools
  mcp__teamcity__*` with `--allowedTools mcp__teamcity__get_build_log`, and
  the same as `permissions` settings, remove both (deny wins), and the
  sibling's name is not known to BPR. `--tools` does not filter MCP tools.
- A selected agent whose `tools` lists built-ins and
  `mcp__teamcity__get_build_log` gives exactly those; a name Claude does not
  have (`Glob`, `Grep`, `NoSuchTool` in 2.1.319) is ignored. A tool list of
  `*` gives everything.
- The selected agent's `prompt` takes the place of Claude Code's own system
  prompt; `--append-system-prompt` still follows it (captured request).
- Under `--setting-sources user` a checkout's `.mcp.json` server (one named
  like a check tool among them) does not start; the start report gives each
  server's `source`.

So a turn of the conversation Ask more on a check answer opened or continued
selects `bpr-check-tools-turn`, whose tools are the Agent tab's built-ins
(`claude_check_tools_turn_builtins`, without helpers or tool search, which
would reach the server's other tools) and the names' rules; the rules join
the turn's allow list, `--settings` names only the check servers, only the
user's settings are read, and no empty MCP configuration is passed, under
either value of MCP servers. The trade: such a turn runs under that agent's
prompt instead of Claude Code's own; the Agent tab's instructions still
follow it. Codex and the others have no Check tools, so their turns are as
before.

What was built: core `decide_check_tools_turn` (the turn that consumes a
check answer's Ask more seed carries the tools and marks its conversation;
a later turn carries them only in that conversation), `note_ask_more`,
`settle_check_tools_turn` (a new conversation is learned from its result),
and `check_tools_for` for `agent_tab` with that decision;
`build_agent_launch` admits names on an Agent tab turn on Claude and adds
the above; the decoder reads a turn's start report with built-ins as the
tab's own (an unnamed MCP tool stops it, an unnamed server stops it under
strict checks, an absent named server is a warning) and stops on a use of
an unnamed MCP tool; the request's `check_tools` field says what the tools
are for and that their results are quoted data. In Qt a pressed check
answer now offers Ask more, and Ask more says whether the answer was a
check's (a prepared `check_failure` answer is); the app takes the check's
chip away so the next question is the conversation's.
- P18 is still Proposed in the decision record; this was built as assigned.

## Closeout ([[BPR-2566]])

On the lane at `593abc37b` (source equal to main at `ef8571d0a`), macOS
`build/dev`: the dev build and 15 focused tests passed (the list is on
the card), and `verify_documentation.py` printed `DOCUMENTATION_OK`.
Amendment A7 is reconciled in RFC-BPR-0104 and RFC-BPR-0119.

## Runs

All on macOS, `build/dev` (Debug, tests on).

- `core_check_tools`, `core_agent_entry`, `core_agent_configuration`,
  `core_agent_grant`, `core_antigravity_agent`, `core_launch_profile`,
  `application_agent_launch_policy`, `application_agent_launch`,
  `application_agent_helper_turn`, `application_writing_delivery`,
  `application_antigravity_acp_decoder`,
  `application_agent_program_resolution`, `sqlite_agent_setup_storage`,
  `qt_agent_setup_view`, `application_check_failure_public_path`: 15 passed.
- `application_review_round_trip_composition_contract` (production manifest
  pin resealed, the other two unchanged), `architecture_boundaries`,
  `test_waits_contract`, `command_correctness_registry_contract`: passed.
- `coding-format-check` (clang-format 22.1.8): passed.
  `verify_documentation.py`: `DOCUMENTATION_OK`.

[[BPR-2604]], on macOS `build/dev` (Debug, tests on), over `8bf8b2ca8`:
`core_check_tools`, `application_agent_launch_policy`,
`application_agent_launch`, `qt_babysitting_preparation_widgets`,
`application_check_failure_public_path` (and once under
`run_test_suite.py --jitter-seed 2604 --time-scale 3 --contend 2`),
`application_returning_review_latest_public_path`,
`application_returning_review_addressed_public_path`,
`application_babysat_preparation_public_path`,
`application_review_round_trip_composition_contract` (production manifest
pin resealed), `architecture_boundaries`, `core_boundary_contract`,
`test_waits_contract`: passed. `coding-format-check` (clang-format 22.1.8):
passed. `verify_documentation.py`: `DOCUMENTATION_OK`.
