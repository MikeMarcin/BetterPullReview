# Qt Presentation Adapter Instructions

Qt owns windows, widgets, actions, models, focus, layout, accessibility,
themes, rendering mechanics, and event translation.

- Translate input into semantic intents; do not perform host effects.
- Apply command/status/model projections incrementally by stable identity.
- GitHub presentation code may receive only
  `bpr/application/github_projection.hpp`; provider, host, vault, transport,
  request, accepted-completion, and credential types do not cross into Qt.
- Device-authorization presentation receives only
  `bpr/application/device_authorization_projection.hpp`, which is a second
  narrow contract rather than an exception to the one above: it carries a
  stage, a user code, an already twice-validated verification address, a
  remaining validity, and the fate of the last browser handoff. Qt never
  constructs, parses, or opens an address — `QUrl` and a literal scheme are
  both refused here by `architecture_boundaries`, so the
  system-browser capability is host-owned and lives outside this adapter.
  The sole inert exception is the unnamed `const QUrl&` parameter required by
  `markdown_document::loadResource`: its exact guarded implementation returns
  a valid empty byte array for every resource and never inspects the address.
  Link destinations remain untrusted text gestures for application admission.
  RFC-BPR-0084's images keep that rule: the reader sends image sources as
  untrusted text and draws only the decoded pixels of
  `application::markdown_image_projection` through its own text-object
  handler; it never loads a resource, builds an address or receives one. The
  decoder (`markdown_image_decoder`) reads bytes the host hands it, by
  signature, and performs no effect.
- Public-preview presentation receives only
  `bpr/application/public_preview_projection.hpp` in addition to the ordinary
  GitHub projection. Its explicit unavailable facts and semantic gestures must
  not become provider, credential, transport, or effect access.
- Do not place canonical GitHub, ledger, or semantic policy in Qt objects.
  For Home's [Returned or Waiting?](../../../docs/architecture/home-next-move.md)
  label, display the result of `core::next_move_for`.
- Keep presentation wording and Qt-local state at this boundary.
- Test QAction translation, focus, accessibility, sizing, high DPI, rendered
  state, and the absence of whole-model resets.

## Layout, theme and interaction state

- Inherit the application and operating-system palette, style, and font. Do
  not force a palette or style, and do not add QSS. Refresh derived
  presentation values when Qt reports application palette, font, style, or
  theme changes.
- Keep connection, locator, pull-request, and conversation hierarchy compact
  and responsive. Secondary capability, rate-limit, and exact-identity facts
  belong behind disclosures rather than competing with the primary review
  content. A chevron disclosure is a `disclosure_button`, which paints its
  bar, title and chevron from the palette's raised surface and text roles. A
  plain `QToolButton` with an arrow is drawn by the platform style, which on
  macOS is a native bezel in the system appearance's grey under the
  profile's text.
