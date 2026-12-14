---
schema: "implement-rfc.card.v1"
id: "BPR-2606"
title: "Remove the check tools: check questions and Ask more launch the agent like any Agent tab turn"
status: "Done"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2604"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"simplification","origin":"owner, 2026-12-10: \"if we can't do it easily, reliably, and cheaply then just let the agent launch normally. The only reason we were trying to disable MCP is for cost.\" Chose: remove check tools; keep the MCP servers setting","related_cards":["BPR-2604","BPR-2565"]}
acceptance: [{"criterion":"AC1. The Check tools field (BPR-2565) is gone from agent setup and Babysitting options; stored values are dropped on read without error.","outcome":"pass","revision":"ec9d246c4","evidence":{"kind":"command","detail":"qt_agent_setup_view: Launch Options has no agentEntryCheckToolsRow or agentEntryCheckTools and keeps MCP servers. core_babysitting_preparation: the Babysitting statement names no check tools. sqlite_agent_setup_storage: a profile holding an earlier build's agent_entry_check_tools rows loads its agents unchanged, the table is dropped, and the list still saves. core_agent_configuration: an exported file with check_tools reads without a problem and an export never writes it. All pass on the dev preset over 39cfb9d2b."}},{"criterion":"AC2. A check question and Ask more on a check answer launch the agent exactly like an ordinary Agent tab turn: Claude Code's own system prompt, no bpr-check-tools-turn agent, the MCP servers setting decides whether the agent's own servers load. Ask more on a check answer stays offered.","outcome":"pass","revision":"ec9d246c4","evidence":{"kind":"command","detail":"application_agent_launch_policy (test_a_check_question_and_its_ask_more_launch_as_any_turn): the check question's first answer under Off and own configuration has no --agent/--agents/--system-prompt, the instructions appended to Claude Code's own prompt, no tools and MCP off (RFC-BPR-0119's fresh call); the Agent tab turn Ask more continues has no --agent/--agents/--system-prompt, strict empty MCP under Off and no MCP arguments under own configuration, and nothing about check tools in its request. application_check_failure_public_path: Ask more is offered on the pull request's check answer, takes the check chip away, and the typed question after it is answered as an Agent tab turn (not ask_about_check); also under --jitter-seed 2606 --time-scale 3 --contend 2."}},{"criterion":"AC3. Code, tests and docs that only served check tools are removed (core check_tools, the launch agent, the unnamed-tool stop, the warning text); RFC-BPR-0143 is amended (withdrawn or marked superseded with the owner's words), and settings/product-contract docs no longer mention check tools.","outcome":"pass","revision":"ec9d246c4","evidence":{"kind":"observation","detail":"Deleted src/core check_tools.hpp/.cpp and core_check_tools; removed CheckTools from agent_entry, portable agent, invocation request, launch options/request, decoder (limit_to_check_tools, read_check_tools_init, the unnamed-tool stops), babysitting launch, fixture access and the fixture agent's MCP configuration; the Check tools row, caution mark and warning text are gone. grep for check_tool/CheckTools in src finds only the agent setup store's DROP TABLE. RFC-BPR-0143 opens with a Withdrawn (superseded) section quoting the owner; RFC-BPR-0104, 0119 and 0141 (AC11, mirrored on BPR-2564) are amended; docs/verification/RFC-BPR-0143.md is marked superseded. docs/architecture and docs/user never mentioned check tools. Documentation gate DOCUMENTATION_OK; verify_documentation_tests 88 OK."}},{"criterion":"AC4. application_check_failure_public_path, application_agent_launch_policy, application_agent_launch, application_review_round_trip_composition_contract (resealed if needed), architecture_boundaries, core-only and the documentation gate pass.","outcome":"pass","revision":"09837e809","evidence":{"kind":"command","detail":"Dev preset over 39cfb9d2b (latest main): application_check_failure_public_path (also under --jitter-seed 2606 --time-scale 3 --contend 2), application_agent_launch_policy, application_agent_launch, application_review_round_trip_composition_contract (production app manifest resealed in 09837e809), architecture_boundaries, architecture_boundary_contract, core_boundary_contract, documentation_structure and the AC1/AC2 rows pass. core-only over 95de9839d (the code commit before the last rebase): 445/448 pass; the three others fail without this change and touch nothing here (documentation_structure on another branch's NEXT_ID high water, since cleared by the rebase; command_correctness_registry_contract and qualification_case_inventory_contract on main's stale tests/workbench_case_inventory.json source_sha256). Documentation gate DOCUMENTATION_OK; verify_documentation_tests 88 OK."}}]
---

