---
schema: "implement-rfc.card.v1"
id: "BPR-2565"
title: "Check tools and the check question that uses them"
status: "Done"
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

## Delivery

Built at `e58f14b84` ("BPR-2565: a check question runs with exactly the
check tools named"); evidence per criterion and what was established for each
protocol in [RFC-BPR-0143's verification](../../verification/RFC-BPR-0143.md).
AC01 to AC07 pass on macOS `build/dev`. Frontend-design was loaded before the
Qt work.

## Parked on human review

AC08 is the owner's look. Frozen tests-on build `bpr-2565-check-tools-v001`
(fixture `check-failure-v1`, opened on the pull request, fixture agent only):
Frozen from 085a6d2ae527 “BPR-2565: record RFC-BPR-0143's verification” (2026-12-09T15:45:07-08:00), HEAD of worktree-agent-a95e7a2e604c81ad4 at freeze.
Root `/Users/jaeger/bpr-2565-check-tools-v001.0ih0k31q`, launched with
`python3 /Users/jaeger/bpr-2565-check-tools-v001.0ih0k31q/launch.py`,
executable sha256
`a6a240cb6aaf3e3bc44d21ae2bfcb0ede5c9e2ba1ba0d63bc4311a0378c5f487`; its
`--check` passed (`ATTENDED_PULL_REQUEST_OPENED`, fixture agent, no real
agent program started).

The frozen commit is the branch before its rebase onto main
(`e9b9de616`); the rebase changed no BPR-2565 source beyond the resealed
manifest pin. No attended-review session is open yet; the coordinator batches it. The
owner sets Check tools on the Fixture agent (Settings, Edit agent, Launch
Options) and asks Why did this fail? on shader-lint. Questions, one per
candidate:

1. The Check tools field and where it sits (Launch Options, The agent's own
   tools): Accept or Reject.
2. Its warning text under the field: Accept or Reject.
3. An answer that read build 88's log through `teamcity/get_build_log`:
   Accept or Reject.
4. A choice, not built: the RFC says Ask more "continues with the same check
   tools", but also that check tools "do not turn MCP on for any
   conversation" and (AC04) that a conversation's servers follow MCP
   servers alone. Ask more now promotes the answer to an Agent tab
   conversation as before. A: Ask more is another fresh check-tools run
   that carries the earlier question and answer. B: Ask more is an Agent tab
   turn with the check tools added. C: keep it as is; check tools are for
   the first answer only.

P18 is still Proposed in the decision record; this was built as assigned.

## Owner's verdicts, 2026-12-10

Attended session `2d1c5af48444aeb7841f14035f14d7a3`:

1. The field and where it sits: Accepted.
2. The warning: Rejected, "The warning is fine in spirit but this message
   reads like slop, fix the front-end design and simplify with
   technical-writer."
3. The answer that read build 88's log: Accepted.
4. Ask more: B, an Agent tab turn with the check tools added. Carded as
   [[BPR-2604]] in the backlog; not built here.

Reworked (frontend-design loaded first): the warning is two short sentences
in the body's ink behind an amber caution triangle, instead of a five-line
grey paragraph that read as one more explanation:

> A check question can run these while you're away, and they can do
> anything they allow. Name single read-only tools; their results are
> treated as untrusted.

The info glyph's text is shorter too. On Codex the reason stays grey and the
triangle is hidden. `qt_agent_setup_view` checks both. AC08 stays open: the
new warning is a new look for the owner (one question: the reworked
warning, Accept or Reject).


The reworked Check tools warning: owner Accept, attended review e5ef42388bc4d3a1eb6e80d78c941935, 2026-12-10.