- The same bezel takes any auto-raise `QToolButton` or flat `QPushButton`
  outside a real `QToolBar`. Build those as `quiet_tool_button` or
  `quiet_push_button`: name a card's ground with `set_surface(Base)`, a
  ground no role holds (a code block's header) with `set_surface_colours`,
  and a one-colour mark with `set_tinted`. A popup is a window, and Qt gives
  a window the desktop's palette, not its parent's: once a profile is
  applied, every popup with a parent (a `QMenu`, a submenu) wears its
  parent's palette as it is shown (`popup_palette.hpp`, [[BPR-2356]]). A
  popup without a parent takes its opener's palette with every role set, and
  a popup that sets its own palette keeps it. `qt_button_faces` and
  `qt_button_faces_cocoa` measure every such button against its painted face.
- Preserve local expansion and selection across incremental accepted
  refreshes whenever the semantic identity still exists.
- Presentation preserves what the user is holding (RFC-BPR-0136). A view
  that rebuilds widgets for a new presentation carries the user-owned
  transient state of the same stable identity into the rebuilt widget: editor
  text, cursor and selection, scroll position, and whether it is being
  edited. Stored state replaces it only when the identity changed or the user
  committed or cancelled. Every view that both rebuilds on `present()` and
  hosts an editor has a present-while-editing case
  (`tests/support/present_while_editing.hpp`): type, move the cursor, deliver
  an unrelated presentation, and check that all of it survived and that
  commit sends the typed text. `src/held_editor.hpp` does the carrying:
  `hold_line`/`restore_line` and `hold_text`/`restore_text` copy the state,
  and `keep_line`/`adopt_line`/`show_kept`/`drop_line` keep the editor itself
  across the rebuild. A secret (a token) is always kept, never copied into
  another `QString`.
- No drawer ever pans sideways (owner, look workflow-v002: "This should be a
  rule by now"). Every drawer tab fits the drawer's narrowest width: labels
  wrap, a row of controls that may not fit is a `detail::wrapping_row`
  (`src/wrapping_row.hpp`), and a button naming something user-supplied
  shortens the name and keeps it whole in its tooltip. Turning a scroll
  area's horizontal bar off is not a fix: a trackpad still pans it.
  `qt_drawer_surfaces_fit_scale_100/125/200` checks every drawer tab of
  every surface at the narrowest and a wide width for a horizontal bar,
  sideways range and content wider than its viewport; a new drawer tab or
  drawer state joins that course in the same change.
- A word-wrapped label is as tall as its words at its width. A size policy
  set after `setWordWrap(true)` replaces the one that carried its height for
  width; build it with `setHeightForWidth(true)`. A `QFormLayout` of wrapped
  values is `AllNonFixedFieldsGrow`: the macOS style's default keeps fields
  at their size hint, and their heights follow the wrong width. The drawer
  course refuses a wrapped label shorter than `heightForWidth` ([[BPR-2506]]).
- The right drawer is also held to that rule in the application's own
  window (owner, 2026-11-25, of a card that passed the Qt course and still
  panned: "This made the drawer have a horizontal scroll which should have
  been disallowed by our tests."). `application_composed_drawer_fit_scale_100`,
  `_200` and, on macOS, `_cocoa`
  (`tests/end_to_end/composed_drawer_fit_public_path.cpp`) drive the desktop
  composition with the Fixture agent through Comments, the Agent tab, the
  tour's tab with its chats in the drawer beside it (RFC-BPR-0133), the
  drawer's follower and the file's, the report's and the tour's tab in front
  in turn ([[BPR-2458]]), drag the drawer to 280, 300, 340 and 420 pixels in
  each state, and refuse a horizontal bar, sideways range, content wider than
  its viewport, a control outside the drawer, a button narrower than its
  words, a chip drawn over another, a button's face or a text field cut by
  a part that holds it, and a tool button the platform style draws. It also
  refuses a label or button drawn over what a scroll area scrolls, anything
  between the Agent tab's header row and its transcript, and the words
  RFC-BPR-0130 replaced ("Native continuation", "Transcript replay",
  "Native:", "Private history and runs") on any label, button or menu item,
  and a chat whose header is not the one `chat_header_view` row or that
  still shows a control the header replaced. It opens the side chat about a
  finding as well and judges that column at each width it can have.
  A state a real run
  reaches (an activity line, a suggested prompt, a refused question, a moved
  head) joins that course: a window nothing composed never shows it.
- A state is what the window shows between two gestures, not only where a
  flow ends. A course that presses on to its destination judges and draws
  only the destination: sweep the drawer after each gesture a person can stop
  at (the draft running, its proposal waiting before Apply all, a text being
  edited, a question asked before its answer, one part applied of two). The
  owner, 2026-11-25, of the proposal Draft Tour leaves, its four buttons cut
  to "dit tex" through several rounds of looks: "It still looks exactly the
  same this must be an offscreen vs on screen render issue at this point if
  we're this many iterations deep." It was not a render issue. The course
  had pressed Apply all on its way to the route, so the state the owner sat
  in was never measured or drawn, and every look showed a later one.
- A composed render is the window on screen. Held against the owner's
  screenshot of that proposal (the same state, a 280 pixel drawer, the
  display's own scale), the course's render drawn off screen under
  `BPR_NATIVE_LOOK=1` had every pixel equal but the drawer's one-pixel edge.
  When a look and the owner's screen disagree, find the state, the width and
  the scale the owner is at before suspecting the renderer, and hold the
  render against their screenshot pixel for pixel before saying it matches.
  Three things do differ, and the course settles each:
  - Scale. `QT_SCALE_FACTOR` multiplies the display's own scale, so on a
    Retina display a factor of 2 draws at 400%. Draw natively without it for
    what the owner sees (200% there), and with 0.5 for a 100% display. A
    render's name carries the scale it was really drawn at.
  - The active window. The window a person looks at is the active one: the
    selected tab reads selected and a default button wears its accent. The
    platform never makes a window active that is kept off screen, so the
    course tells Qt it is (`QApplication::setActiveWindow`) before it judges
    or draws.
  - The keyboard. A course presses buttons by program, which leaves the
    keyboard where no pointer would; when that control is hidden or
    disabled Qt hands the keyboard on as if Tab were pressed, and the next
    button wears a focus ring no pointer-driven person sees. The course
    takes the keyboard off its own leftovers (`leave_no_keyboard_behind`)
    and leaves it where the window itself puts it (a question's safe
    answer, a field opened to write in).

## Agent sessions and chat

- The application hands an agent only the environment names its profile
  allows (`HOME`, `PATH`, the temporary folder), so a `BPR_FIXTURE_AGENT_*`
  variable set in a composed course never reaches the Fixture agent. A state
  that shows only while a turn runs is held open with a file: the course
  runs its own copy of the agent and, while `hold-turns` stands beside that
  copy, every turn waits (`course::hold_turns`, `release_turns`). A look is
  then as long as it takes, at any scale, and the turn ends when the course
  says so.
  The fixture `agy` is scripted the same way ([[BPR-2426]]): an `acp-script`
  file beside its copy names its answer (`signed-out`, `old-version`,
  `acp-v2`, `no-close`, `no-start`), which a setup Check reaches.
- A row of a part's quiet choices that ends in its one worded action is a
  `detail::wrapping_row` with `set_last_trails(true)`: the action keeps the
  row's right end on one row and when the row wraps. Icon tools the app
  already uses (the comments' pencil and trash) stand for Edit and Discard
  there, each a `quiet_tool_button` with its name first in its tooltip and
  as its accessible name; a choice that only opens another surface the
  drawer already offers has no button of its own.
- A chat's transcript keeps itself at its end (`stick_to_bottom`), so one
  taller than its viewport cuts a turn at the top, wherever that falls. It
  gets a
  `transcript_edge` as well: a hairline on the viewport's first row while a
  turn is cut there, and only then. Without it the cut turn reads as covered
  by whatever is above (owner, 2026-11-25, of a question cut under a line of
  the header: "partly hidden under the Native continuation line"); nothing
  lay over it. The composed course refuses a transcript that keeps its end
  and has no edge, one with a turn cut and no edge drawn, and an edge over a
  first turn that is whole. What a chat says of its session (carried over,
  cannot be picked up) is a quiet notice on the question field, never a line
  between the header and the transcript.
- A chat with an agent wears the one header row, `chat_header_view`, drawn
  from `core::plan_chat_header` (RFC-BPR-0130, header A): what the chat is
  about on one line that ends in an ellipsis, its place under it, then Show,
  History where the chat keeps sessions or Copy conversation where it keeps
  none, Expand or Restore, and Close. Which of them a chat has is core's
  decision (Expand's is `core::chat_expansion_offer_for`, which the window
  hands each chat); no chat builds a header row of its own, shows or hides a
  tool of the row, or adds a button to it (New session is History's first
  item). Expanded, the chat covers the code up to the drawers on the left and
  its body (the part `set_measured_body` names) keeps a readable measure under
  a row of the column's whole width; the window lays it out
  (`workbench_window_chat_expansion.cpp`) and Restore puts the splitter back
  exactly. A session's cost and the
  revision it reads are in History, never on the chat's face. The Agent tab,
  a tour part's chat and the side chat about one review item keep sessions
  (the item's since stage 7, under its own native scope,
  `application::item_chat_native_scope`); a local draft's discussion keeps
  none. Every chat that keeps sessions builds History from the one
  `chat_history_menu`.
- A chat with an agent places the one composer, `chat_composer`
  (RFC-BPR-0130 stage 2): the field, its chips above the words, the words,
  the chat's tools and Send, with Return, Shift+Return, Command+Return, the
  input method and the skill list handled there and nowhere else. Send and
  Stop are drawn from `core::decide_chat_send`; a chat enables Send and says
  in its tooltip what it does, and does not restyle, retitle or add a Stop of
  its own.
- A chat with an agent draws its conversation in the one transcript,
  `chat_transcript_view` (RFC-BPR-0130 stage 3), from a
  `core::chat_transcript` its projector makes (`core::project_follow_up`
  for an item's chat, `core::project_tour_thread` for a tour part's, the
  whole tour's and a local draft's discussion, `core::project_agent_thread`
  for the Agent tab, which keeps its cards: `chat_transcript_look::card`,
  open question 1's default). The view changes only the turns
  `core::chat_transcript_delta` names, so a reply that grows never draws the
  other turns again; a chat does not rebuild its column. What a chat hangs on
  a turn (a proposal, a card) is an attachment its projector names and its
  factory makes: the Agent tab's verdict over the reply, and its report row,
  Draft all and finding cards under it, too. An attachment widget stands in
  its turn's layout itself, so one whose parts are all hidden hides as well
  (shown, a holder of hidden cards still takes the column's spacing); one
  made after
  its turn is reached by Tab where it stands. A turn's
  ending line is `core::chat_ending_words` in every chat: who, how long,
  what it cost.

## Drawer tabs and document selection

- The right drawer's tabs follow the document tab in front (owner,
  2026-12-01: "the drawer's tabs need to get swapped out depending on which
  document tab is active"; "there should be only tour when the tour document
  is active"): `core::decide_drawer_tabs` says which tabs it has (the mode's
  own beside a file, Chats alone beside a report, Tour alone beside the
  tour's tab) and the window swaps them (`workbench_window_drawer_tabs.cpp`).
  Turn the drawer with `request_drawer_tab`, never `TrayTabs->setCurrentIndex`
  from new code: the core routes it (`core::route_drawer_tab`), so a tab the
  document's drawer does not hold is remembered for the code and only a
  person's gesture (`drawer_tab_ask::gesture`) brings a file's tab in front.
  The tray's one change handler is `tray_tab_changed`; do not connect another
  to its `currentChanged` to choose a page. A swap hides a page and never
  rebuilds it, so every chat, draft and scroll position is where it was, and
  it never changes the drawer's width. `qt_drawer_tabs_scale_100/200` and the
  composed course hold it.
- With a report in front in Review or Author the drawer holds the report's
  side chats, never a file's comments (owner, 2026-11-30: "when a report is
  open maybe the drawer should just contain the side chat sessions"):
  `report_chats_drawer`, its page and rows from
  `core::decide_report_chats_page` and `core::plan_report_chats`. The one
  `item_side_chat` stands in that drawer (`set_in_drawer`, no seam to drag)
  while it belongs to a report's tab, and is the column beside the code
  otherwise; the window opens it through `open_item_side_chat`, which
  decides where, and never by placing it itself.
- Feedback is a report too ([[BPR-2634]]; owner, 2026-12-15: "I think it
  needs to move to a document tab report style"): `AuthorFeedbackPage` is a
  page of the document column under the tab keyed
  `core::feedback_report_key`, shown and hidden by `apply_report_surface`
  like the agent's report, never a drawer page. Its asks leave as a
  `core::feedback_suggestion_plan` through
  `local_draft_dispatch::SuggestFeedback` and its Chat as a
  `core::follow_up_subject`; the page starts no run. A test that needs the
  report opens it through a tab dispatch
  (`tests/support/document_tab_stand_in.hpp`), not by showing the page.
- Author's drawer beside the code is Workflow and Agent, with no Tour and no
  Feedback tab ([[BPR-2653]]; owner, 2026-12-16: "I'm not sure that the tour
  drawer tab or feedback drawer tab justify their existence anymore. Both
  could just be opened from a button in workflow I think.", and "in author
  that is, in review tour tab is still fine"). The tour's tab and Feedback's
  report open from rows of the Workflow checklist: `core::with_tour_row`
  (button `authorReviewTour`) and `core::with_feedback_row` (button
  `workbenchFeedbackOpenReport`, state from
  `core::decide_feedback_workflow_row`, a recovery task under it as
  `workbenchFeedbackStanding`). Add no drawer tab to Author for a document:
  give the Workflow a row. Review keeps Comments, Tour and Agent, and a tour
  is followed there (`core::tour_follow_mode`).
- A local draft's file has a document tab ([[BPR-2642]]; owner, 2026-12-15:
  "then I have a file open without a document tab"). While a draft shows,
  the comparison shows a file exactly while the strip has the tab
  `core::show_local_file_tab_intent` keeps. A person's gesture for a draft's
  code goes through `workbench_window::show_local_code`, which brings that
  tab in front; `apply_local_comparison` names it behind whatever is in
  front. Do not `choose_modality(review_modality::review)` for a draft's
  code: `core::local_code_mode` decides the mode, and Author stays Author.
  The left drawer's tabs are `core::decide_left_drawer_tabs`' (Author has
  Files and Search beside This update). Author's Edit view is a page of the
  document column placed by `place_document_column`, never a page of
  `CentreStack`, so the tab strip stays over it.
- Feedback's report is never closed for its code ([[BPR-2643]]; owner,
  2026-12-15: "It should not close the report it should stay open in
  author"). Code asked for from the report goes through `show_local_code`
  and opens beside it; `close_local_tour_tab` closes the tour's tab alone.
  Find on a report's page is `report_page_find` (the pane's
  `source_find_bar` after `set_page_scope`), reached through View > Find
  while `core::decide_find_key` names the report; do not write a second
  find widget for a page of words. What is undecided, the next undecided
  item and the head's words are the core's (`undecided_feedback_items`,
  `next_undecided_feedback_item`, `undecided_feedback_words`).

## Feedback and review tours

- Implement on Feedback's report is the core's decision, and a disabled
  Implement always has its reason beside it ([[BPR-2683]]; owner,
  2026-12-18: "the implement button is disabled, not clickable. So I'm
  stuck"). `present_feedback_implement` shows
  `core::decide_feedback_implement`: the button's enabled state, the line
  over its row (`workbenchFeedbackImplementWhy`) and that line's one action
  (`workbenchFeedbackImplementGo`). Do not work out the enabled state in the
  window, and do not leave a reason in a tooltip alone. The same goes for any
  decision button added to the report's foot.
- `build_feedback_items` rebuilds every card, and carries what the user
  holds across it ([[BPR-2683]], RFC-BPR-0136; owner, 2026-12-18, of Return
  in an answer's field: "it scrolled me back to the top"): the card in use
  stays where it was on the page, the keyboard returns to the control of the
  same object name in the same item, and an answer being typed keeps its
  words and is not committed by the rebuild. A control added to an item's
  card that can hold the keyboard needs an object name, or the rebuild drops
  the keyboard from it. Never hide or delete a card's focused control before
  taking the keyboard from it: Qt hands it to the next control and the
  scroll area follows.
- A moved tour's notice, its trash and its picking mode ([[BPR-2679]];
  owner, 2026-12-18: Pick new lines "landed on a diff with no guidance on
  what to do", "Delete should ask for confirmation, with Shift bypassing
  it"). Every word and decision is `bpr/core/tour_fix_up.hpp`'s: which stops
  Fix with the agent asks about, the proposal and what may be accepted, the
  remove question and whether a press asks, the picking band's words and
  whether Use can be pressed. Do not word any of these in Qt. A stop's trash
  is `trash_icon_button`, the last control of the stop's row on every stop,
  at its right end ([[BPR-2690]]), and it goes through `ask_remove_stop`; do not connect a trash or a
  Drop stop to `remove_stop` directly, and do not move the trash by a stop's
  state. The question is a non-modal `QMenu` at the control pressed
  (`remove_question()`); a test answers it by triggering `tourStopRemoveYes`
  or `tourStopRemoveKeep`, and sends a real Shift mouse press to bypass it.
  A written stop's controls are one row: Cancel and Accept, with Enhance,
  More and the trash (`tourStopActions`) at its end; at rest Enhance and More
  give way and the trash keeps its place, as each card's trash ends its own
  row. Those three wear one face at one square (`paint_stop_tool`,
  `stop_tool_side`; owner, 2026-12-18: "so all 3 match style"); do not give
  one of them a native bezel or another size. Enhance is a raised chip only
  while it says something in words (Generate comment, Stop drafting). Pick new lines is More's
  menu alone (`tourStopMorePickLines`), on every stop, moved or not, through
  `choose_stop` ([[BPR-2686]], [[BPR-2687]]). The linked-code tools (Link
  selected lines, Unlink, the Linked code list) and Use selected lines with
  its Alt+Shift+U key are gone (owner: "I dont know how to use or what these
  link options would even do"); do not bring them, or a second row of
  tools, back. `tour_editor_action::retarget_stop` is Use these lines, the
  band's and the code menu's.
  The band over the code is `tour_line_pick_band`, placed by
  `workbench_window_tour_line_pick.cpp` while `picking_lines()` names a stop
  and the code is in front; ending a pick goes through `finish_line_pick` or
  `cancel_line_pick`, which work whether or not the tour's tab is back in
  front yet. A reader that shows code from a permalink joins `readers()` (or
  it never receives its snippet) and is held by a host that follows its
  height (`reader_host`). A word-wrapped label takes its size policy before
  `setWordWrap(true)`: a policy set after clears the height-for-width the
  wrap set, and the label is laid out at its unwrapped hint.

## Authoring, reports and agent actions

- Author's Edit view numbers its lines and finds and replaces in its file
  ([[BPR-2672]]; owner, 2026-12-18: "edit file on disk doesn't have line
  numbers. Doesn't have find and replace or just find in file").
  `suggestion_editor::set_line_numbers` owns the gutter's measure (a review
  pane's); do not number lines beside the editor. Find is `editor_find`: the
  pane's `source_find_bar` after `set_replace_scope`, a child of the Edit
  page, not of the editor (the editor keeps Tab while it is editable).
  Matches, steps and replace ranges are the core's (`core::find_in_text`,
  `step_text_find`, `plan_replace`, `plan_replace_all`), and a replacement is
  `core::replace_ranges` applied by the editor, so it is one undo step; do
  not edit the text a second way. View > Find, Next, Previous and Find and
  Replace reach it while `core::decide_find_key` names the editor.
- The draft surface (`LocalDraftShown`) shows two things: a local draft, and
  a pull request's worktree ([[BPR-2684]]; owner, 2026-12-18: "it is on GitHub
  already so I don't understand why it says local draft in my title header").
  Never write "local draft" on it from `LocalDraftShown` alone: the core says
  which it is (`core::window_subject_of`). The title row's name and chip are
  `core::decide_title_identity`'s, shown by `update_strip_identity` and the
  one `draft_state_chip` (`set_kind`: Draft or Local); add no second chip and
  no words trailing the title. The bar's Seen, Read and Accept are
  `core::decide_file_progress`'s, applied only by `settle_file_progress`: do
  not show or hide `workbenchProgressTrackAction` anywhere else. `Receipt` is
  the receipt of the file in front and `HeldReceipt` whatever the host last
  published; in a worktree a receipt of another file never reaches the steps.
  The worktree's Files rows take the pull request's marks by path in
  `present_local_overview`, from the overview kept behind the draft.
  A worktree's author case, and so the Workflow drawer's words and handoff,
  is `core::draft_author_case`'s ([[BPR-2691]]): never call a pull request a
  draft unless GitHub says so. Home's In preparation rows take their reason
  from `core::decide_preparation_row` and draw the Local chip with
  `paint_draft_state_chip`, the chip's own painter.
- A change to a report's finding that its chat proposes ([[BPR-2465]]) is the
  chat's own card, an attachment of `core::chat_finding_edit_proposal`: each
  part that changes as Before and After, what the new place takes
  (`item_chat_target_words`, in the draft warning's ink where GitHub cannot
  attach a comment), Finding in the report and Its comment as two choices in
  a `detail::wrapping_row`, then Apply and Discard. The chat decides nothing:
  which scopes exist, whether the place can be applied to and what an Apply
  changes are core's (`finding_edit_scopes`, `finding_target_verdict::applies`,
  `apply_finding_edit`), and each press leaves as an intent. The report draws
  an edited finding from `core::edit_report` and says what the reviewer did
  with `core::finding_history_words` under its keep action, with Restore
  original; it never rewrites the answer it was given.
- The Agent tab holds no other widget's control and reads none
  (RFC-BPR-0130 AC07). The window hands it values (`agent_tab_run`, the
  session's `side_chat_projection`, the findings delivered) whenever the
  launch panel, the side chat panel or the finding queue is told something,
  and maps its `agent_tab_intents` to them; the question field's words are
  the tab's own. A course that asks the Agent tab types in
  `question_editor()` and presses `ask_button()`, never the hidden side chat
  panel's words and Send, which no longer reach the tab. Its running turn is
  `core::reduce_agent_live_turn`'s.
- A chat with an agent says a send refused, a run stopped before answering,
  a moved head and a carried-over conversation (or one the agent cannot pick
  up) with the one notice, `chat_notice_view`, drawn from a
  `core::chat_notice` its planner makes (`plan_send_refused_notice`,
  `plan_stopped_notice`, `plan_moved_head_notice`, `plan_session_notice`;
  RFC-BPR-0130 stage 6, AC08). The moved head is the pinned-revision card in
  every chat that keeps sessions, with Continue at the revision read and New
  session in that order; a suggested prompt waits on it with
  `core::chat_moved_head_wait_words`. A chat does not word one of these
  states itself, nor build a line or card of its own for it.
- A card the next question waits on, or that reports the turn at the thread's
  end, stands on the question field (`agent_tab_view::dock_banner`), not at
  the head of a thread that keeps itself at its end: the card that asks which
  revision to go on with, and the report of a run that stopped. Content of any
  length on such a card (the stopped run's log) is bounded and scrolls inside
  it, so the field and the card's choices stay in view. While a card asks for
  a choice, everything that would send is held to it the same way: a typed
  question is refused in place and a suggested prompt is greyed with what to
  choose first as its tooltip (`agent_suggestion_list::set_usable`), never
  left enabled to be refused after the press.

## Text, accessibility and diff rendering

- A chat's conversation and question field, the comment cards, a report's
  page and the tour's tab are reading surfaces (`make_text_zoom_root`,
  `text_zoom.hpp`; the tour editor only while it is the tab's document,
  `end_text_zoom_root` hands it back to the drawer's route): Text
  zoom rescales every font drawn inside them by the ratio of one step to the
  next. A part inside one takes its size from the font it is given (bolder,
  larger or smaller than `font()`), never a number of points set after it
  is shown, and takes a font it is handed whole (the code font) through
  `at_text_zoom`. The composed course refuses a part left near the
  interface's size in a zoomed conversation.
- A `QPlainTextEdit` that wraps at its width can still be given a few pixels
  of sideways range (Qt measures a block it lays out again as its widest
  line and some room more), which shows a horizontal scroll bar under words
  that all fit. A drawer's field of wrapped prose is passed to
  `detail::hold_wrapped_text_still` (`src/wrapped_text_field.hpp`).
- A chip that paints its whole rect (`quiet_push_button` with words) is laid
  out by that rect where chips stand side by side or one under another:
  `setAttribute(Qt::WA_LayoutUsesWidgetRect)`. The macOS style lays a push
  button out by its bezel, which is smaller than the widget, so without it
  each chip is drawn over the edge of its neighbour.
- A native push button, check box or radio button at the edge of a container
  with no margin takes the same attribute: the macOS style lays it out by
  less than it paints and the container cuts the rest (a button's lower edge,
  a check box's descenders). Offscreen never shows it. `tests::cut_controls`
  (`tests/support/cut_controls.hpp`) finds them; a new surface with such
  controls calls it and registers its course under Cocoa as well
  (`*_native_look`, `*_macos_style`).
- A label inside a `QToolBar` or a `QAbstractButton` draws in `ButtonText`,
  so a tone set on its palette's `WindowText` is not seen. Give it
  `setForegroundRole(QPalette::WindowText)`.
- Custom delegates must retain native selection and focus painting, wrap
  remote literal text without elision, and derive colors and fonts from the
  current style option.
- A colour that means something keeps its hue on a selected row. Qt draws a
  selected item's text in `HighlightedText` whatever colour it was given, and
  tints its icon. A delegate draws such a part in `row_ink`, hands the style
  its text colour with `set_row_text_ink`, and makes a state's icon with
  `row_icon`; a list whose items carry `setForeground` colours uses
  `row_ink_delegate` (`selected_row_ink.hpp`). `tests::expect_rows_keep_colours`
  (`tests/support/row_colours.hpp`) paints every row of every list of a window
  both ways and names the ones that lose a colour: a new list's course calls
  it.
- Announce one combined, polite, deduplicated accessible status update for a
  published presentation change. Do not announce every field mutation.
- The selected diff workbench admits results only for its exact current loading
  context. Failure, invalidation, and selection replacement clear measured
  geometry before any late publication can render.
- Retain one semantic index per accepted immutable diff. Ordinary scroll may
  project cached axis geometry and visible paths, but must not validate the
  full result, scan pane text, rebuild an unchanged axis, or sort all changed
  entries.

## Rendering checks and platform constraints

- Treat offscreen forced-style renders as deterministic layout evidence only;
  they do not verify system appearance integration.
- A render shown to the owner is made the way main's `qt_button_faces_cocoa`
  draws: Cocoa with `Qt::WA_DontShowOnScreen`. Any Qt test executable of
  `tests/adapters_qt` does that for every window it shows when run with
  `QT_QPA_PLATFORM=cocoa QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1
  BPR_NATIVE_LOOK=1` (and `BPR_NATIVE_LOOK_SCHEME=dark` or `light`):
  QMacStyle, the system palette and fonts, nothing on screen
  (`native_look_startup.cpp`, `qt_native_look_*`). A target declared after
  the loop that links that file, and every one of `tests/end_to_end`, hides
  its windows only if it lists the file itself: without it a Cocoa run opens
  them on the owner's desktop. The owner's look of
  2026-11-10 ("some kind of theme disparity ... between what I see and your
  offscreen renders") came from offscreen renders: Fusion, always Light,
  another font database.
- A look of a control is drawn from the window that composes it, in a
  built-in theme applied with `appearance_profile::apply_to`, and saved under
  a directory named for the platform and style that drew it. Do not grab a
  part out of a bare panel, add a reference widget to the row being drawn,
  set a made-up palette or force the macOS style under offscreen: the row has
  no layout, a theme's `Highlight` is its pale selection colour and not the
  default palette's strong blue, and offscreen cannot draw Cocoa. The owner,
  2026-11-24: "your screenshot captures look busted, but the frozen build
  looks better than those." `render_drawer_filters` in
  `tests/adapters_qt/github_conversation_panel_tests.cpp` is the pattern. A
  window kept off screen is never made active, so a look that shows keyboard
  focus tells Qt the window is active first.
- A look of the right drawer (Comments, the Agent tab, the Tour tab's chats
  and follower) or of the tour's tab is drawn by the composed course above, from the application's own
  window with the Fixture agent: `BPR_COMPOSED_DRAWER_RENDER_ROOT`, under
  `BPR_NATIVE_LOOK=1`. The owner, 2026-11-25, of a tour chat drawn as a
  window of its own with canned turns: "No, doesnt look like your
  screenshots." The real chat sits in the drawer a person drags, beside the
  tour's tab, and shows what only a run makes: its activity line, its
  prompts, its notices.
- On Windows every Qt test executable of `tests/adapters_qt` runs offscreen
  with the Windows fonts (`QT_QPA_FONTDIR` from `%WINDIR%` unless set) and
  Segoe UI 9 pt (`windows_fonts_startup.cpp`, [[BPR-2200]]). Without them
  offscreen falls back to an unnamed font twice as wide. Do not set fonts per
  test; a layout that only holds in one font is a product bug ([[BPR-2199]]).
- Treat `assets/dif/source/` plus the manifest as the editable Dif authority;
  never hand-edit `assets/dif/generated/` or use a generative prompt as the
  regeneration source.
- A Dif source, manifest, generator, generated-product, or preview change must
  regenerate into an empty directory, pass `dif_assets_contract` in dev and
  core-only, pass the selected-graph boundary verifier, and receive a new
  digest-bound attended verdict before runtime selection.
- Keep Dif resources, clip/frame state, and animation mechanics in Qt. Do not
  move them into core or the application host. Preserve the owner's requirement
  that the plus/minus prop remain separate from Dif's core base representation.
- Do not name a local, parameter or lambda capture `data` or `d_ptr` in this
  adapter. It hides a Qt base class data member, which MSVC reports as C4458
  and the Windows build refuses, while Clang and GCC say nothing.
  `architecture_boundaries` refuses it on every host. A name that matches only
  a member function (`size`, `width`) does not warn.
