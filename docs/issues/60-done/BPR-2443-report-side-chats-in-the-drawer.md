---
schema: "implement-rfc.card.v1"
id: "BPR-2443"
title: "Beside a report in front, the Comments drawer holds the report's side chats"
status: "Done"
rfcs: []
depends_on: ["BPR-2322", "BPR-2337", "BPR-2399", "BPR-2414", "BPR-2434"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"5d080c23c","reservation":"docs/issues/_reservations/BPR-2443--BPR-2443--455b3170747d.json","origin":"owner, 2026-11-30: \"Actually I'm thinking now that when a report is open maybe the drawer should just contain the side chat sessions.\"","related":["BPR-2434","BPR-2414","BPR-2399","BPR-2322","BPR-2337","BPR-2333"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
---

# BPR-2443: Beside a report in front, the Comments drawer holds the report's side chats

## The owner's words

"Actually I'm thinking now that when a report is open maybe the drawer
should just contain the side chat sessions."

## What was there

- [[BPR-2434]] made the Comments drawer hold no file's comments while a
  review's report is in front in Review. It said so and nothing more: "A
  report is in front. A file's comments show here when its tab is." The
  drawer's tab row still carried the file comments' tools (Only new, Hide
  resolved, previous and next comment), which had nothing there to act on.
- Ask follow-up on a finding ([[BPR-2322]], sessions since [[BPR-2414]])
  opened the finding's chat as a column beside the report, inside the
  comparison page, so the report narrowed by the column's width (320 px by
  default, dragged up to six tenths of the page, [[BPR-2333]]) while the
  drawer beside it stood empty. [[BPR-2399]] had to make the keep rows fit
  that narrowed report.
- A chat closed was kept by the host for its item, but nothing listed the
  chats: the only way back to one was the finding's own Ask follow-up.

## Design

- **The drawer is the chats' home beside a report.** With a report in front
  in Review the Comments drawer holds the report's side chats and never a
  file's comments (`core::decide_comments_drawer_content`, now
  `report_chats`). Ask follow-up opens the finding's chat there; the drawer
  opens and turns to Comments if it was closed or on another tab, and the
  keyboard goes to the chat's composer. The report keeps its full width.
  Justification: the drawer beside a report was empty space while the
  report gave up a third of its width to a second right-hand column; one
  right-hand surface per report is calmer, the drawer is already the
  window's draggable side surface (the Tour tab's chat lives in its drawer
  the same way), and the chat keeps everything it had (one header, History
  and sessions, composer, proposal and Use).
- **The column beside the code stays** for chats asked from a file's tab: a
  draft's or a thread's Ask about this, and a finding card's Ask follow-up
  with no report in front. Beside a file the drawer holds that file's
  comments, which the draft composer lives in, so the chat cannot be the
  drawer's there. The one `item_side_chat` moves between the two homes; the
  window decides where when it opens (`open_item_side_chat`), and the chat
  still belongs to the tab it opened in ([[BPR-2337]]).
- **Three pages** (`core::decide_report_chats_page`):
  - none yet: "Chats about this report" over "No chats yet. Ask follow-up on
    a finding in the report to start one; it opens here.";
  - the list: a row for each finding whose chat has said something (a
    round, a run going or a proposal), in the report's order so a row never
    moves while its answer comes (`core::plan_report_chats`). A row is the
    finding's title as the report heads it, its place and how many
    questions ("renderer.cpp:12–13, 2 questions"), what is new in the agent's
    accent ("Answering…", "New answer", "A proposed text waits for Use"),
    and the last thing said on one line ("You asked: …" while it answers).
    A dot in the agent's accent stands in the row's gutter while it has
    something new (a ring while it answers), and an unread or waiting
    title is bold, so the state never rests on colour alone. The whole row
    is the button: pointer, Return or Space opens its chat;
  - one chat: the item chat, with its own header untouched. Its Close comes
    back to the list.
- **Read and unread.** An answer is read when the chat showed it: the
  window counts the rounds each chat had on screen, and a chat closed
  where it showed counts as read. An answer that arrives while its chat is
  closed, or the tray is on another tab, makes its row "New answer". The
  host now publishes every held chat in brief (`core::item_chat_summary`,
  `follow_up_projection::Chats`), and publishes when a chat that is not
  open settles, so the list hears of it.
