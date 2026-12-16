---
schema: "implement-rfc.card.v1"
id: "BPR-2653"
title: "Author's Tour and Feedback drawer tabs give way to buttons in the Workflow"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2652--BPR-2653--78cfaed553ef.json","found_by":"owner, 2026-12-16, after accepting every candidate of attended session 29993bc4f280f1f875d47937854b3b35: \"I'm not sure that the tour drawer tab or feedback drawer tab justify their existence anymore. Both could just be opened from a button in workflow I think.\" And: \"in author that is, in review tour tab is still fine.\"","related_cards":["BPR-2634","BPR-2639","BPR-2642","BPR-2643","BPR-2644","BPR-2645","BPR-2652","BPR-2458","BPR-2448","BPR-2196"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0133","RFC-BPR-0145"],"frontend_design":"frontend-design:frontend-design loaded before the Workflow rows were designed"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "3019bd5e7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_drawer_tabs|core_feedback_workflow|core_tour_authoring|core_author_mode)$'", "detail": "All four pass. core_drawer_tabs: beside a file Author has Workflow and Agent for every tour content, with no Tour, Comments or Chats; Tour is in Author's drawer only as the tour's own tab's chats; Review keeps its Tour tab for an invitation and a follower; a Tour tab remembered from Review gives way to Workflow in Author; Tour asked for in Author, by a turn or a gesture, is remembered and not turned to, and every other tab still turns. core_feedback_workflow (test_the_workflow_row): no row for a draft not on GitHub; Not read yet; The feedback, 4 to answer; The proposal, 4 to answer, 3 undecided; Changes and replies, 4 to answer, all decided; Nothing to answer; Published; Conversations not read; the row heads On GitHub before the update and the push, holds nothing back, and its mark is not yet, under way, done or, with a recovery task, stopped. core_tour_authoring (a_tour_is_followed_in_review): every mode follows in Review, and only a place asked for by the tour's own surface keeps Author."}}, {"criterion": "AC2", "outcome": "pass", "revision": "3019bd5e7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_drawer_tabs_scale_(100|200)|qt_workbench_window_scale_100|qt_workbench_tour_way_out|qt_drawer_surfaces_fit_scale_(100|125|200)|qt_hide_drawers_every_mode|qt_local_draft_window|qt_tour_chat_in_tab|qt_discuss_every_mode)$'", "detail": "All pass, offscreen. qt_drawer_tabs (test_author_comes_back_as_it_was_left): Author's row is Workflow and Agent by name, with no Tour and no Feedback tab; Tour asked for by a turn, a gesture or the tray's own row behind Author's header leaves Workflow in front and is remembered for Review; the Review tour row's Prepare tour opens the tour's tab in Author; the author's Review keeps Comments, Tour and Agent and its Tour tab turns to the author's view of the tour; Review left on Tour comes back on it past Author's Workflow; a place asked for by the tour's own surface keeps Author, and a tour followed from Author is followed in Review on its Tour tab. qt_workbench_window: two tabs, the core's tabs hold no Tour, the row's button reads Prepare tour, and a pull request with no draft has no Feedback row. qt_drawer_surfaces_fit at 280 and 760 in four themes: an associated draft has the Feedback row and no Feedback tab; a diverged branch's recovery stands under the row, whole; Open Feedback Report is whole; the row says The feedback, 4 to answer with the read's counts in its tooltip; pressed, the report stands where the comparison stood and the drawer holds Chats about this feedback; with the report closed the row offers it again; a draft not on GitHub has no row. qt_hide_drawers_every_mode presses the row's button with the keyboard where the press left it. qt_local_draft_window holds every Workflow tooltip to one short sentence."}}, {"criterion": "AC3", "outcome": "pass", "revision": "3019bd5e7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_(evaluation|fix|result|response)_desktop_public_path|application_address_feedback_public_path|application_local_draft_(desktop|author_desktop|tour_desktop|check_desktop|tour_draft_feedback|self_review_desktop|publication_desktop|workflow_desktop)_public_path|application_local_tour_publish_desktop_public_path|application_update_from_target_desktop_public_path|application_composed_drawer_fit_scale_(100|200)|application_review_tour_composition_(public_path|scale_125|scale_200)|application_review_tour_(link|others_draft|page_home)_public_path|application_review_tour_writing|application_review_tour_publication_(native|stop|home-open|push|manual)|application_drafted_tour_publication_github-com|application_tour_chat_queue_(stop|whole_tour|local_draft)_public_path|application_review_round_trip_composition_contract)$'", "detail": "All pass, offscreen, with the Fixture agent. The feedback courses open the report from the Workflow's Feedback row; the evaluation course reads Feedback: The feedback, 4 to answer and, after Accept all, Feedback: The proposal, 4 to answer, all decided. The attended Address feedback stage in src/app/main.cpp is unchanged and now prints tab=Workflow for an associated draft, which address_feedback_public_path.py expects. The composed drawer course and the tour composition course hold a stop's place in Author with Workflow and Agent beside the code and the tour's tab in the strip, and follow, accept and Edit tour in Review. No file under src/app changed, so the round-trip composition digest stands and its contract passes. Not in this run: application_review_tour_cold_import_public_path fails at \"reopened tour's exact source and receipt observation settle\" on this lane and on main 69f059a3a's sources alike (checked by restoring main's src/core and src/adapters/qt and the course), and the Cocoa courses were not run on the shared desktop."}}, {"criterion": "AC4", "outcome": "pass", "revision": "3019bd5e7", "evidence": {"kind": "command", "command": "PYTHONPATH=.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root . && python3 _coding-standard/scripts/format.py --dry-run <changed C++ files> && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <changed src .cpp files>", "detail": "DOCUMENTATION_OK; clang-format 22.1.8 reports the 32 changed C++ files formatted; clang-tidy passed on the ten changed source files. RFC-BPR-0122, 0123, 0133 and 0145 and docs/design/local-draft-workflow-v2 carry the owner's correction of 2026-12-16 in the owner's words; the product contract, the workbench specification and src/adapters/qt/AGENTS.md say Author's drawer is Workflow and Agent. The verdicts of session 29993bc4f280f1f875d47937854b3b35 are on BPR-2642, BPR-2643, BPR-2644 and BPR-2645."}}]
---

