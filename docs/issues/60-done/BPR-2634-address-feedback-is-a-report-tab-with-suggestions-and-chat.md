---
schema: "implement-rfc.card.v1"
id: "BPR-2634"
title: "Address feedback is cramped in Author's drawer: make it a report in a document tab, with Ask for a suggestion on each item, one Ask for all, and a chat about each item as the review report has"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2634--BPR-2634--351d320a1a07.json","found_by":"owner, 2026-12-15: \"for address feedback I'm finding the drawer super constraining, I have to scroll forever to get to the bottom, I think it needs to move to a document tab report style. I also feel like there needs to be a way to ask agent for a suggestion on each item if we should resolve it as fix, reply only, wont fix etc, and the option to chat about them like we can in the pr review report.\" And of the suggestions: \"Should also be one ask for all\"","related_cards":["BPR-2105","BPR-2106","BPR-2108","BPR-2571","BPR-2607","BPR-2632","BPR-2633"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0128","RFC-BPR-0145"],"frontend_design":"frontend-design:frontend-design loaded before the Qt work"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "8321d00d7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_report|core_feedback_evaluation|core_feedback_workflow|core_feedback_items)$'", "detail": "core_feedback_report prints feedback-report-tests:pass: plan_feedback_suggestion asks one item whatever it has and refuses an unknown one; plan_feedback_suggestions passes over items with a disposition (resolved) or a current suggestion (suggested), asks all of them again when told to, and refuses nothing_to_ask; begin/end_feedback_suggestions mint one identity per ask, refuse a second as busy and a late answer as stale; record_feedback_suggestions replaces only the asked items' proposals, keeps every other item's, drops a proposal for an item not asked about and marks an unanswered item not evaluated; the item chat's key, subject, findings and reply are derived from the source."}}, {"criterion": "AC2", "outcome": "pass", "revision": "8321d00d7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_evaluation_desktop_public_path|local_draft|application_local_draft_desktop_public_path)$'", "detail": "The composed course runs the real local draft host with the Fixture agent: one item's ask is one read-only run whose projection names the request while it runs (Suggesting, scope item) and whose answer joins the evaluation; Ask for all is one run for the items left, Ask again for all one run for all five; a run that gives no answer leaves the evaluation equal to what it was and the request over; an answer for one item of five keeps the other items' suggestions and changes no disposition."}}, {"criterion": "AC3", "outcome": "pass", "revision": "8321d00d7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_(100|125|200)|application_composed_drawer_fit_scale_(100|200)|application_address_feedback_public_path|application_feedback_(evaluation|fix|result|response)_desktop_public_path|qt_workbench_window_scale_100)$'", "detail": "In four appearances at 280 and 760 pixel drawers and three scales: Author's Feedback tab is the summary with Open Feedback Report whole and no drawer pans; the press opens the tab Feedback on #4096 where the comparison stood, with the items inside the reading measure, Text zoom scaling the words and not the measure, and Chats about this feedback in the drawer; a draft not on GitHub closes the tab. The composed courses open the report from the header press and the summary, and showing a cited line closes it. The application's own tab host opens it in application_address_feedback_public_path."}}, {"criterion": "AC4", "outcome": "pass", "revision": "8321d00d7", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_100|application_feedback_evaluation_desktop_public_path|application_follow_up_public_path|qt_item_side_chat)$'", "detail": "The fit course: Ask again on an item, Ask for all (1) and Ask again for all (4) each dispatch the core's plan with a brief for exactly its items, nothing is asked while a request is in force, and the request shows on its button and its item; Chat hands the item to the item chat as a valid follow_up_subject, the drawer lists the chat beside the report, and a drafted reply joins the pull request's unsent replies (a failed check takes none). The composed course does the asks with the Fixture agent, then Accept all and the disposition menu decide."}}, {"criterion": "AC5", "outcome": "pass", "revision": "8321d00d7", "evidence": {"kind": "command", "command": "python3 scripts/verify_documentation.py --root . && cmake --build --preset dev --target coding-format-check && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <the 13 changed production sources>", "detail": "DOCUMENTATION_OK with the owner corrections in RFC-BPR-0122, RFC-BPR-0123 and RFC-BPR-0145 and the product contract's Address feedback amended; clang-format 22.1.8 passes on 2798 files; clang-tidy passes, with one warning left in lines this card does not touch (workbench_window_comments_and_threads.cpp, update_tour_chat_badge). architecture_boundaries, architecture_boundary_contract and architecture_boundary_entry_contract pass, and the round-trip composition digest is resealed with its note."}}]
---

# BPR-2634: Address feedback is a report tab, with suggestions and chat

## What is wrong

