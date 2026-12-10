---
schema: "implement-rfc.card.v1"
id: "BPR-2566"
title: "Verify and close RFC-BPR-0143"
status: "Done"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2565"]
closeout_for: ["RFC-BPR-0143"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0018-close-check-tools.md","draft_title":"Close check tools"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"417af19e2","evidence":{"kind":"command","detail":"`qt_agent_setup_view` (`test_check_tools_setting`): in The agent's own tools on Launch Options, empty for a new agent, names kept, absent with the reason on Codex; `sqlite_agent_setup_storage`: empty for a carried-over agent, refused for Codex at save; `core_check_tools` (`the_export_carries_names_only`): names only, no server definition. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC02","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"`application_agent_launch_policy` (`test_a_check_question_runs_with_exactly_its_check_tools`): no name gives `--tools \"\"`, deny `*` and the empty strict MCP configuration, identical under Off and the agent's own configuration. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC03","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"Same test: one server gives `--allowedTools mcp__teamcity` through the `bpr-check-tools` agent, a deny list of shell, web and editing, no MCP definition and `allowedMcpServers` naming only it, under either MCP value; one tool gives only that tool. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC04","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"`core_check_tools` (`only_the_check_question_carries_them`): every other run path and entry point gets no names; `application_agent_launch_policy`: check tools refused on an Agent tab turn and on another first answer. Ask more is unchanged (owner's choice B is [[BPR-2604]], which amends this criterion first). (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC05","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"`application_agent_launch_policy` (`test_a_check_tools_start_report_is_read_back`): an extra tool or built-in stops the run at the start report, an absent server is a warning and the run answers; `application_check_failure_public_path` on the composed host with the fixture agent: `jenkins` absent is in the turn's warnings and answered, `leaky/read_log` stops the run with no answer. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC06","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"`core_check_tools`, `application_agent_launch_policy`: the request's `check_tools` field says what the tools are for and that their results are quoted data. `application_check_failure_public_path`: with `teamcity/get_build_log` the fixture agent reads build 88's log and the answer cites it; with `jenkins` absent the answer says what it could not read. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC07","outcome":"pass","revision":"e58f14b84","evidence":{"kind":"command","detail":"`application_check_failure_public_path`: the account's GitHub reads do not move across the three questions; no `--mcp-config` definition, credential or address is passed; core and storage hold names only. Source read at closeout: the details address reaches only the brief and the owner's own link press, never a request. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS)"}},{"criterion":"AC08","outcome":"pass","revision":"417af19e2","evidence":{"kind":"observation","detail":"Frozen tests-on build `bpr-2565-check-tools-v001` (fixture `check-failure-v1`, fixture agent only). Owner accepted the field and an answer that read build 88's log in attended session `2d1c5af48444aeb7841f14035f14d7a3`; the warning, rejected there, was reworked in `417af19e2` and accepted in session `e5ef42388bc4d3a1eb6e80d78c941935` (2026-12-10)."}}]
---

