---
schema: "implement-rfc.card.v1"
id: "BPR-2089"
title: "The Agent tab reports idle before its first question"
status: "Done"
rfcs: ["RFC-BPR-0103"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2088--BPR-2090--e27a6d8aee2e.json","origin":"agent-run live course of 2026-11-11 (RFC-BPR-0105 AC08 record, Observed, not changed); layout round of 2026-11-11"}
depends_on: []
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"3b3cd72dc5735b0464eef70717f32afa8ca4d460","evidence":{"kind":"observation","detail":"The live course's own state trace (offscreen, BPR-Test#151, fixture agent) on main 3fdf617c1: setting_up (5) for the whole 120 s, setup readiness unfinished, because a fresh profile's tab shows its setup; true, the tab could not be asked, and send_prompt of free words sends nothing since BPR-1872. Not head_moved. After the setup walk the tab reads idle with Send enabled (1/2/ask), as the footer (BPR-2051) shows ready; no product state change needed"}},{"criterion":"AC2","outcome":"pass","revision":"3b3cd72dc5735b0464eef70717f32afa8ca4d460","evidence":{"kind":"command","detail":"The 120-second fallback waits are gone: ready_to_ask walks the setup and requires idle within 30 s or fails. agent-helpers and agent-review passed on fresh profiles with the fixture agent (tab-states-before-send=1/2/ask, turn answered); agent-helpers also on a kept profile","command":"QT_QPA_PLATFORM=offscreen build/dev/tests/end_to_end/live_second_account_course --course agent-helpers|agent-review --root DIR --pull 151 --path build/dev/fixture-agent/claude"}}]
---

# The Agent tab reports idle before its first question

## Scope and acceptance

In the agent-run live course of 2026-11-11 the course waited 120 seconds for
the Agent tab's state to be idle (`live_second_account_course.cpp`, "the
Agent tab is ready to ask"), never saw it, then sent anyway, and the question
was answered. `agent_tab_view::refresh` makes the state idle only when no
setup is needed, an agent is offered, nothing runs, no continuation is
offered and the last run did not fail; one of those held although asking
worked (likely a kept native conversation offering a continuation:
`head_moved`).

- Find which state the tab was in, from the course's own log with the state
  printed, and make the state say what the tab can do: a tab that can be
  asked reads idle (or a state the course and the window's agent footer,
  [[BPR-2051]], both treat as ready).
- The live course's wait passes without the 120-second fallback.

The window's agent footer ([[BPR-2051]], 2026-11-11) shows the agent idle and
ready from the first moment a pull request opens; this card is about the
tab's own state.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix commit since it was filed. Not reproduced in this audit.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Finding and fix (2026-11-29)

Reproduced on main `3fdf617c1` with the live course itself, offscreen, on
MikeMarcin/BPR-Test#151 (read-only, the active `gh` account) and the build's
fixture agent as PROGRAM (`build/dev/fixture-agent/claude`): no Claude Code
or Codex ran. The tab's state, printed each time it changed through the 120
seconds, was `setting_up` (5) the whole time, setup readiness `unfinished`:
a fresh profile's Agent tab shows its setup (Repository: link a clone, keep
one or this pull request only; Check it works) in place of the
conversation, and `agent_tab_view::refresh` reads `setting_up` while
`SetupView->needed()`. Not `head_moved`: no conversation was kept. The state
was true: the tab could not be asked. The course then sent anyway with
`send_prompt`, which since [[BPR-1872]] presses an *offered* prompt by key or
label and sends nothing for other words, so on current main the turn never
started (the 2026-11-11 run predates that).

No product state was wrong, so the fix is the course's:

- `ready_to_ask` (one helper for the agent-helpers, agent-scratch,
  agent-review and live-session courses, from agent-review's setup walk):
  walks the setup the tab shows (the agent's row, Keep a clone for me,
  Check), then *requires* `idle` within 30 seconds, failing with the state
  trace and setup step. The 120-second fallback wait and send-anyway are
  gone.
- `ask_typed`: the question is typed into the field and sent with Send.
- `agent_tab_view::send_prompt`'s comment says what it does.

The window's agent footer ([[BPR-2051]]) agrees: it shows the setup's need
while the tab reads `setting_up`, and the agent ready once the tab is idle.

Evidence: the fresh-profile course run, after the change, printed
`agent-helpers:tab-states-before-send=1/2/ask` (idle, readiness ready, Send
enabled: the only state the wait saw after Check passed) and passed with the
turn answered; a second run on the same profile (setup kept, one kept
conversation at the same head) went straight to `1/2/ask` and passed. On the committed candidate
`3b3cd72dc`, fresh profiles: agent-helpers passed (`1/2/ask`, answered) and
agent-review passed (`1/2/ask`, Review this pull request answered, report
card). `X-RateLimit-Remaining` read 4996 before the first run and 4729 after
the last. Not run: agent-scratch and live-session (same helper; live-session
writes to BPR-Test and needs the second account), Codex as the agent.
Record: [RFC-BPR-0103](../../verification/RFC-BPR-0103.md#the-agent-tab-before-its-first-question-bpr-2089-2026-11-29).
