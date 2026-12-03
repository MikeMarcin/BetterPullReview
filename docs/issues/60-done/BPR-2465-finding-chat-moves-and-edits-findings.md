---
schema: "implement-rfc.card.v1"
id: "BPR-2465"
title: "A finding's chat can move and change the finding and its draft comment"
status: "Done"
rfcs: []
depends_on: ["BPR-2231", "BPR-2286", "BPR-2322", "BPR-2325", "BPR-2376", "BPR-2414", "BPR-2443", "BPR-2454", "BPR-2457", "BPR-2458"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"9baaab014","reservation":"docs/issues/_reservations/BPR-2465--BPR-2465--4383504680f6.json","origin":"owner, 2026-12-01: \"I had a PR review report that had a finding on a line (call it N) that also mentioned a similar finding on line (M). The issue is line N was off-hunk and M was on hunk so I opened the chat for that finding and asked it to retarget to comment to line M. And it said it couldn't do that. Furthermore I think it's silly that chat about a finding can only update the comment and not the report finding itself. I think both are totally valid things to want to ask deeper questions about and update and that findings should be able to be moved as a result even.\"","related_rfcs":["RFC-BPR-0130","RFC-BPR-0128","RFC-BPR-0127"],"related":["BPR-2363","BPR-2370","BPR-1735","BPR-1736"],"frontend_design":"frontend-design:frontend-design loaded before the proposal card and the report's history line; no new visual language (the chat's proposal frame, the draft warning's ink, the report's under-row line)","acceptance":["AC1","AC2","AC3","AC4","AC5","AC6","AC7","AC8"]}
acceptance: []
---

# BPR-2465: A finding's chat can move and change the finding and its draft comment

## The owner's words

2026-12-01: "I had a PR review report that had a finding on a line (call it
N) that also mentioned a similar finding on line (M). The issue is line N was
off-hunk and M was on hunk so I opened the chat for that finding and asked it
to retarget to comment to line M. And it said it couldn't do that.
Furthermore I think it's silly that chat about a finding can only update the
comment and not the report finding itself. I think both are totally valid
things to want to ask deeper questions about and update and that findings
should be able to be moved as a result even."

## What was there

- A finding's side chat (`core::follow_up_state`, [[BPR-2286]], [[BPR-2322]])
  could change one thing: the suggested comment's words, through the Update
  suggested comment button, whose round answers with only the new text
  (`follow_up_apply::update_suggestion`). A question was told "nothing is
  posted from this answer" and had no way to propose anything.
