---
schema: "implement-rfc.card.v1"
id: "BPR-2644"
title: "The tour's document tab stays open in Review and Discuss when it should be Author's alone"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2642--BPR-2645--55179efdc083.json","found_by":"owner, 2026-12-16, rejecting candidate tour-tab-close in attended session 9f8c59baa19939056007b3a5d8230194: \"The tour tab closes but tour tab stays open in review and discuss when it should be author only.\"","related_cards":["BPR-2639","BPR-2643","BPR-2642","BPR-2446","BPR-2458"],"related_rfcs":["RFC-BPR-0133","RFC-BPR-0122"],"frontend_design":"frontend-design:frontend-design loaded before the tab's lifetime was designed"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"ca7ed73c6","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_author_tab|core_document_tabs|core_feedback_report|core_drawer_tabs)$'","detail":"All four pass. core_author_tab prints author-tab-tests:pass: in Author an open tour stays and a closed one stays closed; leaving Author closes the tab and keeps that it was open, whether it was behind and where it stood; outside Author it stays closed and kept, and a tab that shows up there closes; returning opens it once, in front or behind as left, at its place; a tour closed in Author stays closed through Review and back; with tour writing not offered it closes and nothing is kept; the page stands in Author alone; Feedback's report has the same decision. core_document_tabs (test_an_author_document_comes_back_where_it_stood): a place is the nearest code tab to the left, a document between is no place; the report and the tour come back after the first file past each other with the tour in front; a tour that stood first comes back first, behind; with its code tab gone it opens after the active tab."}},{"criterion":"AC2","outcome":"pass","revision":"ca7ed73c6","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_workbench_tour_way_out|qt_workbench_window_scale_100|qt_document_tabs_scale_100)$'","detail":"All pass. test_the_tours_tab_is_authors, on the core's own tab transition as the host: Prepare review tour from Review enters Author with the tab in front after the first file; Review, Discuss and Overview each leave the strip with no tour's tab and the tour in the drawer; each return to Author brings it back in front after the first file, also when the second file was brought in front in Review; a tab left behind the code comes back behind it; the strip's close control (tooltip Close tour) closes it and it stays closed through Review and Discuss and back; Edit tour from Review enters Author with the tab; with writing no longer offered the tab closes and nothing is kept. The retarget course now asserts the tab leaves in Review and returns in Author."}},{"criterion":"AC3","outcome":"pass","revision":"ca7ed73c6","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_(100|200)|qt_local_draft_window|qt_chat_expansion_scale_100|qt_drawer_tabs_scale_100|qt_drawer_parts_scale_100|qt_tour_chat_in_tab|qt_workbench_window_scale_200|application_(review_tour_composition_public_path|review_tour_page_home_public_path|local_draft_tour_desktop_public_path|feedback_evaluation_desktop_public_path|address_feedback_public_path|agent_chat_composition_contract|agent_invocation_composition_contract|review_tour_publication_native|review_tour_publication_home-open|drafted_tour_publication_github-com|dependable_session_public_path|local_draft_check_desktop_public_path|local_draft_tour_draft_feedback_public_path|local_draft_self_review_desktop_public_path|feedback_response_desktop_public_path|update_from_target_desktop_public_path|ask_menu_public_path|tour_feedback_queue_public_path|tour_chat_queue_stop_public_path|tour_chat_queue_whole_tour_public_path|tour_chat_queue_local_draft_public_path|composed_drawer_fit_scale_(100|200)|composed_drawer_fit_cocoa))$'","detail":"All pass. application_composed_drawer_fit asserts Review takes the tour's tab and its chat out of the strip and Author brings them back with Tour alone in the drawer; the drawer-context swaps run the file and report in Review and the tour in Author, and keep the half-typed words and the drawer's width. application_local_draft_tour_desktop_public_path leaves Author (with the tour's tab and its chat) for Overview and finds the tab and chat back in Author."}},{"criterion":"AC4","outcome":"pass","revision":"ca7ed73c6","evidence":{"kind":"command","command":"PYTHONPATH=/Users/jaeger/Documents/GitHub/BetterPullReview/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root . && python3 _coding-standard/scripts/format.py --dry-run <the 15 changed C++ files> && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <the six changed production sources>","detail":"DOCUMENTATION_OK; clang-format 22.1.8 leaves the changed files as they are; clang-tidy passed with warnings as errors on author_tab.cpp, document_tabs.cpp, feedback_report.cpp, workbench_window_author_mode.cpp, workbench_window_address_feedback.cpp and workbench_window_comments_and_threads.cpp (whose pre-existing clang-analyzer null report in update_tour_chat_badge, present on main, is quieted). RFC-BPR-0133 has the owner correction of 2026-12-16 quoting the note and strikes the sentence it reverses; the product contract and the workbench specification say the same; the BPR-2639 card's verdict table records the rejection."}}]
---

# BPR-2644: The tour's tab is Author's alone