Feedback is a tab of Author's right drawer ([[BPR-2105]], [[BPR-2607]]). A
returned pull request has many conversations, each with its posts, the
agent's proposal, the fix report and the reply, and the drawer is a few
hundred pixels wide. The owner, 2026-12-15:

> for address feedback I'm finding the drawer super constraining, I have to
> scroll forever to get to the bottom, I think it needs to move to a
> document tab report style. I also feel like there needs to be a way to ask
> agent for a suggestion on each item if we should resolve it as fix, reply
> only, wont fix etc, and the option to chat about them like we can in the
> pr review report.

And of the suggestions: "Should also be one ask for all".

## Change

- **A report in a document tab.** Feedback opens as a report's tab where the
  comparison stands, as an agent's review report does (RFC-BPR-0128): the
  stage and its decision at the top and foot, one readable item per
  conversation, review or failed check at a reading measure, and the page's
  own scroll. Author's Feedback drawer tab keeps a short summary and **Open
  Feedback Report**. Beside the report the drawer holds its chats, as beside
  a review report.
- **Ask for a suggestion**, on each item: the agent recommends Fix, Reply
  only, Won't change, Already addressed (a failed check: Fix or Not from
  this change) or Needs your answer, with its reason. It is a proposal of
  the draft's evaluation for that item alone, so **Accept** takes it and the
  disposition menu chooses another. The other items' suggestions stay.
- **Ask for all**, on the report: one request for every open item with no
  disposition and no current suggestion. Items that have either are passed
  over; **Ask again for all**, a second button beside it, asks about every
  open item and still changes no disposition.
- **Chat**, on each item: the side chat about one review item the review
  report has, in the drawer beside the report. Draft reply's Use keeps the
  reply as the item's draft reply. Nothing is posted.
- The core decides: what an ask covers and passes over, the request's
  identity, which answer is taken, and how a suggestion joins the
  evaluation. The local draft's host runs the read-only question. Qt
  presents and sends intents.

## Acceptance

- AC1. The core plans a suggestion for one item and for all (passing over
  items with a disposition or a current suggestion unless asked again),
  mints one request identity per ask, takes only the answer of the request
  in force, and merges the proposals into the draft's evaluation without
  dropping the other items'.
- AC2. The host asks the agent one read-only question for a request, shows
  the request while it runs, and keeps its answer by the core's merge; a
  stopped or failed run leaves the evaluation as it was.
- AC3. Address feedback opens the report's tab; the report shows each item
  at the page's width; Author's Feedback tab opens it again; the drawer
  beside it holds its chats; and no drawer pans.
- AC4. Ask for a suggestion, Ask for all and Chat each dispatch from the
  report, with the Fixture agent in the composed course; Accept and the
  disposition menu still decide.
- AC5. RFC-BPR-0122, RFC-BPR-0123, RFC-BPR-0145 and the product contract
  carry the owner correction; the documentation gate, clang-format 22 and clang-tidy pass.

## Done

- Core: `src/core/include/bpr/core/feedback_report.hpp` (plans, request
  identity, the merge, phases, and the item chat's key, subject, findings
  and reply), tested by `core_feedback_report`.
- Host: `application::local_draft_workbench` begins a request when a question
  carries a suggestion scope, shows it as `Suggesting`, ends it when the run
  ends, and keeps the answer with `core::record_feedback_suggestions`.
- Qt: the items are `AuthorFeedbackPage` in the document column under the
  report tab keyed `core::feedback_report_key`; the drawer's Feedback tab is
  a summary with Open Feedback Report; each item has one tools row (Fix, Ask
  for a suggestion, Chat); Ask for all and Ask again for all stand beside
  the counts; the drawer beside the report lists the items' chats.
- App: `local_draft_desktop::suggest_feedback`, and `window_follow_up.cpp`
  opens the item chat on a feedback item and routes Use on its drafted reply.

## Owner verdict

Rejected, 2026-12-15: attended session `1383867aa474bfce9a9ad3b23425532b`,
candidate `feedback-ask-all` (Ask for all, Ask again for all, Accept all).
The owner's note and the change it asks for are [[BPR-2639]]. The session's
other four questions (the report tab, one item's ask, the item chat, code
closing the report) came back unanswered and stay open.

## Left for the owner

A look at the report on a frozen tests-on build with the Fixture agent. In a
local draft a code link or Show lines closes the report's tab, because a
local draft has no file tabs; Open Feedback Report brings it back as it was
scrolled. Whether that is acceptable, or the report should stay open beside
the code, is the owner's to say.

The application's own wiring of Chat on a feedback item (the follow-up host
opening on the item's subject, and Use on a drafted reply) is covered at the
core and at the window, not by a composed course with the follow-up host.