# BPR-2566: Verify and close RFC-BPR-0143

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0143](../../rfcs/RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`.

Acceptance assessment for Check tools, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A7).

## Intended verification

Judge every criterion on the composed application with the fixture agent. Whether a real agent reaches the owner's TeamCity through the server they name can only be seen on the owner's own machine and account: it is parked for the owner as one question on a `freeze --live` build, run only if they ask, because it spends their usage.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Reconciliation

- A7: RFC-BPR-0104's fresh-run MCP rule and RFC-BPR-0119's no-tools first
  answer name the check question's Check tools as their one exception
  (`593abc37b`). RFC-BPR-0143 records the owner's Ask more choice of
  2026-12-10, carded as [[BPR-2604]] and outside this RFC's criteria.

## Verification at closeout

Lane at `593abc37b` (source equal to main at `ef8571d0a`), macOS
`build/dev`: `cmake --build --preset dev` passed, then 15 of 15 passed:
`core_check_tools`, `core_agent_entry`, `core_agent_configuration`,
`core_launch_profile`, `application_agent_launch`,
`application_agent_launch_policy`, `application_agent_helper_turn`,
`application_agent_program_resolution`, `sqlite_agent_setup_storage`,
`qt_agent_setup_view`, `application_check_failure_public_path`,
`architecture_boundaries`, `application_composition_source_contract`,
`application_review_round_trip_composition_contract`,
`test_waits_contract`. `verify_documentation.py`: `DOCUMENTATION_OK`.

The live leg the card names (a real agent reaching the owner's TeamCity
through a server they name) runs only if the owner asks, because it spends
their usage. They have not asked; no `freeze --live` build was made.

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Check tools is in Launch Options under "The agent's own tools", empty for a new and a carried-over agent, absent with a reason on an agent whose protocol cannot limit a launch to named tools, and an export of the agent carries the names and no server definition. | `qt_agent_setup_view` (`test_check_tools_setting`): in The agent's own tools on Launch Options, empty for a new agent, names kept, absent with the reason on Codex; `sqlite_agent_setup_storage`: empty for a carried-over agent, refused for Codex at save; `core_check_tools` (`the_export_carries_names_only`): names only, no server definition. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `417af19e2` |
| **AC02:** With an empty list, the check question launches with no tools and MCP off under either value of the agent's MCP servers setting, exactly as before this RFC. | `application_agent_launch_policy` (`test_a_check_question_runs_with_exactly_its_check_tools`): no name gives `--tools ""`, deny `*` and the empty strict MCP configuration, identical under Off and the agent's own configuration. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC03:** With one server named, the check question's launch makes that server's tools available and no editing, shell, web or other server, under either value of the MCP servers setting; with one tool named, only that tool. | Same test: one server gives `--allowedTools mcp__teamcity` through the `bpr-check-tools` agent, a deny list of shell, web and editing, no MCP definition and `allowedMcpServers` naming only it, under either MCP value; one tool gives only that tool. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC04:** No other fresh run loads an MCP server whatever Check tools holds, and a conversation's servers are decided by the MCP servers setting alone. | `core_check_tools` (`only_the_check_question_carries_them`): every other run path and entry point gets no names; `application_agent_launch_policy`: check tools refused on an Agent tab turn and on another first answer. Ask more is unchanged (owner's choice B is [[BPR-2604]], which amends this criterion first). (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC05:** A start report showing a tool that was not named stops the run before the question is sent; a named server that is absent is recorded and the run continues. | `application_agent_launch_policy` (`test_a_check_tools_start_report_is_read_back`): an extra tool or built-in stops the run at the start report, an absent server is a warning and the run answers; `application_check_failure_public_path` on the composed host with the fixture agent: `jenkins` absent is in the turn's warnings and answered, `leaky/read_log` stops the run with no answer. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC06:** The brief marks the provider's summary and the tools' results as quoted data; with a fixture agent that reads a build log through a named tool the answer cites it, and without one the answer says what it could not read. | `core_check_tools`, `application_agent_launch_policy`: the request's `check_tools` field says what the tools are for and that their results are quoted data. `application_check_failure_public_path`: with `teamcity/get_build_log` the fixture agent reads build 88's log and the answer cites it; with `jenkins` absent the answer says what it could not read. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC07:** BPR sends no request to a check's details address, passes no credential for a build server, and reads no MCP definition of the agent's. | `application_check_failure_public_path`: the account's GitHub reads do not move across the three questions; no `--mcp-config` definition, credential or address is passed; core and storage hold names only. Source read at closeout: the details address reaches only the brief and the owner's own link press, never a request. (closeout at `593abc37b`, code equal to `ef8571d0a`: dev build and the 15 focused tests listed below pass on macOS) | Pass ([[BPR-2565]]) | `e58f14b84` |
| **AC08:** On a frozen build with the fixture agent, the owner accepts the Check tools setting, its warning and an answer that read a build. | Frozen tests-on build `bpr-2565-check-tools-v001` (fixture `check-failure-v1`, fixture agent only). Owner accepted the field and an answer that read build 88's log in attended session `2d1c5af48444aeb7841f14035f14d7a3`; the warning, rejected there, was reworked in `417af19e2` and accepted in session `e5ef42388bc4d3a1eb6e80d78c941935` (2026-12-10). | Pass ([[BPR-2565]]) | `417af19e2` |