- The retarget was refused by the agent because nothing in its instructions
  or its message let it move anything: the place was the report's own text
  (`core::report_finding::Path`, `First`, `Last`, read from the answer's
  Markdown), which no state overlaid, and a draft's line could only be
  changed in the drawer ([[BPR-2454]]'s Move on the draft itself).
- An updated suggested comment was kept only in the window
  (`FollowUpRevisions`), so it was lost at a restart unless a draft had been
  made from it.

## What it is now

- **The agent proposes; the reviewer applies.** A round about a report's
  finding carries the finding as the report shows it (place, label, title,
  explanation, comment, and where GitHub attaches a comment in the file) and
  says what may change and the one block to answer with:
  a `bpr-finding-edit` fence holding
  `{"schema":"bpr.finding-edit.v1"}` with any of `path`, `first_line`,
  `last_line`, `applies_to`, `label`, `title`, `explanation`, `comment`. The
  chat's instructions say a move is proposed, never refused.
- **The core decides** (`core/finding_edit`): reads the block with the core's
  strict JSON reader, plans it against the finding as it stands, judges the
  place (the file is one the pull request changes; the lines are ones the
  head has; `place_on_github_diff` says whether GitHub attaches a comment
  there, and `nearest_commentable_line` names the nearest line that does)
  and decides what an Apply changes. A line GitHub cannot attach to is
  allowed and said to be: the draft shows [[BPR-2454]]'s warning with Move,
  Place nearby and Post on file. A file outside the pull request, a line the
  head does not have and lines still being read are not applied.
- **The proposal is a card in the chat**: each part that changes, Before and
  After; what the new place takes; two choices, Finding in the report and
  Its comment, both on by default (the agent's `applies_to` is the first
  choice); Apply and Discard.
- **Apply** keeps the edit and moves the draft. The finding's edit is a
  `core::finding_edit_record` over the stored answer, in the sessions store
  (`agent_finding_edits`); the answer is never rewritten. The draft the
  finding made follows its comment as [[BPR-2454]]'s Move moves one: the new
  draft is made first on the new line, then the old one is deleted, and it
  joins the review the old one was in. A draft the reviewer changed keeps
  their words, and the finding offers Update draft ([[BPR-2376]]).
- **The report says what the reviewer did**: the finding is drawn as it
  stands (place, label and its tone, title, explanation; the tally counts it
  under its label now), and one line under its keep action says "Moved from
  line 3 by you.", "Edited by you.", "Its comment goes on lines 14-15." with
  Restore original, which drops the edit. View source still shows the answer
  as the agent wrote it.
- An Update suggested comment used on a report's finding is kept the same
  way, so it survives a restart.

## Decisions made for the owner (conservative; say if you want another)

- Only a report's finding is editable from its chat. A finding card with no
  report, a draft's chat and a thread's chat are as they were.
- A line GitHub cannot attach to is allowed with a warning, not refused,
  because the reviewer may still want the finding there and the draft has
  its own fixes. A file outside the pull request or a line the head does not
  have is refused.
- Restore original restores the finding in the report. A draft already made
  from it is the reviewer's and stays where it is; the status bar says so.
- A suggested change (a `suggestion` block) moved with its comment and not
  rewritten is flagged on the card ("was written for …"), not dropped.

## Change

- Core: `finding_edit.hpp/.cpp` (new: the block, the place's judgement, the
  plan, the application, the record and its memory, the history and its
  words, `edit_report`); `agent_follow_up` (the subject's `Finding` and
  commentable lines, the edit instructions, `follow_up_state::Edit`,
  `judge_follow_up_edit`, `apply_follow_up_edit`, `discard_follow_up_edit`,
  `follow_up_apply::edit_finding` for the log); `chat_transcript`
  (`chat_finding_edit_proposal`); `report_chats` (a waiting edit is a
  proposal waiting); `operation_diagnosis` (`apply=edit_finding`).
- Application: `follow_up_host` (`set_target_facts`, `judge_edits`,
  `apply_edit`, `discard_edit`); `finding_edit_host` (new) and its store
  port.
- SQLite: `agent_finding_edits` in `agent-sessions.sqlite3`
  (`make_finding_edit_store`); cleared with the other agent sessions.
- Qt: `item_side_chat` (the proposal card, `ApplyEdit` and `DiscardEdit`
  intents, refusal and place words); `agent_report_view` (`set_edit_source`,
  `refresh_edits`, `set_restore_dispatch`, `finding_history`,
  `report_draft::Finding` and `Written`); `report_page` (the edited finding,
  the history line, `report_link::restore_original`).
- App: `window_follow_up.cpp` (`report_finding_subject`, `target_facts_of`,
  `apply_follow_up_edit`, `restore_finding`), `window_quick_ask.cpp`
  (`move_finding_draft`, the report's edit source), construction, shutdown,
  and the diff-lines answer judging waiting proposals.
- Fixture agent: Review src/engine/renderer.h answers a report whose first
  finding is on line 3 (off the diff's hunk) and names line 7 (on it); a
  follow-up asked to move, retarget, relabel, retitle or reword proposes the
  change.
- Docs: `docs/ux/ai-experience.md` (finding actions),
  `docs/architecture/ai-agent-boundary.md` (session semantics).

## Acceptance

- AC1. The core reads the block, judges the place, plans and applies a
  proposal for the finding, its comment or both, and keeps the edit apart
  from the agent's text with its history.
- AC2. The hosts publish the proposal, judge its place when it settles, when
  the facts change and on Apply, log the Apply, and keep edits past a
  restart.
- AC3. The chat shows the proposal before and after with its choices, Apply
  and Discard, at the column's narrowest; the report draws an edited finding
  as it stands, says so and offers Restore original.
- AC4. Through the window with the Fixture agent: a finding off the hunk at
  line 3, "retarget this to line 7", Apply; the finding and its draft are at
  line 7, GitHub attaches it, the report says it was moved, a restart keeps
  it, and Restore original brings the agent's own back.
- AC5. The chat's instructions and message tell the agent what it can change
  and the schema; the Fixture agent answers such requests.
- AC6. The proposal waiting in the drawer fits at every drawer width (the
  composed course).
- AC7. Format, tidy and the architecture boundaries pass.
- AC8. Nothing existing breaks: the follow-up, report, keep-action and
  unattachable-comment courses.

## Verification

macOS arm64, dev preset (Debug), Fixture agent only. Lane branch
`worktree-agent-ad4fd2a7323dc78ea` over main `1e2141adc` (merged before the
final runs).

| Criterion | Check | Result |
|---|---|---|
| Found | `core::follow_up_instructions` and `ask_follow_up`'s message before the change: a question is told "nothing is posted from this answer" and nothing names a block or a place it may change; the only apply is `update_suggestion`, whose answer is the comment's text | the refusal the owner saw |
| AC1 | `core_finding_edit` (dev and core-only): the block read (a move, every member, a path alone, the last of two blocks, eight unreadable shapes); the place judged (attachable, the hunk's edge, unattachable with the nearest line, a range partly outside, no such line, not in the pull request, the file, reading, unverified, malformed); the plan (both by default, the agent's scope, nothing changes, too long, a malformed place, a refused place still shown, a suggestion moved with its comment); Apply for both, the finding alone, the comment alone, a finding that changed meanwhile, a scope that changes nothing, reading, a file gone, a line gone, an unattachable line applied; the record, its history words and its bounded memory; `edit_report` (place, label, tone, title, explanation, the tally); the follow-up state from question to Apply, Discard, refresh, restore and an item that is no report finding | pass |
| AC1 | `core_agent_follow_up`, `core_chat_transcript`, `core_operation_diagnosis` (dev and core-only) | pass |
| AC2 | `application_follow_up_host`: the proposal published with its round, its place judged by the window's facts when it settles (reading), again when told the facts changed (attachable, published once), stale and waiting Applies refused, Apply for the finding alone, every Apply an `agent.side_chat` line `apply=edit_finding` with its refusal and no word or path, Discard, a closed chat; the finding edit host: remembered before the store answers, read once, adopted under what was remembered, written in order, an empty record restores, a record beyond its bounds refused, nothing after shutdown | pass |
| AC2 | `sqlite_agent_setup_storage`: `agent_finding_edits` reads back a moved, a reworded (an emptied explanation empty, an absent part absent) and a file's finding after a restart, least recently changed first; a restored finding has no row; a title beyond its bound is refused by the store and by the schema; a row made invalid behind the store is left out; finding cards and preferences untouched | pass |
| AC3 | `qt_item_side_chat` > `test_a_finding_chat_proposes_a_change_the_person_applies` (the card at the column's narrowest, 260 px: place before and after, Checking, attachable, the unattachable warning naming the draft's fixes, no such line with Apply waiting and the keyboard on Discard, label, title, explanation and comment before and after, the two choices and what Apply's tooltip says for each, each press an intent with its scope, the card waiting while a round runs, every refusal's words) and `test_the_report_says_a_finding_was_moved_or_edited` (the page and the view: the place, label and history line with Restore original once; the keep action at the comment's place and words under the same key; a finding moved alone; a finding moved to its file kept locally; Restore original as an intent, announced) | pass (first run failed twice: the place line of the card before was read for a card with no place, and "%n line(s)" was not pluralised; both fixed) |
| AC3 | `qt_agent_report_view`, `qt_chat_transcript_view`, `qt_agent_finding_cards_restart`, `qt_drawer_surfaces_fit_scale_100` | pass |
| AC4, AC5 | `application_finding_edit_public_path` (new, nested-folders #21, `src/engine/renderer.h`, whose GitHub diff begins at line 4): Review src/engine/renderer.h, Draft comment on line 3, Ask follow-up; "make it a nitpick" shown and discarded; "move it to line 40" says the file has 16 lines and Apply waits; "retarget this to line 7" shows renderer.h:3 to renderer.h:7 and "GitHub can attach a comment to line 7."; nothing moves before Apply; Apply: the finding at line 7 with "Moved from line 3 by you. Restore original", the draft on line 7 with its words and no placement warning, the draft on line 3 gone, still Drafted, nothing published; the second finding moved for the finding alone to line 2 (unattachable, nearest 4): the report says "Its comment goes on lines 14-15."; the application closed and started again on the same data: both findings where the reviewer left them and the draft on line 7; Restore original: line 3 again, the draft left where it is | pass (5 runs) |
| AC6 | `application_composed_drawer_fit_scale_100`, `_scale_200`, `_cocoa`: new state `report-chat-proposed-change` (the proposal waiting in the drawer beside the report, with its choices, before Apply or Discard) at 280, 300, 340, 420 px and in the narrowest window | pass, 0 faults (the Cocoa variant first found 5: the two check boxes cut by their row and drawn over each other where it wrapped; laid out by their own rects, `WA_LayoutUsesWidgetRect`) |
| AC7 | `_coding-standard/scripts/format_check.py` (clang-format 22.1.8) on the 34 changed C++ files; `_coding-standard/scripts/tidy.py` on `finding_edit.cpp`, `agent_follow_up.cpp`, `chat_transcript.cpp`, `report_chats.cpp`, `operation_diagnosis.cpp`, `finding_edit_host.cpp`, `follow_up_host.cpp`, `agent_setup_store.cpp`, `item_side_chat.cpp`, `agent_report_view.cpp`, `report_page.cpp`, `window_follow_up.cpp`, `window_quick_ask.cpp`, the new and changed tests and `fixture_agent_main.cpp` | pass (three findings on new lines fixed: a const local returned, a moved-from optional in a loop, a static `QString` in the course) |
| AC7 | `architecture_boundaries`, `architecture_boundary_contract` (core-only preset) | pass |
| AC8 | `application_follow_up_public_path`, `application_report_draft_reveal_public_path`, `application_agent_keep_action_public_path`, `application_review_report_public_path`, `application_unattachable_comment_public_path` | pass (the follow-up course failed once in six runs at "the reply is in the thread's reply composer", the thread's Draft reply step, which this change does not touch; it passed the three runs after) |
| Pin | `application_review_round_trip_composition_contract`: the production application manifest digest resealed over main's `67230cad…` to `e541d664…` with its note; private drafts and a local store only | pass |
| Docs | `python3 scripts/verify_documentation.py --root .` (board model from the main checkout's deployed skill) | `DOCUMENTATION_OK` |

Renders: the course's own (`BPR_FINDING_EDIT_RENDER_ROOT`, offscreen) and the
composed course's Cocoa renders of `report-chat-proposed-change`
(`BPR_NATIVE_LOOK=1`, light, 200%) in the lane's scratch folders
`finding-edit-renders/` and `composed-renders/cocoa-macos/`.

## Limits

- Only a report's finding can be changed from its chat. A finding card the
  Agent tab shows with no report, a draft's chat and a thread's chat are as
  they were.
- The chat's own conversation does not come back with a waiting proposal
  after a restart: a proposal is applied or discarded in the session it was
  made in. The applied edits come back.
- The follow-up key of a card's finding differs before and after a restart
  (a live delivery, then the restored one), as before this card: the chat's
  rounds are found under the item's sessions, not by that key.
- Restore original does not move a draft back; a suggested change moved with
  its comment is flagged, not rewritten.
- A place on the base side, or on an earlier commit of a filtered diff, is
  not proposed or judged: a finding's lines are the head's.
- Where no merge base is known the line is not checked until a draft is made
  there (the card says so).
- A real agent's use of the block is not exercised here: only the Fixture
  agent ran. The instructions and the message name the block and its
  members.
- `test_network_isolation_manifest` was not run to a pass in the lane: it
  inspects every test executable and the lane built only its own
  (`gh_cli_git_smart_transport` was not built). The new course has its
  `WINDOWS_UNCONTAINED_TESTS` entry.
- Windows and Linux were not built.

## Owner judgement

- The proposal card's look and words, and the report's history line with
  Restore original, are new and not yet looked at by the owner: frozen build
  `/Users/jaeger/BPR-attended/finding-chat-edits-v001.5htwojlv` (nested-folders-v1 on `src/engine/renderer.h`, Fixture agent only; SESSION_LINE: Frozen from 7f76f19528be “Lay the proposed change's choices out by their own rects (BPR-2465)” (2026-12-01T22:36:12-08:00), HEAD of worktree-agent-ad4fd2a7323dc78ea at freeze.). Attended-review session 579df6cb21a3d272f21085a8ab640aac, state `/Users/jaeger/BPR-attended/review-state-bpr-2465-v001/attended-review`, two questions prepared and ready, not served, no verdict..
