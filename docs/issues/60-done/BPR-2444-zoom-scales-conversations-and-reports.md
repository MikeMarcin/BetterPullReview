---
schema: "implement-rfc.card.v1"
id: "BPR-2444"
title: "Zoom In, Zoom Out and Actual Size scale conversations and reports too"
status: "Done"
rfcs: []
depends_on: ["BPR-1336", "BPR-1535", "BPR-2299"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":false,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"02824d977","reservation":"docs/issues/_reservations/BPR-2444--BPR-2444--13e8b75bfca3.json","origin":"owner, 2026-11-30: \"I want my zoom in controls to work with agent tabs/side chats and reports tabs too... right now it seems that cmd= is limited to code tabs\"","related":["BPR-1336","BPR-1535","BPR-2299","BPR-1584"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6","AC7"]}
---

# BPR-2444: Zoom In, Zoom Out and Actual Size scale conversations and reports too

## The owner's words

"I want my zoom in controls to work with agent tabs/side chats and reports
tabs too... right now it seems that cmd= is limited to code tabs"

## What was there

[[BPR-1336]] gave the comparison a zoom of its own, Diff zoom, and recorded
it as comparison-only: "Drawers, Overview and composers keep Code size."
View > Zoom In, Zoom Out and Actual Size (⌘=, ⌘−, ⌘0) were window commands,
so they fired anywhere, but from the Agent tab, a side chat or a report they
silently scaled the code hidden behind or beside them and nothing the reader
was looking at. ⌘-scroll over a read-only answer zoomed that one answer by
an amount nothing stored.

## Design

Two zooms, one set of commands (`docs/ux/appearance-and-accessibility.md`,
"Text zoom").

- **Text zoom**, beside Diff zoom: a percentage of the interface's own size,
  stored per profile (`core::ui_font_settings::ZoomPercent`, appearance schema
  12, `ui_zoom_percent`), stepped by the appearance host from the record it
  holds. Two zooms, because a reviewer who shrinks the diff to see more of it
  keeps the conversation beside it readable, and one who enlarges the
  conversation keeps the code's width.
- **What it scales**: the reading surfaces, whole: every chat's conversation
  and question field (Agent tab, tour chat, item side chat, local draft
  discussion), the comment cards in Comments and Discuss with the open thread
  and its reply, and a report's page with its menu. Code inside them scales
  from Code size. Drawer chrome (tabs, headers, chips, tools) keeps the
  interface's size, so a 280 pixel drawer stays sound. Discuss's column and a
  report's reading width grow with the zoom, so a line keeps its words.
- **Which zoom a command steps** (`core::zoom_target_of`): the part that holds
  the keyboard (a conversation or report: text; the comparison, Files or the
  review bar: code); with the keyboard in neither, the page in front (a
  report or Discuss: text; any other page: code, as before). Each command's
  state and tooltip follow the keyboard. ⌘-scroll and pinch over a reading
  surface step Text zoom, as they step Diff zoom over the code.
- **Ladder** 67 to 200%: the comparison's steps between two thirds and twice
  the size. Twice is WCAG 1.4.4's resize requirement and the most a 280 pixel
  drawer holds a word at without panning sideways.
- **Indicator**: the comparison's pill, over the text that zoomed ("125%
  text", accessible name "Text zoom 125%, text"), with a polite announcement.
- **Settings**: a Text zoom row under Line height; the Type card's Reset
  returns it to 100%.

## Change

- Core (`appearance_model`): `zoom_step` (`code_zoom_step` is its alias),
  `typography_field::text_zoom`, `text_zoom_steps`, `stepped_text_zoom`,
  `text_zoom_steps_from`, `zoom_place`, `zoom_target`, `zoom_target_of`; the
  validator bounds `Ui.ZoomPercent`.
- Application: `step_text_zoom_intent`; both appearance hosts'
  `step_text_zoom`.
- SQLite: schema 12 adds `ui_zoom_percent` (CHECK 67 to 200); a version-11
  record takes 100.
- Qt: `text_zoom.hpp` (`make_text_zoom_root`, `set_text_zoom`,
  `text_zoom_factor`, `at_text_zoom`, `route_text_zoom_gestures`). A zoom
  rescales every font a reading surface draws by the ratio of one step to the
  next, parents first, each part's size taken before any moves; a surface
  shown after a zoom takes it; at 100% the surface inherits again.
  `chat_transcript_view`, `chat_composer`'s field, `conversation_cards_view`
  and `agent_report_view` are roots; `markdown_body_view`, the cards' open
  card and the report page take the code font and the page's pixel type
  through the zoom. `zoom_pill` moved to its own file. The window routes the
  commands, describes them, shows the text pill and announces it.
- App: the composition dispatches `step_text_zoom_intent` and hands the
  window the accepted `Ui` record.

## Acceptance

- AC1. With the keyboard in the Agent tab, a tour chat, an item side chat or
  Comments, ⌘=, ⌘− and ⌘0 (and View's commands) step Text zoom and leave the
  comparison's code at its size; in the code they step Diff zoom as before.
- AC2. A report or Discuss in front with the keyboard nowhere: the commands
  step Text zoom; any other page: Diff zoom.
- AC3. Every part of a reading surface follows every step, including parts
  made after a zoom and surfaces first shown after one; Actual Size returns
  them to the interface's size; nothing outside a surface moves.
- AC4. Text zoom persists per profile, migrates from schema 11 at 100%, and a
  value outside 67 to 200 is refused.
- AC5. The Agent tab, Comments, a report, the item side chat and a tour chat
  fit at 200% at every drawer width the composed course drags them to, with
  nothing inside a zoomed conversation left at the interface's size.
- AC6. The commands' tooltips say what they scale and why one is off; a moved
  text zoom shows its pill and is announced.
- AC7. The format check passes on the changed C++ files and clang-tidy
  reports nothing on a changed line.

## Verification

macOS arm64, dev preset (Debug), Fixture agent only. Lane commits on
`f53965457` (main has since moved; not merged here).

| Criterion | Check | Result |
|---|---|---|
| Reproduced | Main's source, `application_composed_drawer_fit_cocoa`: the Agent tab, Comments, the item side chat and a report render at the interface's size; View's zoom commands are window-wide and step only `Code.ZoomPercent` (`workbench_window::dispatch_code_zoom`), so ⌘= from a conversation changes nothing on screen | as the owner saw |
| AC1, AC2 | `qt_workbench_window_scale_100` > `test_zoom_keys_follow_the_keyboard_to_the_text`: ⌘= with the keyboard in a code pane steps Diff zoom; in Comments ⌘= and ⌘− step Text zoom and not Diff zoom; ⌘0 there is the text's Actual Size; Discuss in front with no keyboard: text; the code in front with no keyboard: code | pass |
| AC1, AC2 | `core_appearance_policy` > `test_zoom_follows_the_keyboard_then_the_page`: every keyboard and page combination of `zoom_target_of` | pass |
| AC3 | `qt_text_zoom` (new): inherited, emphasised and smaller parts follow 150%, 200%, 67% and Actual Size, including parts made after a zoom; a surface first shown after a zoom takes it; `at_text_zoom` scales inside a surface only; a part outside never moves; at 100% the surface inherits again; the Agent tab's conversation and question field are surfaces and follow the window's adopted record | pass |
| AC4 | `core_appearance_policy` > `test_text_zoom_steps_and_bounds` (ladder, steps between steps, 66 and 201 refused naming `text_zoom`); `sqlite_appearance_settings_storage` > `test_text_zoom_round_trips_migrates_and_refuses` (every step round-trips; version 11 and 10 files migrate to 100% and keep every other value; CHECK refuses 201); `application_appearance_host` | pass |
| AC5 | `application_composed_drawer_fit_scale_100`, `_scale_200`, `_cocoa`: new states `agent-answered-text-150`, `agent-answered-text-200`, `comments-text-200`, `report`, `report-text-200`, `comments-beside-report-text-200`, `item-chat-answered-text-200`, `tour-stop-chat-answered-text-200`, each zoom stepped by View's own commands from the keyboard's place and checked to leave the comparison's font alone; drawers at 280, 300, 340, 420 and the narrowest window, the item chat at 260 to 420, the report page judged as a page; every judged state also refuses a part under 70% of the zoomed interface size inside a reading surface. 48 states, 0 faults on each | pass |
| AC5 | Reproduced before the fix, in the same course: the suggested prompts zoomed with the transcript and cut to "Review thi…ll request" at 280 px; the text pill covered the drawer's Tour tab; offscreen the report page (at 100% as well) panned 1 px sideways. Each fixed and the states re-judged | fixed |
| AC6 | `qt_workbench_window_scale_100`: tooltips "Show conversations and reports larger: 110%.", "Conversations and reports are as large as they go: 200%.", Actual Size's reason; the pill's accessible name "Text zoom 200%, text"; `qt_appearance_settings_panel` with the fourteenth Type row, Text zoom | pass |
| Not broken | `qt_diff_workbench_scale_100` (pill moved to `zoom_pill.cpp`), `qt_markdown_body_1_0`, `qt_conversation_cards_view`, `qt_agent_report_view`, `qt_chat_transcript_view`, `qt_chat_composer`, `qt_drawer_surfaces_fit_scale_100` | pass |
| Docs | `python3 scripts/verify_documentation.py --root .` (board_model from the main checkout's deployed skill): one error, `docs/issues/NEXT_ID: next_id: BPR-2440 rewinds historical high water BPR-2444`, the lane's counter behind other lanes' reservations; nothing from this change | pass for this change |
| AC7 | `_coding-standard/scripts/format.py` (clang-format 22.1.8) on every changed C++ file; `_coding-standard/scripts/tidy.py` on every changed translation unit: no finding | pass |

Renders (Cocoa, `BPR_NATIVE_LOOK=1`, light, the display's 200%): before and
after, in the coordinator's scratch `zoom-renders/` folder.

## Limits

- Overview, Threads, the tour's route and stop editor, Home and the Discuss
  composer page are not reading surfaces: they keep the interface's size, and
  with the keyboard there the commands step Diff zoom as before.
- The suggested prompts keep the interface's size inside a zoomed chat
  (`keep_interface_size`): zoomed, they could only show as ellipses in a
  narrow drawer.
- The Interface size setting still reaches only Settings' preview (as before
  this card); Text zoom multiplies the desktop's own interface size.
- A part of a reading surface that sets a font size in absolute points after
  the surface is shown would not follow the zoom; the composed course's
  check catches such a part only in the states it reaches.
- The report page's 1 px sideways range under offscreen Fusion was existing
  and is now held at nothing; it showed only because this card judges the
  report page.
- Dark scheme, Windows and Linux were not run. The production app manifest
  pin and the case inventories were not resealed (the coordinator's).
- No owner look was prepared in this round.
