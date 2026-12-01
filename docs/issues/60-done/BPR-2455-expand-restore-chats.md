---
schema: "implement-rfc.card.v1"
id: "BPR-2455"
title: "Expand and Restore in every chat with an agent: the Agent tab, the tour's chat and the item's chat widen over the code up to the drawers on the left, and come back exactly"
status: "Done"
rfcs: []
depends_on: ["BPR-2404", "BPR-2405", "BPR-1925", "BPR-2322", "BPR-2337", "BPR-2443"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"36b97fd0c","reservation":"docs/issues/_reservations/BPR-2455--BPR-2455--2385767235f6.json","origin":"owner, 2026-11-30: \"Add expand / restore (or whatever language is common) to side chats and agent tabs. Let it take up all horizontal space up to the left drawers area\"","related_rfcs":["RFC-BPR-0130"],"related_cards":["BPR-1212","BPR-1590","BPR-1593","BPR-2404"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6","AC7"],"owner_step":"the frozen look of an expanded chat (each of the three, a narrow and a wide window) is still to be asked"}
acceptance: []
---

# BPR-2455: Expand and Restore in every chat with an agent

## The owner's words

"Add expand / restore (or whatever language is common) to side chats and
agent tabs. Let it take up all horizontal space up to the left drawers area"

## Design

- **Words and glyph.** The app already says Expand for this gesture (the
  review sheet's "Expand to a page", the Tour tab's "Expand to the tour page")
  and Restore for the way back (the sheet's Restore, the Windows caption's
  Restore). The header tool is **Expand** ("Expand the chat over the code
  ⌘⇧M"), drawn with the app's Expand glyph (`conversation_glyph::maximize`,
  arrows out to the corners); expanded it is **Restore** ("Restore the chat
  beside the code ⌘⇧M or Esc", `conversation_glyph::minimize`, arrows in).
  It stands in RFC-BPR-0130's one header row (`chat_header_view`) after
  History or Copy and before Close, a `quiet_tool_button` like its
  neighbours.
- **What expands.** Expanded, the chat covers the code (or the report) and
  stops at the drawers on the left, which keep their widths:
  - the Agent tab and the Tour tab's chat widen the right drawer over the
    centre (the centre is hidden; the drawers on the left keep the widths
    they had, a narrow window's squeeze among them). The tour's route keeps
    its width beside the chat, which takes everything the drawer gained:
    the chat is about the route's marked part, and the route stays usable.
  - the item's chat beside the code covers the document column beside it
    (code, split strip and explain card), under the document tabs it
    belongs to.
  - the item's chat in the Comments drawer beside a report (BPR-2443's
    `report_chats_drawer`) widens the drawer over the report as the Agent
    tab does; the left drawers keep their widths and the report its width on
    Restore. Moving the chat between the drawer and the column restores it
    first.
- **Readable measure.** The header row keeps the chat's whole width, so
  Restore is where Expand was pressed. Everything under it (transcript,
  notices, question field) is held to a measure of about a hundred average
  characters (never under 560 px), centred: `chat_header_view::
  set_measured_body`, engaged only while expanded, so a chat at its own
  width does not move by a pixel.
- **Keys and menu.** ⌘⇧M (Ctrl+Shift+M), the drafts' Maximize key, expands
  and restores in a chat; Escape restores an expanded chat. Both are bound in
  each chat (`WidgetWithChildrenShortcut`), as the drafts bind theirs in
  each draft, so neither reaches the other; Escape is enabled only while the
  chat is expanded. View → Expand Chat (Restore Chat while one is expanded)
  acts on the chat the keyboard is in, else the drawer's, else the item's; it
  carries no key, because a window-wide ⌘⇧M would take the drafts' key.
  Help → Keyboard Shortcuts lists both (`expand_chat`, `restore_chat`).
- **State.** One chat at a time; the window's own, for as long as it is open,
  never persisted. A chat that leaves view (another drawer tab, its drawer or
  column closed, another document tab, Discuss or Threads, the tour page) is
  restored, and so is any chat when something goes to the code it covers
  (Show in its header, a reference followed, a file chosen in the Files
  drawer). Restore puts the window's splitter back exactly when the window is
  as wide as it was; a drag while expanded never becomes the drawer's width.
- **Layering.** `core::chat_expansion` decides (`reduce_chat_expansion`,
  `settle_chat_expansion`, `chat_expansion_offer_for`,
  `chat_expansion_target`); `plan_chat_header` carries the offer into the
  row; the window lays it out (`workbench_window_chat_expansion.cpp`).

## Change

- Core: `bpr/core/chat_expansion.hpp`, `src/chat_expansion.cpp` (new);
  `chat_header_facts::Expansion` and `chat_header::Expansion`.
- Qt: `chat_header_view` (the tool, its two keys, `set_measured_body`,
  Show restoring first); the Agent tab, the tour's chat and the item's chat
  pass the window's offer into their header facts and split into the header
  row and a measured body (`agentChatBody`, `tourSideChatBody`,
  `itemSideChatBody`; geometry unchanged at their own width); the item's
  chat hides its width handle while expanded; the window's document column is
  a widget of its own (`workbenchDocumentColumn`); `central_sizes`,
  `apply_drawer_widths` and `observe_drawer_width` know an expanded drawer
  chat; the Files drawer's selection and `go_to_file_line` restore;
  View → Expand Chat; catalogue entries `expand_chat`, `restore_chat`.
- Tests: `core_chat_expansion` (new), `qt_chat_expansion_scale_100/200`
  (new), `qt_chat_header_view` (Expand/Restore section), the composed course
  gains `agent-answered-expanded`, `report-chat-answered-expanded` (the item chat in the drawer), `item-chat-answered-expanded`,
  `tour-stop-chat-answered-expanded`; `qt_workbench_window_scale_*` and
  `application_follow_up_public_path` read the comparison surface's parent as
  the document column.
- Docs: `docs/ux/workbench-specification.md`, `src/adapters/qt/AGENTS.md`.

## Acceptance

- AC1. The Agent tab, the tour's chat (a part's, the whole tour's, a local
  draft's discussion) and the item's chat each wear Expand in the one header
  row while they show where it reaches them, and Restore while expanded;
  none offers it where it has nothing to cover (the tour page, a closed
  column, a tab not shown). Core decides the offer.
- AC2. Expanded, the chat covers the code (or report) and starts where the
  drawers on the left end; they keep their widths; the tour's route keeps
  its width.
- AC3. Restore, ⌘⇧M in the chat and Escape in the expanded chat put the
  window's splitter (and the tour's split) back exactly; Escape does nothing
  to a chat at its own width.
- AC4. A chat that leaves view is restored; Show, a reference followed and a
  file chosen restore; one chat at a time; a drag while expanded is not
  persisted; View's item follows the keyboard.
- AC5. Expanded, the header row keeps the column's width and the body keeps
  a readable measure, centred; at its own width nothing moves.
- AC6. Each expanded and restored state passes the composed course's
  judgement (no sideways pan, nothing cut, no header fault) in the narrowest
  window and a wide one, at 100% and 200%.
- AC7. Format and tidy on touched units; the documentation gate.

## Verification

macOS arm64, dev preset (Debug). Lane commits `7357b36ea`, `ca5984027`,
`39e2dae7d`, `d964fb4f4` on main `f53965457`, then merge `36b97fd0c` of main
`e63f5ce45` (BPR-2443 report chats in the drawer, BPR-2444 text zoom), which
adds the in-drawer case; 36b97fd0c at integration. Rows after the merge are
marked (merge). `ctest --test-dir build/dev -R '^<row>$'`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_chat_expansion` (new: offers per column, none where not shown, the tour page none; the header carries the offer in every kind, History unchanged), `core_chat_header`; both also in the `core-only` preset. `qt_chat_header_view` (Expand between History and Close, named, its key in its tooltip; Restore with its own glyph; keys bound in the chat the row heads; no offer, no tool and no keys) | pass |
| AC2 | `qt_chat_expansion_scale_100`, `_200` (new; windows 1000 and 1680 wide; re-run after the merge): the Agent tab's and the tour's drawer start where the Files drawer ends, the code hidden, the drawers on the left keep their widths (a squeeze included); the tour's route keeps its width; the item's chat beside the code takes the comparison page's whole width with the document column hidden and the drawers unchanged, its width handle hidden; the item's chat in the Comments drawer beside a report widens the drawer as the Agent tab does, and Restore gives the splitter and the report their widths back; another drawer tab restores it | pass |
| AC3 | `qt_chat_expansion_*`: Restore (the same tool), Command-Shift-M and Escape from the question field put the splitter (and the tour split) back exactly; Escape does nothing at the chat's own width; the item's chat comes back at its width | pass |
| AC4 | `qt_chat_expansion_*`: another drawer tab, another document tab, closing the column restore; Show restores before showing; a handle drag while expanded reports no drawer width; expanding the Agent tab restores the item's chat; View's Expand Chat follows the keyboard. `qt_workbench_window_scale_100` (the shortcut catalogue is exactly what the window binds, with the two new entries) | pass |
| AC5 | `qt_chat_header_view` (expanded, the body is centred at the readable measure under a row of the whole width; a narrower column centred by less; restored, no margin added); `qt_chat_expansion_*` (the Agent tab's header keeps the tab's width, the body measured) | pass |
| AC6 | Before the merge: `application_composed_drawer_fit_scale_100`, `_200` and natively under `BPR_NATIVE_LOOK=1` (Cocoa, kept off screen, light): "composed-drawer-fit: 43 states, 0 faults, 50 transcript edges drawn, dpr 2, cocoa/macos". After the merge (54 states, four of them this card's: the Agent tab, the report's chat in the drawer, the item's chat beside the code and the tour's chat, each restored and expanded in the narrowest window and at 1680): `application_composed_drawer_fit_scale_100`, `_200`, `_cocoa` | pass |
| AC6 (unchanged neighbours) | After the merge: `qt_item_side_chat`, `qt_text_zoom`, `qt_workbench_window_scale_100`, `architecture_boundaries`. Before it: `qt_item_side_chat`, `qt_tour_side_chat` (their geometry checks read the transcript through the chat's body), `qt_tour_side_chat_width_scale_100/125/200`, `qt_side_chat_tab_and_send_scale_100/200`, `qt_drawer_surfaces_fit_scale_100/125/200`, `qt_button_faces`, `qt_chat_history_menu`, `application_follow_up_public_path` | pass |
| AC7 | `_coding-standard/scripts/format.py` (clang-format 22) on every touched C++ file; `_coding-standard/scripts/tidy.py` on `chat_expansion.cpp`, `chat_header.cpp`, `chat_header_view.cpp`, `workbench_window_chat_expansion.cpp`, `item_side_chat.cpp`, `tour_side_chat.cpp`, `keyboard_shortcuts.cpp`, `workbench_window_settings_and_layout.cpp` and the three new or extended tests: no finding; `architecture_boundaries`, `architecture_boundary_contract` | pass |

Renders (native look, light, the display's 200%) of each chat restored and
expanded in the narrowest window and at 1680 wide:
`/private/tmp/claude-501/-Users-jaeger-Documents-GitHub-BetterPullReview/78f52950-62e8-4272-b0ec-08fec46ca508/scratchpad/expand-renders/cocoa-macos/drawer-light-200-<state>-expanded-<narrow|wide>-<restored|expanded>-<width>[-window].png`.

## Limits

- The documentation gate passed on main at the merge (coordinator run).
- Expansion is not persisted (a decision); a reopened window starts restored.
- In a window the course had first made as narrow as it goes, the Files drawer
  stays squeezed when the window is widened again (existing behaviour); an
  expanded chat keeps that width, as it keeps any width the drawers on the
  left have.
- The renders under `expand-renders/` predate the merge: they hold no
  render of the report's chat expanded in the drawer (the merged course draws
  it under `BPR_COMPOSED_DRAWER_RENDER_ROOT`).
- View → Expand Chat shows no key: the key is bound in each chat, because a
  window-wide Command-Shift-M would be ambiguous with the drafts' own.

## Owner judgement

The look of an expanded chat (each of the four places, a narrow and a wide window,
the Fixture agent) on a frozen tests-on build is still to be asked as an
attended-review candidate: Accept or Reject per chat.
