---
schema: "implement-rfc.card.v1"
id: "BPR-2565"
title: "Check tools and the check question that uses them"
status: "In Progress"
rfcs: ["RFC-BPR-0143"]
depends_on: []
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0017-check-tools-and-the-check-question-that-uses-them.md"}
---

# Check tools and the check question that uses them

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0143](../../rfcs/RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`.

The Check tools setting of an agent (names of servers, or of one tool of a server, from its own MCP configuration; empty by default), in Launch Options under The agent's own tools, with its warning, exported with the agent as names only; core's decision of what a check question's launch may carry, as an exception to a fresh run keeping MCP off; the launch that makes exactly the named tools available and nothing else, for each protocol that can; the read-back of the agent's start report, stopping on a tool that was not named and recording a named server that is absent; the brief's statement about the tools and quoted data; Ask more keeping the same tools. BPR reads no server definition, address or credential. It changes how RFC-BPR-0119's question is launched, so it is built with or after BPR-2080. Establish, do not assume: for Claude Code and for Codex, how a launch is limited to named servers or tools of the agent's own configuration without BPR reading their definitions; whether that survives the owner's launcher wrapper, which can drop or replace arguments; and which protocols cannot do it at all. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the launch decision under both values of MCP servers and for every other fresh run path. Launch-rendering tests for each protocol with no name, one server and one tool. Host tests with the fixture agent reporting an extra tool, a missing server, and reading a build log through a named tool. The owner's look (AC08) is an attended review on a frozen tests-on build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
