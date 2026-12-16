---
schema: "implement-rfc.card.v1"
id: "BPR-2639"
title: "The Feedback report's asks are the wrong questions in the wrong place, its tab follows the author out of Author, and no tab shows how to close it"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2639--BPR-2639--dd22281d6621.json","found_by":"owner, 2026-12-15, rejecting the attended look at BPR-2634 (session 1383867aa474bfce9a9ad3b23425532b, candidate feedback-ask-all): \"These feel like the wrong questions in the wrong place. I would put it as a smaller AI glyph almost like enhance but different next to the answer dropdown in the top right corner where it's asking. Ask for all doesn't sound good either. Like \"Address all\" in blue maybe. I also don't much see the point of ask again for all. And why does this feedback document table follow me out of author into discuss and review? I can't even figure out how to close it.\" And, the same day: \"Please make sure the tour tab also gets that close button if it doesnt have it\"","related_cards":["BPR-2634","BPR-2571","BPR-2446","BPR-2166","BPR-2211"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0133","RFC-BPR-0145"],"frontend_design":"frontend-design:frontend-design loaded before the Qt work"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_feedback_report|core_feedback_evaluation|core_feedback_workflow|core_feedback_items|core_document_tabs)$'", "detail": "All five pass. core_feedback_report prints feedback-report-tests:pass: plan_feedback_suggestion asks one item whatever it has; plan_feedback_suggestions passes over an item with a disposition or a current suggestion and refuses nothing_to_ask, with no asking again; the plan and the request carry no Again; the words are Suggest an answer, Suggest an answer again and Address all; decide_feedback_report_tab is checked for Author with the tab open and closed, leaving Author (close, kept), staying out (none, kept), a tab that shows up outside Author (close), returning (open once, kept cleared), a report that was not open (nothing), and no draft on GitHub (close, nothing kept); feedback_report_stands holds only in Author, offered, with the tab in front."}}, {"criterion": "AC2", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_drawer_surfaces_fit_scale_(100|125|200)$'", "detail": "All three pass (four appearances, drawer widths 280 and 760). On every item the glyph (workbenchFeedbackItemSuggest) shares the holder workbenchFeedbackItemAnswer with the disposition pill, ends within 8 px left of it, is level with it, square, no taller than it, and the two are within the card's padding of its top and right edges; it has no words, an accessible name (Suggest an answer again for @synthetic-reviewer on <path>:42), a tooltip and a description, wears the agent accent, and its drawing differs from Enhance's nib and the Agent tab's sparks. A press dispatches a plan and brief for that item alone. Address all is whole at the head's right end, its words in the agent accent on a wash of it at 4.5:1 or better, and a press dispatches one all-scope plan that leaves out the three suggested items. No workbenchFeedbackItemAsk, workbenchFeedbackAskAll or workbenchFeedbackAskAllAgain exists. While a request runs Address all reads Addressing 1 item…, the asked item's glyph is Stop and stops the question, and nothing else is asked. No drawer pans."}}, {"criterion": "AC3", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_drawer_surfaces_fit_scale_(100|125|200)$'", "detail": "Same runs. With the report open in Author, choosing Discuss, Review and Overview each leave the strip with no tab, the page hidden and the comparison shown, and each return to Author shows the report again with its close control. The tab's close control is visible at rest inside its tab, named Close Feedback on #4096, drawn at 3:1 or better, and closes the report; a report closed that way stays closed through Review and back. Open Feedback Report opens it again, Close report (whole, in the head) closes it, Close Tab (closeDocumentTabAction) closes it, and open_feedback_report from Review enters Author with the report shown."}}, {"criterion": "AC4", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_(100|125|200)|qt_document_tabs_scale_(100|125|200)|qt_document_tab_face|qt_document_tab_glyph|application_review_tour_composition_public_path|qt_workbench_tour_way_out)$'", "detail": "All pass. In the fit course the tour's tab has the strip's close control at rest, whole inside its tab, with the tooltip Close tour; a press leaves no tab, the tour's document hidden and the comparison shown; Prepare review tour opens the tab again in Author with its close control. The document-tab courses and the tour composition course pass with the strip's own control in place of the style's."}}, {"criterion": "AC5", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_(evaluation|fix|result|response)_desktop_public_path|application_address_feedback_public_path|application_composed_drawer_fit_scale_(100|200)|local_draft)$'", "detail": "All eight pass. application_feedback_evaluation_desktop_public_path, with the Fixture agent: five items each offer the glyph beside the disposition; one item's ask is one read-only run about that item; Address all is one run for the three items left, shown as Addressing 3 items…; an item I decided and an item suggested for are not asked about; with nothing left Address all is not offered; an item's ask again is one request about a decided item that replaces only its suggestion and changes no decision; a cited line still closes the report and Author then shows the summary beside the code. application_address_feedback_public_path opens the report's tab through the application's own tab host."}}, {"criterion": "AC6", "outcome": "pass", "revision": "179fd32c8", "evidence": {"kind": "command", "command": "PYTHONPATH=/Users/jaeger/Documents/GitHub/BetterPullReview/.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root . && cmake --build --preset dev --target coding-format-check && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <the ten changed production sources>", "detail": "DOCUMENTATION_OK. clang-format 22.1.8: Formatting check passed over 2798 files. clang-tidy passed on feedback_report.cpp, local_draft_workbench.cpp, local_draft_desktop.cpp, document_tab_strip.cpp, feedback_parts.cpp, workbench_window_address_feedback.cpp, workbench_window_author_mode.cpp, workbench_window_comments_and_threads.cpp, workbench_window_local_draft.cpp and wrapping_row.cpp. The core and architecture boundary gates report 0 violations, run with the main checkout's deployed cpp-architecture-rules engine because the worktree has no MASK deployment. RFC-BPR-0122 has the correction section quoting the note; RFC-BPR-0123, RFC-BPR-0145 and the product contract point to it; the BPR-2634 card has the Owner verdict section naming the session and candidate."}}]
---

