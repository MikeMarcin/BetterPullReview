---
schema: "implement-rfc.card.v1"
id: "BPR-2509"
title: "Draft Tour says, in the tour's tab under its control, that it is drafting, how it ended, and offers Stop, Try again and the conversation"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2509--BPR-2509--d8861787c12b.json","kind":"defect","found_by":"owner, 2026-12-04: \"From the prepare this tour document tab window when we click draft tour there is currently no feedback. Anything is happening other than something showing up as a one on the conversation badge.\"","look":"waived by the owner for this fix","related_cards":["BPR-1900","BPR-1941","BPR-1892","BPR-2446","BPR-2448"],"related_rfcs":["RFC-BPR-0133","RFC-BPR-0110","RFC-BPR-0100"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
acceptance: []
---

# BPR-2509: Draft Tour says that it is drafting

## Why

The owner, 2026-12-04, in Author, in the tour's own tab: "when we click
draft tour there is currently no feedback. Anything is happening other than
something showing up as a one on the conversation badge."

## Cause

A local draft's Draft Tour (RFC-BPR-0110; Author on a branch, the tab "Tour
of this draft") is not a tour run. The window's Draft dispatch sent it as a
question of the whole tour's conversation (`local_draft_desktop::tour_ask`
with "Draft the tour: propose stops on this candidate's lines."), and
`local_draft_desktop::present_tour` told the editor
`set_tour_running(std::nullopt, false, projection.Asking)`. The editor so
never knew a draft was running:

- the button did not become Stop drafting; it only went disabled, as every
  agent control does while any question runs;
- the live line under it (BPR-1941) shows only while `RunningDraft`, so it
  never showed;
- a failure went to the window's status line (`show_writing_notice`), not
  the tab.

The one thing that changed was the drawer's Tour tab count: the question is
an ask turn on the whole tour's thread, so `core::chat_threads` counted one
chat and the pill said 1. That badge is the number of the tour's parts that
have a chat; the draft's request and answer are in that chat.

A pull request's Draft Tour did turn into Stop drafting with the live line,
but the line sat in the notices band under the head card, ended with no
word on how the draft went (the outcome went to the window's status line),
and its failure notice had no way to ask again.

## Change

- Core (`tour_agent_session.hpp`): `draft_tour_progress` with
  `draft_tour_phase` (idle, drafting, stopping, proposed, nothing_proposed,
  stopped, failed) and the typed transition `advance_draft_tour` over
  `draft_tour_event` (started, stop_asked, answered, failed, stopped,
  put_away). A stale event is refused (nullopt); a failure after Stop is the
  stop; failure words are bounded and cut at a character.
  `draft_tour_running` and `draft_tour_stoppable`.
- Host, pull request (`window_tours.cpp`): the click advances `started`
  after the run is dispatched; Stop advances `stop_asked`; the run's end
  advances `answered` with the proposal's size, `failed` with the Agent
  tab's words, or `stopped`; a refusal fails it; another tour request, or the
  proposal decided to its last part, puts it away.
- Host, local draft (`local_draft_desktop`): `tour_draft()` asks the
  question and advances `started` when it goes to the agent, from the same
  publish; its end is `stopped` (Stop asked), `failed` (the question's
  failure) or `answered` with the proposal's pending parts. The editor is
  told a draft runs (`set_tour_running(…, true, …)`), so the button is Stop
  drafting. A question that could not start says why in the failure notice.
  The window's Draft dispatch calls it.
- Qt (`review_tour_editor`, `tour_agent_panel`): `present_draft_tour`
  presents the core's state in a row under Draft Tour in the head card:
  "Drafting the tour…", the Agent tab's live line (who and what, with the
  time), and **Open the conversation** (the whole tour's chat). Stop makes
  the button **Stopping…** and disabled until the run ends. Ended: how many
  proposed parts wait in the tour with "Claude answered in 0:38", that it
  proposed nothing, or that drafting stopped and nothing changed. A failure
  is BPR-1892's notice under the button with **Try again** beside Show the
  run. Each change of phase is announced once
  (`QAccessibleAnnouncementEvent`); the tick is not.
- Fixture agent: a local draft's Draft Tour question is answered with one
  `new_stop` proposal on the first file the request carries.

Not changed: the button still turns into Stop drafting (RFC-BPR-0133 decided
"Draft Tour (Stop drafting while it runs)", as Draft Description does) rather
than a disabled "Drafting tour…" beside a separate Stop. The row under it
carries the busy state.

## Acceptance

- **AC1:** `core_tour_agent_session` (`draft_tour_progress_transitions`):
  every transition and refusal, equal inputs giving equal states, and the
  bounded failure words.
- **AC2:** `qt_tour_agent_session_view`: the row is the control's own,
  hidden before a press; drafting shows the lead, the live line and Open
  the conversation and is announced; Stopping… disables the control; stopped,
  failed (notice, Try again, which asks again), proposed and put away each
  say what they should.
- **AC3:** `application_local_draft_tour_draft_feedback_public_path`: a
  local draft in Author, the tour's tab, the fixture agent on the manual
  lane. The click alone, before the agent runs, shows Stop drafting,
  "Drafting the tour…", the live line naming "Fixture agent" and Open the
  conversation. The answer shows the proposed stop and the line saying so;
  Open the conversation opens the whole tour's chat; a failure shows
  "Draft Tour failed. … crashed" with Try again, which drafts again at once;
  Stop shows Stopping… until the run ends, then "Drafting stopped. Nothing in
  the tour changed."
- **AC4:** `application_drafted_tour_publication_github-com` and `_ghes`:
  a pull request's Draft Tour shows the drafting row from the click, says its
  two proposed parts wait, and puts the line away once Apply all decides them.
- **AC5:** The documentation gate, format and tidy on the changed files.

## Evidence

macOS, dev preset (Debug), offscreen, on main at c6a3f90a4:

- `core_tour_agent_session`, `qt_tour_agent_session_view`,
  `application_local_draft_tour_draft_feedback_public_path`,
  `application_drafted_tour_publication_github-com` and `_ghes`: pass.
- Neighbours, unchanged in what they check: `qt_tour_side_chat`,
  `qt_tour_side_chat_width_scale_100/125/200`,
  `qt_review_tour_agent_failure`, `qt_tour_stop_card_cleanup`,
  `application_local_draft_tour_desktop_public_path`,
  `application_local_draft_check_desktop_public_path`,
  `application_composed_drawer_fit_scale_100` and `_200`: pass. One earlier
  run of `_scale_100` refused `tour-stop-chat-suggestion` at 280 (a stop
  chat's suggestion row, which this card does not touch); it passed on the
  next run with the same code.
- clang-format 22 and clang-tidy on the changed files: clean.
- The renders `local-draft-tour-drafting`, `-proposed`, `-failed` and
  `-stopping` under the course's render directory show the row under Draft
  Tour in the tour's tab.
