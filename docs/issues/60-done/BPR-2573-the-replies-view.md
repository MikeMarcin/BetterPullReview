---
schema: "implement-rfc.card.v1"
id: "BPR-2573"
title: "The replies view"
status: "Done"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2570"]
metadata: {"criteria":["AC07"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0025-the-replies-view.md"}
acceptance: [{"criterion": "AC07: the replies view lists every unsent draft reply of the pull request with who raised it, the comment answered, its code and its disposition, in file and line order", "outcome": "pass", "revision": "4a8afba9b", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: ctest --preset dev -R '^(core_replies_view|core_draft_roster|core_revisioned_review_draft|core_feedback_items)$' passes; core_replies_view holds the order, raised-by, answered comment, patch code lines, disposition lookup and the edit, hold back and discard plans."}}, {"criterion": "AC07: editable in place without opening a conversation, discard and hold back, keyboard traversal, on a pull request I authored and one I review; nothing is sent", "outcome": "pass", "revision": "4a8afba9b", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: application_replies_view_public_path passes (authored: bpr-fixtures/conversations#418; reviewing: bpr-fixtures/nested-folders#21). Replies are drafted in the drawer, the Overview's 'N replies' opens the sheet, Tab walks words/Hold back/Discard, an edit is saved on leaving the reply, hold back survives in the store, discard asks once, Escape closes, review_mutation_evidence unchanged. Held back persists across a restart: application_comment_range_draft_store (record version 6)."}}, {"criterion": "Neighbouring rows and gates", "outcome": "pass", "revision": "4a8afba9b", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: application_review_round_trip_composition_contract (resealed full_application e474056d, production_app_manifest 984b04ef; mutation branch unchanged), architecture_boundaries, command_correctness_registry_contract, core_private_review, sqlite_private_review_storage, application_private_review_host, application_reply_draft_survival, application_reply_draft_contract, application_threaded_reply_contract, application_address_feedback_public_path, qt_pull_request_overview_page, qt_workbench_overview, qt_workbench_window_scale_100 pass; format_check and tidy --warnings-as-errors clean on the 23 touched files; verify_test_waits OK; documentation gates pass."}}, {"criterion": "The owner accepts the replies sheet as drawn", "outcome": "pass", "revision": "4f838cbdf", "evidence": {"kind": "observation", "detail": "Owner Accept of the second design, attended review de835f6fad28e7a31cfaf933f6d1bb0a, 2026-12-10. First look Rejected 2026-12-10 (attended review e1af33f949adb4a57c620481ac3cc65a): need syntax highlighting, and a frontend design pass. Second pass in baa3c3480: the excerpt is coloured by the window's markdown code syntax host and the sheet is redrawn (frontend-design:frontend-design loaded). macOS dev tree, 2026-12-10: application_replies_view_public_path passes off screen, natively (QT_QPA_PLATFORM=cocoa BPR_NATIVE_LOOK=1, at 200% and 100%) and with BPR_TEST_TIME_SCALE=3 BPR_TEST_JITTER_SEED=2573 BPR_TEST_FONT_STRETCH=125; it now waits for every excerpt to wear syntax colours, in light and dark, and for the sheet to end where its replies end. application_review_round_trip_composition_contract (production_app_manifest resealed to 94b64361; other pins unchanged) and architecture_boundaries pass. Waiting on an attended look at the new renders beside the first pass's."}}]
---

# The replies view

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC07`.

The view the owner chose in the design round: every unsent draft reply of the pull request, whoever drafted it, each with who raised it, the comment answered, its code and its disposition, editable in place, with discard and hold back, read in one pass without opening a conversation. A presentation of the existing draft roster; it adds no second store of drafts. Held back is kept with the draft. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for what the view lists and its order from a roster with replies of every disposition. Qt tests through the composed window for editing in place, discard, hold back and keyboard traversal, on a pull request I authored and on one I review.

## Result (2026-12-10)

Implemented on the lane in 062818821 (core projection, held back kept with
the draft as private record version 6) and 4a8afba9b (the Replies sheet, its
two entry points, the composition and the public-path course).

- **Where.** A sheet over the window, the owner's design-round choice B. It
  opens from the Overview's title line (**3 replies**, shown only while a
  reply is drafted), on a pull request I authored or one I review, and from
  Feedback's counts row (**Replies (3)**).
- **What each reply shows.** Who raised the conversation, its file and line,
  the comment answered (the latest that is not mine), three lines of the code
  it is on from the file's patch, and the item's disposition on my own pull
  request. The draft is beneath, editable in place.
- **Gestures.** Hold back / Send with the rest; Discard behind one question;
  Done or Escape closes. An edit is saved when the keyboard leaves the reply.
  Every change goes through the private draft path the drawer uses, and
  nothing reaches GitHub.
- **Not here yet.** Agent-vs-me attribution ("drafted by the agent") and
  review-summary replies arrive with AC06 / [[BPR-2572]]; the sheet shows
  "Your reply" until then. The authored course sets no disposition, so the
  disposition chip is checked by core_replies_view only.

## Owner look

One question: **Accept or Reject the Replies sheet as drawn** (layout, the
held-back mark, the code excerpt and the Overview's "3 replies" entry). Put
the change in the note on Reject. The renders come from
`application_replies_view_public_path` with `BPR_REPLIES_VIEW_RENDER_ROOT`
set: `{authored,reviewing}-overview-{before,after}.png` and
`{authored,reviewing}-sheet-{light,dark,held-back-light}.png`.


Owner verdict, attended review e1af33f949adb4a57c620481ac3cc65a, 2026-12-10: the Replies sheet, Reject: "need syntax highlighting. have a deep worker do a frontend design pass." The code excerpt gets syntax highlighting and the sheet a frontend design pass.

## Second pass (2026-12-10): syntax colours and a design pass

After the Reject above. `frontend-design:frontend-design` was loaded for the
work. Behaviour, wording and the gestures are unchanged; the sheet's look is
new.

- **The code is coloured by the application's own highlighter.** The sheet
  classifies nothing. Each excerpt is asked of the window's one
  `application::markdown_code_syntax_host` (the panes' classifier and
  definitions) by its file's path, with that path as the anchor, and the
  sheet paints the answer through `code_sample_painter.hpp`, as a comment's
  code is painted. A file no definition reads stays in its plain ink.
- **The excerpt is drawn as the comparison draws code.** The theme's code
  ground, a gutter with the line numbers, the code font and tab stops from
  the appearance profile, and the commented line under the thread marks'
  amber bar and wash. A line too long for the card fades out at its edge.
- **One reading edge.** The author's avatar stands alone in the margin; the
  name, the place, the comment answered, the code and the reply share one
  left edge. The comment's Conventional Comments header and another
  speaker's name are semibold, inline code is in the code font.
- **The reply is the card's one field.** A well in the card that takes the
  window's focus ring while it is written in. Hold back and Discard are
  quiet buttons on its top line; a held-back reply wears an outlined
  **Held back** mark and its card goes quiet.
- **The sheet hangs from the window's top**, 860 wide at most, as long as
  its replies and no longer than the window, with a rounded foot and a
  shadow over the dimmed page. It scrolls only when the replies need it.
- **No style sheets.** The first pass's QSS pills and flat `QPushButton`s
  are gone: the marks are painted from the palette and the buttons are
  `quiet_push_button`, so light, dark and a theme of the other lightness
  follow.

Known limits: the excerpt is painted, so its text cannot be selected with
the pointer (its accessible description holds it, "Line N: text"); the sheet
is not a text-zoom root; three lines are classified without the lines before
them, so a line inside a block comment that opened earlier is coloured as
code.

## Owner look, second pass

One question: **Accept or Reject the Replies sheet as redrawn** (the
syntax-coloured excerpt, the card, the reply field and the held-back mark).
Put the change in the note on Reject. Before: the first pass's renders, the
ones the Reject was given on. After: `application_replies_view_public_path`
with `BPR_REPLIES_VIEW_RENDER_ROOT` set, drawn natively off screen
(`QT_QPA_PLATFORM=cocoa BPR_NATIVE_LOOK=1`), at 200% and at 100%:
`{authored,reviewing}-sheet-{light,dark,held-back-light}.png` and
`{authored,reviewing}-overview-{before,after}.png`. The fixtures hold the
surface: `bpr-fixtures/conversations#418` (authored) and
`bpr-fixtures/nested-folders#21` (reviewing), three replies drafted by the
course on each.


Owner verdict, attended review de835f6fad28e7a31cfaf933f6d1bb0a, 2026-12-10: the second design, Accept.
