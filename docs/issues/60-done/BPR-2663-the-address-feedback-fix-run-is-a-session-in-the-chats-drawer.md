---
schema: "implement-rfc.card.v1"
id: "BPR-2663"
title: "The address-feedback fix run is a session in the chats drawer"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2663--BPR-2663--09e4796340b4.json","found_by":"owner, 2026-12-17: \"When we actually go to address feedback with the agent it seems like I have no visibility into what it's doing. This should start a session in the chats drawer so I can follow the transcript.\"","related_cards":["BPR-2109","BPR-2572","BPR-2634","BPR-2639","BPR-2642","BPR-2643","BPR-2653"],"related_rfcs":["RFC-BPR-0145","RFC-BPR-0123","RFC-BPR-0122","RFC-BPR-0115"],"frontend_design":"frontend-design:frontend-design loaded before the session's row and chat were designed"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "670cf29b2", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_change_session_chat$'", "detail": "Passes: the session's turns from the kept runs, the live turn while a run goes, a kept run not shown twice, other conversations left out, the bound on a long question, the row's facts and which run reveals it."}}, {"criterion": "AC2", "outcome": "pass", "revision": "670cf29b2", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_feedback_fix_desktop_public_path$'", "detail": "Passes through the real composition with the Fixture agent: Implement opens the Changes session in the drawer beside the report with its live turn, Stop and the agent's activity; the ended run is one turn with the agent's account and is kept; Close lists the session as a row that opens it again; an item's Fix is its second turn and brings it in front again."}}, {"criterion": "AC3", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_drawer_surfaces_fit_scale_(100|125|200)$'", "detail": "Passes at 100, 125 and 200 percent: the session running, reading, ended, kept, as a row, recording and cleared never pans the drawer and every control is whole at each width."}}, {"criterion": "AC4", "outcome": "pass", "revision": "10622bc08", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <changed sources>; python3 scripts/verify_documentation.py --root .", "detail": "Format check passes with clang-format 22; clang-tidy passes on the changed sources (its one warning, local_draft_change_host.cpp's TargetTip conversion, is on a line from f30d1dd73 this card did not write); DOCUMENTATION_OK."}}]
---

# BPR-2663: The address-feedback fix run is a session in the chats drawer

## What the owner asked

2026-12-17:

> When we actually go to address feedback with the agent it seems like I have
> no visibility into what it's doing. This should start a session in the chats
> drawer so I can follow the transcript.

Scope, clarified the same day through the coordinator: the session is the run
that makes the fixes, the one that edits the worktree. Asking for a suggestion
(an item's, or Address all's) is a different thing and becomes no session.

## What was there

A fix run (Implement, Fix accepted items, an item's Fix, Iterate… on the
result) is a change run of the local draft's Changes session (RFC-BPR-0115,
RFC-BPR-0123). The draft keeps each run as two turns of that session, the
author's and the agent's account, but only the tour's whole-tour chat in
Review read them. While the run went, Feedback's report said "The agent is
changing this worktree…" and what was asked, and nothing of what the agent was
doing; the drawer beside the report listed the items' chats and not the run.

## Change

- **Core** (`bpr/core/change_session_chat.hpp`) says what the Changes session
  is among the report's chats: its key (`changes`), its title ("Changes to
  this worktree"), its transcript as the one `chat_transcript` every chat is
  (`project_change_session`: the kept runs oldest first, then the run the host
  holds, running or ended and not kept yet, each turn known by its place so a
  running turn is the same turn once kept), its row
  (`summarize_change_session`, `with_change_session`, a
  `report_chat_kind::changes` row planned by the existing `plan_report_chats`,
  first in the list), and which run that starts brings it in front
  (`change_session_reveals`: a feedback fix run, with Feedback's report in
  front; no other kind and no question).
- **Host**: the change host's projection names the agent the run goes to
  (`local_change_projection::AgentName`). Nothing else changed: it already
  publishes the run's stage and the agent's live activity, and the draft
  already keeps the turns.
- **Qt**: `qt::change_session_chat` is the session's chat, made of the shared
  `chat_header_view` and `chat_transcript_view` and a Stop. It stands in the
  chat page of the report's chats drawer (`report_chats_drawer`), where an
  item's chat stands. A fix run that starts opens the drawer on it; its
  running turn has the live line and helper rows every chat's running turn
  has; ended, the turn holds the agent's account without the report block.
  Close comes back to the list, where the session's row says "Changing
  files…", "Run finished" and how many runs it holds, and opens it again.
  Stop in the chat is the report's Stop.

It is read in the drawer and written from the report, so it has no composer:
Implement, Fix and Iterate… start its turns.

## Acceptance

- **AC1** Core decides the session: its turns from the kept runs and the
  host's run, a turn's identity from running to kept, the row and its kind,
  and that only a feedback fix run starting with Feedback's report in front
  reveals it (`core_change_session_chat`).
- **AC2** Through the real composition with the Fixture agent, Implement opens
  the session in the drawer while the run goes, with the running turn and
  Stop; the ended turn holds the agent's account once; Evaluate, a suggestion
  and Draft replies add no turn; Close lists the session's row, which opens it
  again; an item's Fix is its second turn
  (`application_feedback_fix_desktop_public_path`).
- **AC3** The session's chat and its row fit the drawer at every width and
  scale (`qt_drawer_surfaces_fit_scale_100`, `_125`, `_200`).
- **AC4** Format, tidy and the documentation gate pass.

## Awaiting the owner's look (2026-12-17)

Attended-review session `071024a4e5b71447fbfa3eccc7597022`, external state
directory `/Users/jaeger/bpr-attended-review/fix-run-visibility-v001/attended-review`.
Lifecycle: initialized, three candidates ready and protected, none answered,
not served. Its offline page is `review.html` in the state directory.

The frozen tests-on build is
`/Users/jaeger/bpr-2664-fix-run-visibility-v001.xrclhubl`, frozen from
50a2a55fa213 (the lane's HEAD at the freeze) and checked by each launcher's
own `--check`: Fixture agent only, a local Git repository, nothing reaches
GitHub.

This card's candidate is `fix-run-chat-session` (launcher
`launch-response-plan.py`): the fix run as a session in the chats drawer.

## Owner verdict

Attended session `071024a4e5b71447fbfa3eccc7597022` (state `/Users/jaeger/bpr-attended-review/fix-run-visibility-v001/attended-review`, handed back 2026-12-18): `fix-run-chat-session`, `behind-pull-request` and `no-change-run` all accepted, no notes. Host stopped and frozen build removed.