# BPR-2606: Remove the check tools

The owner, 2026-12-10, on BPR-2604's trade-off (a limited agent replaced
Claude Code's own system prompt): "if we can't do it easily, reliably, and
cheaply then just let the agent launch normally. The only reason we were
trying to disable MCP is for cost." Asked how far to go, the owner chose to
remove the check tools and keep the existing **MCP servers** setting (Off,
or Use the agent's own configuration) as the one cost control.

## Acceptance

- AC1. The Check tools field (BPR-2565) is gone from agent setup and
  Babysitting options; stored values are dropped on read without error.
- AC2. A check question and Ask more on a check answer (BPR-2604) launch the
  agent exactly like an ordinary Agent tab turn: Claude Code's own system
  prompt, no `bpr-check-tools-turn` agent, the MCP servers setting decides
  whether the agent's own servers load. Ask more on a check answer stays
  offered.
- AC3. Code, tests and docs that only served check tools are removed
  (core check_tools, the launch agent, the unnamed-tool stop, the warning
  text); RFC-BPR-0143 is amended (withdrawn or marked superseded with the
  owner's words), and settings/product-contract docs no longer mention
  check tools.
- AC4. `application_check_failure_public_path`,
  `application_agent_launch_policy`, `application_agent_launch`,
  `application_review_round_trip_composition_contract` (resealed if needed),
  `architecture_boundaries`, core-only and the documentation gate pass.

## What was done (2026-12-10)

Code `ec9d246c4`, reseal `09837e809`, over `39cfb9d2b`.

- Removed: core `check_tools` and `core_check_tools`; the agent entry's,
  export's and babysitting agent's lists; the Check tools row, its caution
  mark and warning in Launch Options; the invocation, launch and decoder
  paths (`bpr-check-tools`, `bpr-check-tools-turn`, the start-report
  read-back and the unnamed-tool stops); the window's check-tools
  conversation state; the fixture access setters; the fixture agent's MCP
  configuration and its check-tools course.
- Kept: Ask more on a check answer, pressed or prepared, is offered and
  takes the check chip away. The question after it is an ordinary Agent tab
  turn: Claude Code's own system prompt, no agent selected, MCP servers as
  the agent's setting says.
- The check question's first answer is RFC-BPR-0119's fresh, tool-free
  call again (MCP off, as for every fresh run). Reading a build behind a
  details address now means Ask more with MCP servers set to the agent's
  own configuration. AC2's "launch like an ordinary Agent tab turn" is read
  as that: the first answer keeps its shape, and Ask more, the turn that
  can use tools, follows MCP servers.
- Stored values: the agent setup drops `agent_entry_check_tools` when it
  opens; an exported file's `check_tools` is skipped as an unknown member.
- Docs: RFC-BPR-0143 opens with a Withdrawn (superseded) section quoting
  the owner; RFC-BPR-0104, RFC-BPR-0119 and RFC-BPR-0141 (AC11, mirrored on
  BPR-2564, noted on BPR-2563) are amended; `docs/verification/RFC-BPR-0143.md`
  is marked superseded.

Tests that replace the removed ones: `application_agent_launch_policy`
(`test_a_check_question_and_its_ask_more_launch_as_any_turn`),
`application_check_failure_public_path` (Ask more segment),
`qt_agent_setup_view` (no Check tools field), `sqlite_agent_setup_storage`
(stored rows dropped), `core_agent_configuration` (exported `check_tools`
read and never written), `core_babysitting_preparation` (statement names no
tools).