# BPR-2639: The Feedback report's asks move to the answer, and its tab is Author's

## What is wrong

[[BPR-2634]] made Feedback a report in a document tab, with **Ask for a
suggestion** on each item and **Ask for all** and **Ask again for all**
beside the counts. The owner rejected the attended look at the last three
(session `1383867aa474bfce9a9ad3b23425532b`, candidate `feedback-ask-all`),
2026-12-15:

> These feel like the wrong questions in the wrong place. I would put it as
> a smaller AI glyph almost like enhance but different next to the answer
> dropdown in the top right corner where it's asking. Ask for all doesn't
> sound good either. Like "Address all" in blue maybe. I also don't much see
> the point of ask again for all.
>
> And why does this feedback document table follow me out of author into
> discuss and review? I can't even figure out how to close it.

And, of the same strip: "Please make sure the tour tab also gets that close
button if it doesnt have it".

Two causes were found for the second paragraph.

- **The tab followed the mode.** Feedback's report is opened as an ordinary
  report tab in the window's one set of document tabs, which Review and
  Author share (both show the comparison page that holds the strip). A
  local draft's mode change only adopted the new mode and applied the
  draft's surface; nothing took Author's document out of the strip, and the
  page was shown whenever its tab was in front, whatever the mode.
- **No tab showed how to close it.** The strip left each tab's close control
  to the platform style. macOS draws a document-mode tab's close button only
  while the pointer is over that tab, on a tab that here spans the whole
  strip. The report's page had no close of its own, where the tour's
  document has Close tour. Close Tab (Ctrl+W, Cmd+W on macOS) worked and is
  not discoverable from the page.

## Change

- **An item's ask is a glyph beside its answer.** A small button, a spark
  with a tick in the agent accent, stands immediately left of each item's
  disposition menu at the card's top right corner, as tall as the menu's
  pill. It is a sibling of Enhance's nib-and-spark and distinct from it and
  from the Agent tab's pair of sparks. Its accessible name and tooltip are
  **Suggest an answer**, then **Suggest an answer again**. While the agent
  is asked about the item it is a stop square, and a press stops the
  question. The Ask for a suggestion button leaves the item's tools row.
- **Address all** replaces Ask for all, at the right end of the counts' row:
  words and glyph in the agent accent on a wash of the accent, not filled,
  so the foot's stage decision stays the page's one filled button. It asks
  about the same items; its tooltip says how many; it reads **Addressing N
  items…** while its request runs.
- **Ask again for all is removed**, with `Again` on the core's plan and
  request and `SuggestionAgain` on the host's question. Nothing else used
  them. An item's own glyph asks about that item again.
- **Accept all (N) stays** in the foot. The asks only propose; taking what
  was proposed is a separate press, and Accept all is the way to take every
  proposal with no further run. It is not folded into Address all, which
  would then both ask and decide.
- **The report's tab is Author's.** `core::decide_feedback_report_tab`
  decides: leaving Author (Overview, Review, Discuss) closes the tab and
  keeps that it was open; returning to Author opens it once; a report the
  author closed stays closed; with no draft on GitHub it closes.
  `core::feedback_report_stands` shows the page in Author alone. The window
  performs the decision through the tab host whenever the Author surface is
  applied or the tabs are published. Opening the report from any mode
  enters Author. Showing code from the report (a cited line, Show lines)
  closes its tab as [[BPR-2634]] has it, and is not undone by the mode.
