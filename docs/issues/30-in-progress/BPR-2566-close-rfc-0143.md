---
schema: "implement-rfc.card.v1"
id: "BPR-2566"
title: "Verify and close RFC-BPR-0143"
status: "In Progress"
rfcs: ["RFC-BPR-0143"]
depends_on: ["BPR-2565"]
closeout_for: ["RFC-BPR-0143"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0018-close-check-tools.md","draft_title":"Close check tools"}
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

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Check tools is in Launch Options under "The agent's own tools", empty for a new and a carried-over agent, absent with a reason on an agent whose protocol cannot limit a launch to named tools, and an export of the agent carries the names and no server definition. | Pending | Pending | Not implemented |
| **AC02:** With an empty list, the check question launches with no tools and MCP off under either value of the agent's MCP servers setting, exactly as before this RFC. | Pending | Pending | Not implemented |
| **AC03:** With one server named, the check question's launch makes that server's tools available and no editing, shell, web or other server, under either value of the MCP servers setting; with one tool named, only that tool. | Pending | Pending | Not implemented |
| **AC04:** No other fresh run loads an MCP server whatever Check tools holds, and a conversation's servers are decided by the MCP servers setting alone. | Pending | Pending | Not implemented |
| **AC05:** A start report showing a tool that was not named stops the run before the question is sent; a named server that is absent is recorded and the run continues. | Pending | Pending | Not implemented |
| **AC06:** The brief marks the provider's summary and the tools' results as quoted data; with a fixture agent that reads a build log through a named tool the answer cites it, and without one the answer says what it could not read. | Pending | Pending | Not implemented |
| **AC07:** BPR sends no request to a check's details address, passes no credential for a build server, and reads no MCP definition of the agent's. | Pending | Pending | Not implemented |
| **AC08:** On a frozen build with the fixture agent, the owner accepts the Check tools setting, its warning and an answer that read a build. | Pending | Pending | Not implemented |
