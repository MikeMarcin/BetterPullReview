---
schema: "implement-rfc.card.v1"
id: "BPR-2534"
title: "The agent host stays busy until shutdown when workspace cleanup fails"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: []
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)","revision":"029f1487e","acceptance":["AC1","AC2","AC3"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "029f1487e", "evidence": {"kind": "command", "detail": "application_agent_invocation_host > test_cleanup_refusal_sets_aside_exact_authority_and_releases_host: a forced cleanup refusal leaves the host quiescent with WorkspacesSetAside 1 and WorkspaceCleanupFailures 1, and one de-duplicated retry exact-cleans with the retained capability; application_agent_invocation_cleanup_retry_contract: the composed app reports Finished, one failure, one set aside and quiescent, then shutdown removes it (WorkspacesSetAside 0). The port still logs the workspace_cleanup operation."}}, {"criterion": "AC2", "outcome": "pass", "revision": "029f1487e", "evidence": {"kind": "command", "detail": "application_agent_invocation_host > test_a_turn_after_a_refused_cleanup_runs_and_retries_it: after a refused cleanup the next request starts a second workspace and process and finishes, and its end retries the set-aside workspace with the first turn's exact capability (3 attempts, 2 cleanups, 0 set aside); test_shutdown_waits_for_a_set_aside_workspace: once shut down the host is not quiescent until retry_cleanup removes it."}}, {"criterion": "AC3", "outcome": "pass", "revision": "029f1487e", "evidence": {"kind": "command", "detail": "ctest --preset dev: application_agent_invocation_host, application_agent_invocation_composition_contract, application_agent_invocation_cancellation_contract, application_agent_invocation_cleanup_retry_contract, application_enhance_comment_note_public_path: 5 of 5 pass on macOS; tidy.py --warnings-as-errors on the four changed units passes; format_check passes (clang-format 22.1.8); verify_documentation.py reports DOCUMENTATION_OK."}}]
---

# BPR-2534: The agent host stays busy until shutdown when workspace cleanup fails

## Finding

When an agent workspace's cleanup fails
(`agent.workspace.failed … workspace_cleanup failure=cleanup_failed`), the
agent host stays busy until shutdown, which is its only cleanup retry. No
later agent work runs in that session.

Seen once in 120 runs under load on macOS, in
`application_enhance_comment_note_public_path`, during the 0.5.5 build 151
qualification round (2026-12-07).

## Acceptance

- A failed workspace cleanup releases the host for new work (the workspace is
  set aside for a later retry, not held), and the failure stays diagnosable.
- A fixture that fails one cleanup shows the next agent request running and
  the retry at a later point or at shutdown.
- No regression in the enhance-note course.

## Cause

`agent_invocation_host` ran a turn's terminal workspace cleanup on its
effect lane (`post_cleanup`) and retired the turn only when the cleanup
succeeded. A refused cleanup left the turn as `ActiveInvocation` with
`ActiveJobs` 1, so `admissible` refused every later request as
`agent_invocation_already_running`, and the runtimes, which start a queued
turn only when the host is quiescent, waited. Nothing but shutdown polling
called `retry_cleanup`. Under load the epoch host's bounded wait for the
removal (`WorkspaceWait`) can expire, which reports `cleanup_failed`.

## Change

- A refused workspace is set aside with its exact capability and the turn's
  generation, and the turn retires (`release`, `set_aside`), so the host
  takes the next turn.
- The end of a later turn, after its own cleanup, retries every workspace
  set aside before it (`retry_set_aside`). `retry_cleanup` posts one
  de-duplicated pass over all of them. Destruction makes one last pass.
- Before shutdown a set-aside workspace does not make the host
  nonquiescent; after `shutdown` the host is quiescent only once every one
  is removed, so the existing shutdown polling still retries and waits.
- `agent_invocation_host_statistics::WorkspacesSetAside` reports the count
  beside `WorkspaceCleanupFailures`; the fixture evidence sums it.
- `docs/architecture/ai-agent-boundary.md` states the contract.

## Acceptance

- AC1 (the host is released and the failure stays diagnosable): pass, see
  `acceptance`.
- AC2 (the next request runs; the retry comes later or at shutdown): pass.
- AC3 (no regression in the enhance-note course): pass on macOS. Windows
  and Linux were not run here.