- **Every document tab has a close control at rest.** The strip draws its
  own cross on each tab (a file's, an agent report's, Feedback's and the
  tour's), on the side the platform closes a tab from, in the tab's own
  ink, with a wash under the pointer. The report's title row ends in
  **Close report**.
- **The tour's tab.** It had the platform's hover-only close control like
  every tab, plus Close tour in its document and Close review tour in the
  Pull Request menu. It now has the same close control at rest. Its
  lifetime across Review and Author is not a leak: RFC-BPR-0133 records the
  owner's decision that "the author who chooses Review with the tab in
  front keeps the tab and its chats", so it is left as it is.

## Acceptance

- AC1. The core plans one item's ask and Address all with no asking again,
  names the two asks, and decides the report tab's lifetime for every
  combination of mode, offer, open and kept.
- AC2. In the window each item's glyph stands beside its disposition at the
  card's top right corner, is named, wears the agent accent and dispatches
  that item's plan; Address all wears the accent on its wash and dispatches
  the plan for the items left; no Ask for a suggestion, Ask for all or Ask
  again for all control exists; no drawer pans.
- AC3. The report's tab and page are gone after choosing Discuss, Review or
  Overview and back on returning to Author when the report was open; a
  report the author closed stays closed; the tab's close control, Close
  report and Close Tab each close it; Open Feedback Report opens it again,
  from any mode in Author.
- AC4. The tour's tab has the close control at rest; it closes the tab, and
  Prepare review tour opens it again.
- AC5. The composed course with the Fixture agent runs one item's ask and
  Address all as one read-only run each, and an item's ask again replaces
  only that item's suggestion and changes no decision.
- AC6. RFC-BPR-0122, RFC-BPR-0123, RFC-BPR-0145 and the product contract
  carry the owner's note; the BPR-2634 card records the rejection; the
  documentation gate, clang-format 22 and clang-tidy pass.

## Done

- Core: `src/core/include/bpr/core/feedback_report.hpp` drops `Again` from
  the plan and the request, names the asks (`suggest_answer_words`,
  `suggest_again_words`, `address_all_words`) and adds
  `decide_feedback_report_tab` and `feedback_report_stands`, tested by
  `core_feedback_report`.
- Host and app: `local_draft_question` loses `SuggestionAgain`;
  `local_draft_desktop::suggest_feedback` no longer sets it.
- Qt: `feedback_parts::suggest_button` and `address_all_button`; the item's
  head ends in `workbenchFeedbackItemAnswer` (glyph, then pill), kept at the
  head's top by `wrapping_row`'s new top alignment; the head has
  `workbenchFeedbackAddressAll` and `workbenchFeedbackClose`;
  `workbench_window::settle_feedback_report_tab` performs the core's
  decision from `apply_author_surface` and `publish(tabs)`;
  `document_tab_strip` draws `documentTabCloseButton` on every tab and
  exposes `close_button_of`.
- Docs: RFC-BPR-0122 (the correction), RFC-BPR-0123, RFC-BPR-0145, the
  product contract, and the verdict on the BPR-2634 card.

## Owner verdict

Second look, 2026-12-15: attended session
`9f8c59baa19939056007b3a5d8230194`, a pull request opened as a local draft
with a worktree.

| Candidate | Outcome | The owner |
|---|---|---|
| `tour-tab-close` | Note; the change is [[BPR-2642]] | "There's something weird in author. If I click open first file it goes to review tab, not author, and then I have a file open without a document tab. Seems totally busted. I also seemingly don't have files or search in author anymore. Actually open first file doesnt have a tab even when clicked from review." |
| `code-closes-report` | Rejected; the change is [[BPR-2643]] | "Not sure why it doesn't keep my in author to click on a code link. At the very least if it moves me to review it should still keep feedback open as a tab in author. I wish cmd+f find worked on this page." |
| `return-after-code` | Rejected; the change is [[BPR-2643]] | "It should not close the report it should stay open in author." |
| `address-all-first-stage` | Answered **Always show**: Address all stays at the first stage, as built | "I wish I could jump to next not decided. Right now it seems I have no way to even know that there is one that wants my answer still unless I'm looking at it." ([[BPR-2643]]) |
| `tour-tab-close` (2026-12-16) | Rejected; the change is [[BPR-2644]] | "The tour tab closes but tour tab stays open in review and discuss when it should be author only." |

The first open design question below is answered by `address-all-first-stage`.

The second verdict on `tour-tab-close` reverses this card's reading under
"The tour's tab" that its lifetime across Review and Author was RFC-BPR-0133's
decision and not a leak: the owner corrected RFC-BPR-0133 on 2026-12-16, and
[[BPR-2644]] makes the tour's tab Author's by this card's decision.

## Left for the owner

A second look, on a frozen tests-on build with the Fixture agent, at: the
glyph beside each item's disposition; Address all in the head; the report
gone in Review and Discuss and back in Author; and the cross on the report's
tab and the tour's tab. No attended session was prepared by this card.

Open design questions for that look:

- At The feedback stage the foot's filled **Address feedback** starts the
  evaluation of every item and the head's **Address all** asks about every
  undecided item, so the two nearly coincide there. They differ from The
  proposal on (Address all joins the proposal for the items left; the foot
  holds Implement). Whether Address all should be absent at the first stage
  is the owner's to say.
- The close control stands on the side the platform style closes a tab
  from (`SH_TabBar_CloseButtonPosition`): the leading side under the macOS
  style, the trailing side elsewhere. The offscreen renders show the
  trailing side.
- The first look's other four questions (the report tab, one item's ask,
  the item chat, code closing the report) are still unanswered.

Not covered: the leave-and-return of the report's tab through the
application's own asynchronous tab host has no composed course. The window
course uses the synchronous stand-in; the core decision and the pending
close (`FeedbackReportClosing`) are what make the asynchronous order safe.