- **The drawer's tools.** Beside a report the Comments tab's tools (the
  file comments' filters and arrows) are hidden: they act on a file's
  comments, which are not there.
- **Go to draft** is unchanged: it brings the file's tab in front with the
  draft open in Comments; a chat open in the drawer belongs to the report's
  tab and shows again when the report is in front.

## Change

- Core (`src/core/include/bpr/core/report_chats.hpp`,
  `src/core/src/report_chats.cpp`): `summarize_item_chat`,
  `plan_report_chats`, `decide_report_chats_page`;
  `comments_drawer_content::report_chats` in place of `none_beside_report`
  (`workbench_interaction.hpp/.cpp`).
- Application (`follow_up_host`): `follow_up_projection::Chats`, every held
  chat in brief; a settled chat is published whether or not it is open.
- Qt: `report_chats_drawer` (new); `item_side_chat::set_in_drawer` (the
  drawer's width, no seam to drag); `github_conversation_panel::
  set_beside_report_content` (the page beside a report holds the drawer;
  the availability line is hidden there); `workbench_window::
  open_item_side_chat`, `present_item_chats`, `set_report_chat_keys`,
  `set_report_chat_dispatch`, `report_chats`.
- App (`window_follow_up.cpp`): opens the chat through the window, hands it
  the chats in brief, the report's finding keys and where a row goes.
- Docs: `docs/ux/ai-experience.md` (finding actions),
  `docs/ux/workbench-specification.md` (the composed course's states),
  `src/adapters/qt/AGENTS.md`.

## Acceptance

- AC1. With a report in front in Review the Comments drawer holds the
  report's chats and no file's comments: with none, how to start one; then
  a row each, in the report's order, saying what is new.
- AC2. Ask follow-up on a finding with the report in front opens its chat in
  the drawer (turned to Comments and opened), and the report keeps its
  width; the chat keeps its header, History and sessions.
- AC3. Closed, the chat is a row of the list; the row opens it again with
  its rounds. An answer seen in the drawer is read; one not seen is "New
  answer".
- AC4. A chat asked from a file's tab is still the column beside the code;
  Go to draft still brings the file's tab in front with the draft open.
- AC5. Every new state fits the drawer at 280, 300, 340 and 420 px and in
  the narrowest window: the composed course and the Qt fit sweep.
- AC6. The format check passes on the changed C++ files and clang-tidy
  reports nothing on a changed line.

## Verification

macOS arm64, dev preset (Debug), Fixture agent only. Lane commit
`5d080c23c` on main `f53965457`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_workbench_interaction` > `test_the_comments_drawer_beside_a_report`: Review with a report: `report_chats`; every other modality: notes | pass |
| AC1, AC3 | `core_agent_follow_up` > `test_a_chat_in_brief` (the question going, the answer's first line outside a fenced block without its Markdown marks, a proposal's words, a long answer cut on a whole character with an ellipsis) and `test_the_report_lists_its_chats` (rows in the report's order, each key once, none for an empty chat or another report's; answering, proposal waiting, unread, read; the three pages) | pass (it first failed: a fenced block's code line was taken as the excerpt; fixed) |
| AC3 | `application_follow_up_host`: every held chat is published in brief, by key | pass |
| AC1, AC3, AC5 | `qt_item_side_chat` > `test_the_drawer_beside_a_report_lists_its_chats`: the empty page's words, a row each with New answer, Answering… and the question going, a title in bold only when new, the place and question count, accessible name and description, rows inside a 280 px drawer with a long title wrapping, click and Return open a row's chat, rows kept when the same chats come again, the item chat in the drawer at the drawer's width with no seam, and a column again out of it | pass |
| AC5 | `qt_drawer_surfaces_fit_scale_100`, `_200`: Comments beside a report (empty) and the report's chats (four rows, long titles and paths) at 280 and 760 px in the four themes | pass |
| AC1, AC2, AC3, AC5 | `application_composed_drawer_fit_scale_100`, `_200`, `_cocoa`: new states `report-chats-empty`, `report-chat-answered` (Ask follow-up on the report with the tray on Agent: the tray turns to Comments, the chat is the drawer's with no seam, the report's width unchanged; asked and answered) and `report-chats-list` (closed: one row, one question, read), each at 280, 300, 340, 420 px and in the narrowest window; the row opens the chat with its round; the file in front again holds its comments | pass, 0 faults |
| AC2, AC3, AC4 | `application_follow_up_public_path`: the report's chat stands in the drawer beside the report; closed, it is the list's one row with its two questions, read; reopened with its sessions; the draft's chat still stands beside the code; Go to draft and the drafts as before | pass |
| AC2, AC4 | `application_report_draft_reveal_public_path`: Ask follow-up opens the chat in the drawer and the report keeps its width; its rows whole at every window width; beside the report the drawer holds its chats and no file's comments after Draft comment and with a draft open behind it; every Go to draft and Go to comment as before | pass |
| Not broken | `qt_github_conversation_panel`, `qt_composed_inline_drawer_scale_100`, `qt_workbench_window_scale_100`, `qt_side_chat_tab_and_send_scale_100`, `application_agent_keep_action_public_path` | pass |
| Docs | `python3 scripts/verify_documentation.py --root .` (board_model from the main checkout's deployed skill) | `DOCUMENTATION_OK` |
| AC6 | `_coding-standard/scripts/format.py` (clang-format 22) on every changed C++ file; `_coding-standard/scripts/tidy.py` on `report_chats.cpp`, `workbench_interaction.cpp`, `follow_up_host.cpp`, `report_chats_drawer.cpp`, `item_side_chat.cpp`, `github_conversation_panel.cpp`, `workbench_window_comments_and_threads.cpp`, `workbench_window_central_surface.cpp`, `window_follow_up.cpp`: no finding | pass |

Renders, native look (Cocoa, light, 200%), under
`/private/tmp/claude-501/-Users-jaeger-Documents-GitHub-BetterPullReview/78f52950-62e8-4272-b0ec-08fec46ca508/scratchpad/report-drawer-chats-renders/`:
`before/` (main's `comments-beside-report` and the chat column beside the
report), `after/cocoa-macos/` and `after/offscreen-fusion/` (the whole
composed course), and `compare/` (the six that show the change).

## Limits

- A row has no time of last activity: the excerpt of the last thing said
  is its activity. The host records no time a round ended.
- A chat listed is one held this window with a round, a run or a proposal.
  An item whose open session is new and empty, with earlier sessions only
  in History, has no row until it is asked again.
- A finding card's chat asked with a report in front stands in that
  report's drawer while open, but is listed only by the report that holds
  its finding.
- The production app manifest pin and the case inventories were not
  resealed (the coordinator's).

## Owner judgement

- The drawer's look beside a report (the three pages) is an intended change
  of look, not yet looked at by the owner.