# BPR-2653: Author's Workflow opens the tour and the Feedback report

## What the owner asked

After accepting every candidate of attended session
`29993bc4f280f1f875d47937854b3b35`, 2026-12-16, the owner said:

> I'm not sure that the tour drawer tab or feedback drawer tab justify their
> existence anymore. Both could just be opened from a button in workflow I
> think.

And, asked where: "in author that is, in review tour tab is still fine."

Author's drawer beside the code had four tabs: Workflow, Tour, Agent and,
for a draft associated with a pull request, Feedback. Since [[BPR-2634]]
the Feedback tab was a summary with one button, and since RFC-BPR-0133 the
tour is written in its own tab, so each drawer tab mostly pointed at a
document.

## Change

- **Author's drawer is Workflow and Agent.** `core::decide_drawer_tabs`
  gives Author's code context those two whatever the tour is. The Feedback
  tab was Qt's own fourth tab and is removed with its summary page.
- **Review tour row** (Prepare section; it was already there). Its line is
  the tour's state: "Not started", "Draft, 2 stops, 1 to accept" or
  "Published". Its button is **Prepare tour** (was Prepare) or **Open
  tour**, and opens the tour's tab.
- **Feedback row** (new; the head of On GitHub, before the update from the
  target and the push), for a draft associated with a pull request. Its
  line is the stage and what is left: "Not read yet", "The feedback, 4 to
  answer", "The proposal, 4 to answer, 3 undecided", "Changes and replies,
  4 to answer, all decided", "Published", "Nothing to answer",
  "Conversations not read". Its tooltip has the read's counts in full. Its
  button is **Open Feedback Report**. The core decides it
  (`decide_feedback_workflow_row`, `feedback_row_words`,
  `with_feedback_row`).
- **A recovery task stays in the drawer.** While the branch must be
  recovered the Feedback row is marked stopped and the branch's standing
  and steps are written under it in the danger ink, as the tab's summary
  showed them.