## What is wrong

RFC-BPR-0133 decided that "the author who chooses Review with the tab in
front keeps the tab and its chats", and [[BPR-2639]] left the tour's tab
that way when it made Feedback's report Author's. The owner rejected
candidate `tour-tab-close` in attended session
`9f8c59baa19939056007b3a5d8230194`, 2026-12-16:

> The tour tab closes but tour tab stays open in review and discuss when it
> should be author only.

The tour's document tab lived in the window's one strip, which Review and
Author share, and nothing took it out when the mode changed.

## Two tour surfaces

- **The tour's tab** ("Tour of #N") is where the author writes the tour
  (RFC-BPR-0133, stages 1 and 4). It is the author's alone and is what this
  card changes.
- **The follower** is the drawer's Tour tab beside the code: anyone,
  the author included, follows a tour there in Review ("Following a tour
  stays in the drawer"). It is not a document tab and is unchanged.

## Change

- **One decision for both Author documents.** `core::decide_author_tab`
  (`bpr/core/author_tab.hpp`) is [[BPR-2639]]'s `decide_feedback_report_tab`
  generalised; Feedback's report keeps its names as aliases of it. Leaving
  Author closes the tab and keeps that it was open, whether it stood behind
  the tab in front, and where; returning opens it once as it was left; a tab
  closed in Author stays closed; with the document not offered (tour writing
  not the account's) it closes and nothing is kept.
- **Its place among the code's tabs.** `core::document_tab_place` is the
  nearest code tab to the tab's left (`document_tab_place_of`).
  `open_report_tab_intent` and `open_tour_tab_intent` take `Place` and
  `Front`: the tab opens right after that code tab, past any document already
  back beside it, or first when it stood first; when that code tab has closed
  meanwhile, after the active tab. Feedback's report gains the same.
- **The window.** `settle_author_tab` performs the decision for the report
  and the tour from `apply_author_surface`, `publish(tabs)` and
  `apply_tour_authoring` (which already closed the tab when writing was no
  longer offered). The tour's document stands in Author alone
  (`author_tab_stands`), whatever the strip holds until the host answers.
  Opening the tour from anywhere (Prepare review tour, Edit tour, Open tour,
  Add tour stop, a tour chat) enters Author as before and owes nothing kept.
- **Unchanged:** the strip's close control at rest, Close tour and Close
  review tour ([[BPR-2639]]); a local draft's tour's tab closing for its code.

## Acceptance

- AC1. The core decides the tour's tab across every mode, offer, open and
  kept combination, keeps where it stood, and reopens it there.
- AC2. In the window the tour's tab is absent in Review, Discuss and
  Overview, returns in Author in its place, and stays closed after its cross.
- AC3. The courses that held the tour's tab in Review now hold it in Author
  and pass, with the drawer's contexts and the composed tour courses.
- AC4. RFC-BPR-0133 records the owner's correction; the documentation gate,
  clang-format 22 and clang-tidy pass.

## Done

- Core: `author_tab.hpp`/`.cpp`; `document_tab_place`, `document_tab_slot`,
  `document_tab_place_of` and the intents' `Place` and `Front` in
  `document_tabs`; `feedback_report.hpp` aliases. Tests: `core_author_tab`
  (new), `core_document_tabs`.
- Qt: `workbench_window::settle_author_tab`, `settle_tour_tab`,
  `author_tab_keeping` replacing the four `FeedbackReport*` keeping members.
- Courses: `test_the_tours_tab_is_authors` (in `--tour-way-out` and the
  full window run), the retarget course, `composed_drawer_fit_public_path`,
  `local_draft_tour_desktop_public_path`.
- Docs: RFC-BPR-0133 owner correction, the product contract, the workbench
  specification, the BPR-2639 verdict table.

## Owner verdict

Attended session `29993bc4f280f1f875d47937854b3b35`, 2026-12-16. The owner
accepted all seven of its candidates.

| Candidate | Outcome | The owner |
|---|---|---|
| `tour-tab-author-only` | Accepted, with a note; the note is [[BPR-2652]] | "Yes, but discuss (cmd+3) doesn't work at all." |

The look under "Left for the owner" below is taken. The note is not about
the tour's tab: Discuss's key is [[BPR-2652]]. After the session the owner
asked for Author's Tour and Feedback drawer tabs to go ("I'm not sure that
the tour drawer tab or feedback drawer tab justify their existence anymore.
Both could just be opened from a button in workflow I think."; "in author
that is, in review tour tab is still fine."): [[BPR-2653]]. The tour's
document tab this card made Author's alone is unchanged by it.

## Left for the owner

A look at the change on a frozen tests-on build with a pull request that
has a tour, in Author then Review, Discuss and Overview and back. No
attended session was prepared by this card.

Not covered: the leave-and-return through the application's own
asynchronous tab host has no window course of its own; the composed drawer
course and the local draft tour course run it through the application's
host.