- **Chats are where they were.** "Chats about this feedback" are the
  drawer's one tab, Chats, beside the report ([[BPR-2634]]); the tour's
  chats are the drawer's one tab, Tour, beside the tour's tab (the owner,
  2026-12-01: "there should be only tour when the tour document is
  active"). Neither was a tab of Author's own row.
- **Review keeps Comments, Tour and Agent.** The tray's row behind Author's
  header keeps Review's tabs, so a Review left on Tour comes back on it
  past Author's Workflow. Author's Agent tab is the tray's own, as before.
- **A tour is followed in Review.** `core::tour_follow_mode`: Start tour, a
  tour's link, Open in tour and Import asked for in Author put the window
  in Review, where the follower is. A stop's place pressed in the tour's
  own tab still opens the file's tab in Author. The Tour tab asked for
  while Author's row shows is remembered for Review and turns nothing
  (`core::route_drawer_tab`).

## Where each piece of state went

| The tab showed | Now |
|---|---|
| Feedback: the stage | The Feedback row's line, and the report's strip |
| Feedback: the counts | Items to answer and undecided on the row's line; the full counts in its tooltip and the report's head |
| Feedback: the branch's standing | Under the row while it is a recovery task; otherwise the report's head |
| Feedback: Open Feedback Report | The Feedback row's button |
| "Chats about this feedback" | Unchanged: the drawer's Chats tab beside the report |
| Tour: the invitation and Prepare review tour | The Review tour row's "Not started" and **Prepare tour** |
| Tour: the author's route with Accept and Edit tour | The tour's tab (the stops, their readiness, Accept); the count to accept on the Review tour row; the follower itself in Review's Tour tab |
| Tour: the tour's chats beside the tour's tab | Unchanged: the drawer's Tour tab beside the tour's tab |

## Acceptance

- AC1. The core decides Author's drawer tabs, where a Tour tab asked for in
  Author goes, the mode a tour is followed in, and the Feedback row.
- AC2. In the window Author has no Tour and no Feedback drawer tab, the
  Workflow's buttons open the tour's tab and the Feedback report, the
  report's chats stay reachable beside it, and Review keeps its Tour tab.
- AC3. The courses that selected those drawer tabs pass on the new flow.
- AC4. The RFCs, the design, the product contract and the workbench
  specification record the correction; the session's verdicts are on their
  cards; the documentation gate, clang-format 22 and clang-tidy pass.

## Done

- Core: `decide_drawer_tabs` and `route_drawer_tab` (`drawer_tabs`);
  `feedback_workflow_row`, `decide_feedback_workflow_row`,
  `feedback_row_words` and `with_feedback_row` (`feedback_workflow`);
  `tour_follow_mode` (`tour_authoring`).
- Qt: Author's row built with two tabs; `AuthorFeedbackSummary` and its
  labels removed; `local_draft_workflow_area::present_feedback` and
  `set_feedback_dispatch` draw the row; `workbench_window::feedback_row_view`
  gives it the window's words; `follow_tour` asks the core for the mode.
- Courses: the four feedback courses, the Address feedback course's
  expectation, the drawer fit course, the composed drawer course and the tour
  composition course. `src/app` is unchanged: no digest to reseal.
- Docs: the owner's correction in RFC-BPR-0122, 0123, 0133, 0145 and
  `docs/design/local-draft-workflow-v2`; the product contract; the workbench
  specification; `src/adapters/qt/AGENTS.md`; the verdicts on BPR-2642 to
  BPR-2645.

## Left for the owner

A look on a frozen tests-on build with the Fixture agent, on a pull request
with a tour opened as a local draft with a worktree. No attended session
was prepared by this card. It should show:

- In Author, beside a file, the drawer's tabs are **Workflow** and
  **Agent** and nothing else.
- Under Prepare, **Review tour** says where the tour stands and its button
  (**Prepare tour** or **Open tour**) opens the tour's tab; beside that tab
  the drawer's one tab is Tour, with the tour's chats.
- Under On GitHub, **Feedback** says the stage and what is left, and **Open
  Feedback Report** opens the report; beside it the drawer's one tab is
  Chats, with "Chats about this feedback".
- In Review the drawer still has Comments, Tour and Agent, and the tour is
  followed there.

For that look:

- A stop's place pressed in the tour's tab opens the file in Author with
  Workflow beside it, and no follower. Before, Author's Tour tab followed
  the tour there. Stepping through stops beside the code is Review's.
- Start tour, a tour's link and Open in tour asked for in Author now move
  the window to Review.
- Beside the tour's tab the drawer's one tab is still named Tour (the
  owner, 2026-12-01). The correction was read as being about Author's own
  row beside the code.
- The Feedback row writes a branch's standing only while it must be
  recovered. A branch that needs nothing is said in the report's head.

Not covered: `application_review_tour_cold_import_public_path` fails on
main's sources as on this lane, at its reopened window's first stop, and
was left as it is. `tests/workbench_case_inventory.json` names a source
hash that was already stale on main; this card did not refresh it.

## Owner verdict

Attended session `c3f933817d9fd41bb81f6300ad291ebb`, 2026-12-16, on a frozen
tests-on build of main `dfaa6ccbc`. The owner accepted all six of its
candidates.

| Candidate | Outcome | The owner |
|---|---|---|
| `author-drawer-two-tabs` | Accepted | No note. |
| `workflow-review-tour-row` | Accepted | No note. |
| `workflow-feedback-row` | Accepted | No note. |
| `tour-follow-mode` | Accepted | No note. Only a stop's place staying in Author could be shown; the fixture had no published tour to follow. |
| `review-drawer-tabs` | Accepted | No note. |
