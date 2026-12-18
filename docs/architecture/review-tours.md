# Review-tour authoring and GitHub import

RFC-BPR-0039's manual-authoring milestone adds a purpose-specific core aggregate
in `review_tour.hpp`. A draft belongs to one application profile, accepted host
fingerprint, account, repository and pull request. Its local ID and revision
are distinct from GitHub identities. Problem and Solution are independent raw
Markdown fields. Vector position defines stop order; titles never identify stops.

Each destination is one inclusive interval in an exact comparison,
side, commit and repository path, with a blob identity when known. Both endpoints
must have the same comparison and side. Semantic `source_line_ref` endpoints stay
zero-based; the author sees one-based inclusive lines. Original source remains separate from a
current mapping. Representing historical or unchanged source grants no native
comment-write authority. Unknown source permits local saving but prevents manual
completion. Observing a changed head marks stops for attention without rewriting
the authored head or original source.

Commands bind owner, draft and expected revision. Reorder retains IDs; duplicate
and split allocate from a nondecreasing high-water mark. Split operates at a UTF-8
byte boundary and preserves related sources in both results. Merge concatenates
bodies and unions related source destinations. Restore supports local structural
undo while retaining the high-water mark, so an undone creation cannot recycle an
ID. Refused commands return the original draft intact. These operations emit no
publication, viewed-file, resolution, approval or correctness-receipt requests.

The core admits up to 256 stops, 64 KiB UTF-8 bytes per text field, 32 related
sources per stop, and a 4 MiB conservative encoded-size budget for authored prose,
retained baselines, identities, paths and metadata. A destination path is at most
4,096 bytes. Bounds refuse the whole command; they never truncate prose. Incomplete
local drafts, including an empty brief or skeleton stop, are valid saved state.

Persistence, workbench composition, public navigation and remote publication are
separate acceptance surfaces. The core tests alone do not establish any of them.

The admitted profile-private `state/v1/review-tours.sqlite3` keeps database schema 1 and writes version 7
payload records under application ID `0x42505254`. The exact owner and local draft ID
form the primary key. Payloads are bounded binary records with an integrity
digest; unknown schemas or corrupt payloads refuse rather than pretending that
the draft is absent. At most 128 drafts are retained with no automatic eviction.
The existing private-root admission, hardened connection, WAL and full synchronous
commit policy apply. Saves compare the expected revision inside one transaction.

The application host coalesces edits while a save runs off the decision lane.
A later acknowledgement never replaces newer editor text. Orderly shutdown
drains the last accepted edit. A failed save remains visibly unsaved and requires
an explicit retry; a conflicting save preserves both copies and never overwrites
the other writer automatically. Local structural undo keeps at most 16 snapshots
within 8 MiB per history direction; native text editors own text undo. Editing text
clears structural history so a later structural undo cannot erase a newer edit.
Qt routes standard Undo/Redo in the stop editor and outline to that history while
available, then to native text editing. Each structural history entry also
retains the current stable stop; a selection revision distinguishes a fresh
Undo/Redo selection intent from an ordinary save acknowledgement. Right-click
retains an existing selected group or selects the clicked stop. Ordered stable
ID sets extend the existing core move, duplicate, merge and remove commands;
validation refuses an invalid set atomically. Merge requires adjacent stops.
An internal drag from the dotted handle emits one revision-bound semantic move;
only the accepted projection reorders rows. Tab and Shift+Tab explicitly traverse
visible enabled controls, including assistance buttons, in all three prose fields.

Authored text and bounded raw remote baselines are explicit private retention
classes, outside the metadata ledger. Baselines retain raw body, source span,
remote identity/version and local generation; they confer no current remote
truth or mutation authority. Profile purge includes the exact tour store and
admitted sidecars. Local loss can lose unsent work; it never deletes shared
GitHub comments. Cold import uses the published objects described below; remote
update recovery belongs to the publication and maintenance milestones.

Prepare review tour is available to the pull request's author from Overview,
the Pull Request menu (`Alt+T`) and the Review tour row of Author's Workflow
checklist. It opens the tour's tab (RFC-BPR-0133, below) and puts the window in
Author.
Problem and Solution use independent native plain-text documents; coaching never
becomes source. Their safe Markdown preview states its HTML/disclosure limits.
Section changes and preview perform no remote operation or agent launch.

The composition binds the store to the admitted application data root and exact
accepted owner. Identity invalidation clears the displayed copy. Pending or failed
private copies remain associated with that owner and can be resumed by reopening
the pull request. At most eight such suspended copies are retained per window;
further new tours are refused with a recovery explanation rather than evicting
unsaved prose. Clean saved copies are reconstructed from the private store.
Merely opening a PR does not consume a durable tour slot: an untouched empty
seed is observed and discarded without a save.

`Add tour stop` is in the source context menu and Pull Request menu
(`Alt+Shift+T`), for the author only (RFC-BPR-0133). The stop is added at the
end of the tour and the tour's tab comes in front at the new stop, its title
ready to type. The Qt surface supplies real source-line endpoints. Composition
checks the exact accepted endpoint provenance, owner fingerprint, commit, blob
and repository path before inserting a stop. Unified selections spanning both
sides are refused rather than converted from painted rows into a false range.
Related source capture uses the same admission and stores no credential-bearing
fetch destination.

Since [[BPR-1593]] (RFC-BPR-0085 D4) the Tour tab is the route: the brief as
one card whose Problem and Solution rows open in place, then the stops as
numbered rings on an amber line, and the current stop's title, source,
explanation and actions written in place on the route. Since [[BPR-1936]] no
file chip divides the route (each stop's own chip names its file), and the
open stop's card collapses and opens again by its number, its header's empty
space, Space on the route or Return on the number; Problem, Solution and Stops
collapse by their headers the same way, and the tour does not scroll. A stop is
edited as the overview's description is: the pencil hides, the title is a
wrapping editor that stays whole, nothing else sits on the title row but the
chat toggle, and **Cancel** (Esc, the text as the editor opened
on it) and **Save** (Command/Control+Return, the default) sit at the card's
foot, after Show in code and the trash (**Remove stop**), which asks before it removes, at the trash itself, and names Undo, which brings the stop back; a Shift-click removes at once, and the trash is red while Shift is held on it ([[BPR-2676]], [[BPR-2679]]: in the tour's tab every stop has its trash at rest, on its card; [[BPR-2690]]: at the right end of its row, after Accept or the choices a moved pull request left it, so the trashes stand in one column). While a stop is written its controls are one row: Cancel and Accept, with Enhance, **More** and the trash at its end, three icons of one size and one look (owner, 2026-12-18: "the trashcan belongs in that right group", "so all 3 match style"); **Pick new lines** is in More's menu alone, on every stop, moved or not ([[BPR-2686]], [[BPR-2687]]). When Enhance or Generate comment fails, its failure notice is the last thing above that row, under the explanation and over the control that failed, and the card grows for it and closes up when it is dismissed ([[BPR-2693]]). The linked-code tools (Link selected lines, Unlink, the Linked code list) and **Use selected lines** with its Alt+Shift+U key are gone (owner, 2026-12-18: the pair was "pretty useless", and of the link options "I dont know how to use or what these link options would even do"). A stop's `Related` ranges stay in the model: merging stops keeps the merged stop's lines there so a split restores them, an agent's outline may name related places, and the agent's context lists them; nothing in the window shows or edits them. The card's trash and every stop's menu remove that stop; Undo brings
it back. Readiness reads from the ring: a green tick for Ready, an amber
number for Editing, a warning on the ring for Needs attention, a dashed ring
for Suggested. Until RFC-BPR-0133 an **Expand** button opened a tour page in
the main pane; that page, Expand and **Back to the code** are gone. The
section stack keeps its pages (stops, preview) with no visible tabs.

### The tour's tab (RFC-BPR-0133)

A tour is written in one place: a tab in the document strip, beside the files'
and reports' tabs. `core::document_tabs` gives a tab a `Tour` kind
(`open_tour_tab_intent`: one per window, opened after the active tab,
activated when it already exists), and a tour's tab is a document as a
report's is: it has no file, no comparison controls, and opening a file from
it opens a tab beside it.

Who may write a tour, and where each entry point leads, is decided in
`core::tour_authoring`:

- `tour_writing_offered(author_case)`: only the pull request's author (or the
  writer of a local draft) is offered tour writing. To anyone else Prepare
  review tour, Add tour stop, Use these lines, the Review tour row and Edit
  tour are not shown, and a private draft they had written before is kept in
  the store untouched and shown nowhere (`tour_draft_shown`).
- `decide_tour_entry(point, case)`: Prepare review tour, the Workflow row,
  Overview's button, the follower's Edit tour and Add tour stop each open the
  tab and enter Author; Edit tour opens at the stop the follower was at, Add
  tour stop at the new stop with its title being written.
- `decide_tour_drawer_content(kind, tabInFront, writing)`: what the drawer's
  Tour tab holds. With the tour's tab in front it holds the tour's chats;
  beside a file it holds the follower; with no tour and the author looking, an
  invitation; otherwise the drawer has no Tour tab.
- `plan_tour_chats` / `decide_tour_chats_page`: the rows of "Chats about this
  tour" (the whole tour first, stops in tour order, chats of removed stops
  last, unread when an answer arrived unseen) and which of its three pages
  (empty, list, one chat) shows.
- `decide_tour_workflow_row` / `with_tour_row`: the Review tour row under
  Prepare ("Not started", "Draft, 2 stops, 1 to accept", "Published").

The Qt side is one `review_tour_editor` with two faces
(`tour_editor_mode::document` and `::route`). The window moves the one editor
between the tab's page and the drawer; nothing is duplicated, so the model,
publication and recovery below are unchanged.

- **The tab (the writer).** A centred column, at most 860 pixels: the title
  row (the title, the publication's action, **Close tour**), the line of
  state, the head card (Draft Tour's row and the agent's bar), then every
  stop as a card. Since the owner's 2026-12-08 "I don't even see how to
  publish a tour anymore", the head's action (Publish…, Publish update…,
  Resume, Details) stands on the title row just before Close tour
  (`tour_head_bar::set_actions_only`), not under Draft Tour in the head card;
  the line under the title says where the tour stands, so the row has no
  state words of its own. A stop at rest reads: its title, its place as a link, its
  explanation, its own lines as a code box (the stop's GitHub permalink,
  fetched and drawn by the existing snippet host; at most 40 lines), and what
  it still needs with its Accept button. The pencil writes it in place.
  Selecting a stop does not move the code; the stop's place link, and Show in
  code on a chat's header, do, opening the file's tab. Publish… opens the
  publication section at the end of the same column.
- **The drawer beside the tab.** The tour's chats, in the drawer's Tour tab,
  through the same `report_chats_drawer` a report's chats use
  (`report_chats_words` gives it the tour's words). The drawer never widens
  for a chat; there is no chat column and no splitter.
- **The drawer beside a file (the follower).** The same tour, read: Previous
  and Next, each stop arrived at beside its code, Accept for the author, and
  **Edit tour**, which opens the tab at that stop. It has no Draft Tour, Add
  stop, pencil, trash, proposals, chats or Publish.

The tab is opened when asked and closes like any tab; the draft is saved
whether its tab is open or not. Its named way out (owner, 2026-12-08: "I have
no idea how to exit prepare tour in author mode") is **Close tour** at the
end of its title row and **Close review tour** under Prepare review tour in
the Pull Request menu, author-only and offered while the tab is open; both
send the tab's own `close_tab_intent`, as its cross does. A window reopened on the pull request does not
bring the tab back by itself (the remembered tabs are files'); any entry point
does.

What the host does around the tab:

- **A stop's place.** `navigate_tour_source` opens the stop's file as a tab
  of its own (the tab already showing it, else a new one) and returns that
  tab to the window's comparison, so a file's tab set aside before the head
  moved does not show the earlier head. Pressed while a refresh is still
  settling (the files not yet read again, or the comparison of the new head
  still being prepared), the place waits and opens once the window has
  settled (`DeferredTourSource`); a file chosen meanwhile drops it.
- **Start tour and a tour link** follow the tour beside its code: started
  while the tour's tab is in front, the first stop's file comes in front and
  the drawer follows.
- **A local draft.** Choosing a file, or a stop's place, closes the tour's
  tab and the drawer follows the tour beside the code; Edit tour, Add tour
  stop or a chat opens it again. This was built when a draft's files were
  not tabs. Since [[BPR-2642]] the draft's file has a tab of its own, which
  comes in front as the tour's tab closes; the tour's tab still closes. Add tour stop from the draft's code brings the tab in
  front as on a pull request.
- **A draft shown nowhere is not written to.** For a private draft on a pull
  request the account did not open, the host does not note the head the
  draft stands at (`observe_tour_head` asks `core::tour_draft_shown`), so its
  record keeps the revision it was saved at.
- **Reading is Review's.** Opening the tour's tab puts the window in Author,
  where a file shown is not marked seen; a file read in Review is.
- **Expand** on a tour chat (BPR-2455) widens the drawer over the tour's tab
  as it does over the code. Opening a chat widens nothing.

Since [[BPR-1878]] (owner looks v001 to v003) the tab ends with the Agent
tab's bottom bar: the same rounded field, inset as the Agent tab's question
field, holding the Agent tab's own agent picker on the right. The draft's
state and Preview and publish sit just above it; nothing is below the
picker. It is a second `agent_run_settings_picker` over the
Agent tab's `agent_run_settings_source`, so its pill ("agent · model ·
effort"), its menu and its choice are the Agent tab's, and choosing in
either shows in both. Its Model and Effort menus are the Agent tab's too,
and a tour drafting request runs with the chosen agent's model and effort
(`--model`, `--effort` for Claude Code), as a question in the Agent tab
does. As in the Agent tab it is hidden while no agent is chosen; a helper clicked then says why in the tab's notice (no agent set
up, none chosen, not this window's draft, or the agent busy). Each field's
helper uses RFC-BPR-0043's labels: **Draft from PR context** on an empty
Problem or Solution (the description's own section when it has one,
otherwise the agent's draft), **Enhance problem statement**, **Enhance
solution** or **Enhance comment** on written text, **Enhance selection** on
a selection, and **Generate comment** on an empty stop. **Copy selected
description text** copies the selection in the description's Source view
into the field. Moving on is **Next: Solution** or **Next: Stops**, on its
own row after the helpers. No notice names a control the tab lacks.

Since [[BPR-1881]] (owner, 2026-11-06) the tab follows the Agent tab's own
setup verdict, the core's `decide_agent_suggestions` that also holds the
suggested prompts back (`agent_tab_view::setup_readiness`). While the setup
is unfinished the tab's top says **Drafting help needs the agent.** with
**Set up the agent**, which shows the Agent tab at its setup's first
unfinished step, as its **Finish setup** does. Nothing opens the setup by
itself. The agent features (the three drafting helpers, **Suggest an
outline** and its insert, and the bottom bar) wear one agent accent,
`agent_accent` in `bpr/qt/agent_feature.hpp`: a deep indigo in a light
window and a soft one in a dark window (owner look v001: not red, which
reads as an error; clear of the link blue and the fixed violet), each at least 4.5:1 against the
window and base colours, with the agent's spark beside each button's words
so colour is not the only sign. They keep it after setup. Until the setup
has finished the helpers and the outline's buttons are disabled, and their
tooltips say the agent is not set up and where to set it up; the picker in
the bar stays usable, since it runs nothing. Showing the Tour tab lets the
setup look for agents, as showing the Agent tab does (RFC-BPR-0092 Q2), so
the tab can tell which state it is in.

Since [[BPR-1892]] (owner, 2026-11-06: "make the tour error a) stand out
more and b) send you there") a drafting request whose agent run fails says
so on the Tour tab, right under the control that made it (the Problem or
Solution helper, the stop's helper, or **Suggest an outline**). The notice
is a red card with a red edge and a warning mark, the Agent tab's stopped
card's red: one line, the control's own words and "failed.", then the
Agent tab's words for that outcome (`agent_tab_view::run_failure_words`,
the one copy). **Show on the Agent tab** opens the Agent tab at the run's
stopped card, which keeps the whole story, its log and **Resend**; nothing
switches tabs by itself. The notice clears when its request is made again
or succeeds, and its close button dismisses it. A stop the person asked
for says nothing there.

Since [[BPR-1900]] (owner, 2026-11-06: "the tour itself is much more of a
second agent session, separate and mostly background from my main agent chat
session", and "then it can fill its tour stops and problem and solution from
all that context") tour authoring is its own agent session, separate from the
Agent tab's chat: tour runs are not chat turns and chat turns are not tour
runs. The top of the tab has **Draft Tour**, in the agent accent. It asks
the agent, in the background, to read the pull request in the review's
workspace with read-only tools and propose the Problem, the Solution and the
stops (files, lines, order and explanations). While it runs the button says
**Stop drafting** and stops it; the author keeps writing, and leaving the
window does not stop it. Since [[BPR-2509]] (owner, 2026-12-04: "when we click
draft tour there is currently no feedback") the row under the button says
where it stands, from `core::draft_tour_progress` and its typed transitions
(`advance_draft_tour`), the same for a pull request's tour and a local
draft's: "Drafting the tour…" with the Agent tab's live line and **Open the
conversation** (the whole tour's chat, where the request is) from the click;
**Stopping…** on the button until a stopped run ends; then how many proposed
parts wait in the tour, that it proposed nothing, or that it stopped and
nothing changed. A failure is the failure notice under the button with **Try
again**. Each change of phase is announced once. A local draft's Draft Tour is
a question of the whole tour's conversation, which is why its chat counts on
the drawer's Tour tab; before this its control only went disabled. **Draft from PR context** and **Suggest an outline**
read the repository the same way and say **Stop drafting** on their own
control while they run; Enhance and Generate comment stay tool-free. Without
a clone the tab says drafting reads only the pull request's files. The answer
is a proposal under the button: each part accepted (with the author's edit in
place), or discarded, on its own; a Problem or Solution the author already
wrote says that accepting replaces it; a stop whose lines are not lines of the
pull request's files is left out before the proposal is shown, with one quiet
line saying how many and each one kept in the transcript. Stops on the change
come first; one just off it says "Outside the change"; one off it on several
lines says it won't appear when published until it's on changed lines and
offers **Move to nearest change**. An accepted stop is
added at the end of the route at its head lines, to be confirmed in the code
before it is Ready. Since [[BPR-1925]] v003 (owner: "this whole section probably
just goes away and we move the accept into the stops directly") the proposal is
not a list under the button. Each pending part waits in the tour on what it
changes. A proposed stop sits on the route, after the tour's own, under a grey
ring and rail that turn amber once it is accepted. A stop's new explanation
sits on its card, where **Ready, next** is. A proposed Problem or Solution sits
under the part's own text, with a "Proposed" pill on its step. Each has its
one worded action at the right (**Add to tour**, **Accept**, **Remove**,
**Merge**, **Split**, **Reorder**), with a pencil and a trash before it: the
pencil shows the text's Markdown source to change (Edit text, and Show
formatted while it is down) and the trash discards the part. The owner,
2026-11-25, of that row as four worded buttons cut off in a narrow drawer:
"edit and discard have pretty standard pencil and trash can glyphs in the
app"; and of Ask more, which a draft's stops also held: it "just opens the
whole tour chat, so that shouldn't even be on the draft stops". A suggestion a
part's chat holds on a card of its own has the same row: the pencil, the
trash, and Accept in words at the right. Ask more is on neither. What it did
besides opening a chat is the rule now (`core::fresh_answer_to_carry`): Draft
Tour's first draft and an Enhance run fresh, outside any chat's conversation,
so the first question asked afterwards in the whole tour's chat (however it
was opened: the tour's own chat toggle, History, feedback queued behind the
draft) starts from the draft's answer, and the first asked in a part's chat
while its Enhance suggestion still waits starts from that suggestion. The chat
says so in one quiet line on its question field ("Your next question starts
from the draft's answer.", "Your next question starts from the Enhance
suggestion.") until that question runs. A question that fails leaves the
answer for the next; a draft read back from History has no answer kept and
carries none. The row is one
line at the drawer's narrowest, and wraps before it would cut a button. A
stop's card takes the height a part waiting on it asks for, so a source the
pencil opens is whole. One line
under the button counts them, with **Apply all** (for parts no chat card holds). **Ready, next** shows only
when it can act: a read stop whose title, explanation and lines are confirmed
and which is not yet Ready. Until the lines are confirmed (Show in code, then
Use selected lines while editing) the location line says "Lines not
confirmed" and Show in code leads; a Ready stop needs no button. Pressed, it
goes on to the next stop when the stop shows as Ready ([[BPR-1936]]). Since
[[BPR-1930]] the tour's own chat proposes the tour's shape too: stops to
remove, merge, split or reorder, and a focus. The core checks each part against
the tour (a merge keeps every line of its stops), and the stops a part changes
are marked grey on the route with a pill ("Remove", "Merge with 3", "Moves to
1"). Its box waits on the card of the stop it leads, with **Remove**, **Merge**
or **Split** at the right; a new order waits above the route with
**Reorder**. A focus from the chat applies at once, with Undo on its answer; it shows as a chip under the header and rides
every later draft and chat turn. Feedback given while Draft Tour runs is
sent once it proposes, and revises the stops still waiting. **Reset tour**
([[BPR-1931]]) asks first, naming what is lost, clears the draft, its
proposals, chats and focus, and offers **Undo reset** until the tour changes;
a published tour on GitHub is not touched. Since [[BPR-2461]] (owner,
2026-12-01: "11 stops on 4 changed files with basic changes to each is just
too much") Draft Tour's request carries a stop budget the core sizes from the
change (`core::tour_stop_budget_for`): weight = files + hunks / 2 + changed
lines / 50, the target is the smallest n with n² at least the weight (1 to
10), and the cap is the target plus half of it, at least one more and at most
12. One small edit asks for about 1 (at most 2), four files of basic edits for
about 3 (at most 4), ten files with 25 hunks and 400 lines for about 6 (at
most 9). The request asks for one stop per idea rather than per file, related
edits merged, mechanical or trivial changes skipped, and fewer, richer stops.
An answer past the cap is kept whole: one quiet line under the proposal says
so ("11 stops for 4 files: Draft Tour aims for about 3.") and the author
discards stops or asks the tour chat to merge them. When Claude ran a command outside the read-only list, one
quiet line under the proposal says how many, with a link to them in the
transcript (BPR-1912). **Transcript** opens the session's runs, newest first,
in a window of its own beside the main window (BPR-1913): what was asked,
what it searched, read and ran, and what it answered or how it ended, with a
failed run's reason and log; it never opens by itself. A selection spans a
run's entries, and **Copy run** and **Copy all runs** put plain text on the
clipboard. BPR-1892's notice keeps its words and its button is now **Show the
run**, which opens that window at the run. Each
conversational request continues its exact native session under RFC-BPR-0096; small writing hooks remain one-shot. See the
[AI agent boundary](ai-agent-boundary.md#the-tour-sessions-read-only-drafting-bpr-1900).

Since [[BPR-1914]] v003 (owner, 2026-11-06: "something more like a side chat")
each part of the tour (the tour as a whole, the Problem, the Solution, each
stop) has its own side chat. Since [[BPR-1925]] (owner, 2026-11-07: "it's kind
of weird that the sidechat is so decoupled from the tour when it's really
about the tour") the chat is the Tour tab's second column, beside the tour,
not a pane at the window's edge. While it is open the drawer widens to hold
both (740 pixels at first, then the width the reviewer drags it to), and the
part under discussion carries the agent's rule: a faint wash of the accent
and its line down the left of the Problem's or the Solution's panel, or of
the stop on the route. Each part's chat button sits at the right of its
header: the Problem's and the Solution's step rows, the open stop's title row,
each stop's row on the route, and Draft Tour's row for the tour as a
whole. It shows how many turns its chat has, and it toggles: a click opens
that part's chat, a click on the open part's closes the column, and a click
on another part's switches (v002, owner: "I also want the chat button to
toggle it open and closed"). Pressed, it is filled with the agent's accent.
There are no tabs, and going to another stop on the route brings that stop's
chat while a stop's chat is open. The chat goes with the Tour tab:
on Comments, Notes or Agent it is gone and the drawer is its narrow width
again, and the Tour tab counts the parts that have a chat in the agent's
accent; back on Tour it is as it was. Close gives the narrow drawer back and
keeps every chat. Since RFC-BPR-0133 there is no chat column: a tour chat
opens in the drawer's Tour tab beside the tour's tab, at the drawer's own
width, and the paragraph above describes the column it replaced. The button,
or Open side chat in its menu, opens it, quoting the selected text; a stop's
chat shows the stop's lines in the diff, and Ask about its code quotes them.
The chat is plain: the author's bubbles, the agent's rendered replies with
highlighted code ([[BPR-1919]]), Copy per reply and for the chat. Since
[[BPR-1941]] each turn ends with the Agent tab's own line
(`agent_run_status_line`): while it runs, "● Claude Code is thinking, 0:12."
with the agent, what it is doing (making its workspace, thinking, writing)
and the time, counting by itself; then "Claude Code answered in 0:12." with
Copy, or, for a turn that ended without an answer, why and "Stopped after
0:12." with Resend and Delete, as the core's `decide_agent_turn_actions`
decides for the Agent tab's error turns. The host relays the tour session's
run events (admitted, workspace made, first output) as `qt::agent_run_status`;
Delete is `core::remove_tour_run`. A running Draft Tour shows the same line
under the tab's notice and at the end of the whole tour's chat. The folded
"Worked for Ns" and its steps are gone from the chat; the conversation window
below keeps every run's steps. Since [[BPR-1995]] (RFC-BPR-0100) the update is offered in one
place: under the newest answer that changed nothing, in every thread, "Nothing in the Solution
changed. **Update the Solution from this chat**" (or the Problem, this stop, the tour), whose link
asks for the part rewritten from the chat; the proposal is accepted, edited or discarded in the
chat. A request for a change (fewer stops, a merge, a rewrite) is answered with the change in the
same turn, as the conversation contract states; a whole-tour revision is also a card in the chat
that lists its parts in plain words, with **Apply all**, **Review each** (in the tour, where the
parts wait marked grey) and **Discard**, drawn from the one proposal so deciding in either place
settles the other. Under the transcript sit only a notice when something is not as usual (a
session carried over from a saved transcript, one the agent cannot pick up, a moved head with
Continue old revision; the first two in RFC-BPR-0130's accepted words, naming the agent), the
composer with an attached passage as a chip inside its field. What a session cost is said by its
row of History, not on the chat's face (RFC-BPR-0130); a local draft's discussion, which keeps no
sessions, says it in its Copy conversation tooltip. The header is `qt::chat_header_view`, the row
the Agent tab and an item's side chat wear too, drawn from `core::plan_chat_header`. The
sessions are the header's **History** (RFC-BPR-0130, header A): `qt::chat_history_menu`, the one
menu the Agent tab's header opens too, built from `core::plan_chat_history`, which decides its
items and whether New session can be chosen (`core::decide_new_session`); refused, New session is
greyed and says why. The header is one row (the part and its place, Show in code, History, close)
whose words end in an ellipsis rather than wrap, and `qt_tour_side_chat_width_scale_100/125/200`
holds every state of the column inside 300, 340 and 420 px with no button cut and none over
another. Enhance on the Problem, the Solution, a stop or a selection opens that part's chat
and sends its update turn there; a selection's answer replaces only the selection
(`core::confine_to_passage`). The one-shot writing hooks remain for the `bpr tour` CLI, an empty
field's draft and RFC-BPR-0051's hooks. A stop's text cites code as `path:first-last`: in the
application it is a link that opens those lines in Review, and alone on its line a snippet of at
most 12 of them at the tour's pinned head, with Show in Review (`core::rewrite_tour_references`);
published, an inline reference is a Markdown link to the commit-pinned permalink and one alone is
the bare permalink, which GitHub draws as a snippet in review comments and conversation comments
alike (established on BPR-Test, 2026-11-11). A reference that names no file of the pull request
stays as written and the publication preview says so. Each chat is its own thread,
isolated by agent entry incarnation, draft/reset generation and stable thread identity. Native turns receive current tour data without replaying BPR's shortened transcript as their memory. The conversation window described
next is the copyable record of every chat.

Since [[BPR-2322]] (owner, 2026-11-20: "make it use something akin to the side chat from the
tour onto the report tab") the tour's chat is built from parts it shares with the side chat about
one review item (`side_chat_parts.hpp`: the seam, the author's bubble, a proposal's frame and how
bubbles fit the column). Their composer is `qt::chat_composer` (RFC-BPR-0130 stage 2), the one
the Agent tab places too, with its `passage_chip`. Their conversation is drawn by the one
transcript, `qt::chat_transcript_view` (RFC-BPR-0130 stages 3 and 4): a part's runs become a
`core::chat_transcript` (`core::project_tour_thread`, a turn each run, identity the run's), and
the view changes only the turns `core::chat_transcript_delta` names, so a run that settles or a
proposal decided never draws the other turns again. A local draft's check card, the focus a turn
set, the whole tour's revision card, the refused parts, the way to ask for the change under an
answer that changed nothing, and each part a part's turn proposed are that turn's attachments;
the whole tour's feedback waiting for its draft is its last turn, with when it goes.
`qt::item_side_chat` is that second chat: a column beside the report or the code, opened by Ask
follow-up on a report's finding or a finding card and by Ask about this on the draft composer or a
thread. It replaced [[BPR-2286]]'s follow-up window. Its conversation is not a tour session: each
item's chat is a `core::follow_up_state` held by `application::follow_up_host`, every round a
fresh run carrying the item and the earlier rounds, and its one apply action (Update
suggested comment, Update draft or Draft reply) proposes text in the chat that changes nothing
until Use. Since [[BPR-2370]] (owner: "Why does the report side chat not have access to the code?
How am I supposed to ask serious follow-ups if it cant read the workspace?") a round is no longer
tool-free: it launches as a tour part's chat turn does, with read-only tools in the pull request's
workspace at the revision under review (the same workspace port, history clone and read-only
policy, MCP off), on the side chat's own `agent_invocation_host`, so a round never waits on or
reaches the tour's or the Agent tab's session. It stays fresh (path `follow-up`, no native
session): the message still carries the conversation. Its answer is the run's last message, and
the agent it needs is one with a read-only mode (Claude or Codex), as a tour part's chat needs.
One round runs at a time across the window's item chats; a second item's question meanwhile is
answered with why and sends nothing. Close keeps every item's chat. Since [[BPR-2333]] (owner, attended review
`bbbd62f881b93ad3315947522fe41e0d`: "By default its taking up too much space and I need to be able
to resize it") the column opens at 320 pixels beside a wide page and at three tenths of a narrower
one, never under 260; a drag on the seam at its left edge resizes it up to six tenths of the page,
and a double-click returns it to its default. The width a drag chose, or Reset, is the window's,
kept through the workbench host in the local workbench settings (schema 38, `side_chat_width`) as
Line details' height is. Since [[BPR-2337]] (owner, attended review
`b64bbc238073ff3b665048b611ef1c60`: "side chat is staying open when i switch off that tab. it
should be part of that tab") the column belongs to the document tab it was opened in (the report's
tab, or the file's tab for a draft or a thread): another tab hides it with its chat, words and width
kept, its own tab shows it again, and closing its tab closes it. Opened where no tab shows it, the
tab its opening brings up is its own. In the same review ("The send button on both the side chats
(report and tour) should be positioned more like the agent tab") both side chats took the Agent
tab's composer row (`composer_parts.hpp`: the field's insets, a thin rule under the words, and Send,
the default button with the send arrow, ending the row under it). Since RFC-BPR-0130 stage 2 the
three chats place one composer widget, `qt::chat_composer`, built from those parts: the field,
what the chat attaches above the words, the words (at most about four lines tall), the chat's
tools and Send. Return sends, Shift+Return starts a line, Command+Return (Control+Return off
macOS) sends the other way, plain Return in an empty field does nothing and Return is the input
method's while it composes. Send and Stop follow one rule, `core::decide_chat_send`: Send becomes
Stop while a turn runs and nothing typed could follow it, and words that would follow it make Send
Queue or Steer with Stop beside it. An item's chat takes no follow-ups, so its Send is Stop while
its round runs.

Since [[BPR-2376]] (owner, 2026-11-24: an accepted update's new code suggestion was not in the
finding's Suggested change or its draft) a finding's updated suggested comment is the one source of
what the finding suggests. The report draws the finding's Suggested change from the lines of the
comment's first fenced `suggestion` block (`core::comment_suggestion_lines`, through
`core::revise_report`). A comment with none shows no Suggested change. A plain code block is a fix
written as code, as GitHub posts it, not lines to apply. A draft that Draft comment already made
takes the update while it is still what the earlier comment drafted
(`core::decide_finding_draft_revision`), in one revisioned edit. A draft the reviewer changed is
kept, and the finding says it differs and offers Update draft.

A follow-up from an Agent tab finding card that no open report holds does the same for the draft
that card made. The card says which draft it made (`agent_tab_view::finding_card_draft`), the same
core decision is taken on it, and an unchanged draft takes the update in one revisioned edit. A
draft the reviewer changed is kept: the card offers Update draft in its row and says under it
"Drafted. The draft differs from the updated suggested comment. Nothing is published.", in place
of its state beside the buttons. A card that stops saying Drafted stops offering it.

The report does not write an updated comment out again under its finding (owner, attended review
`374cb080088e516421011d3a88d707e0`: "This updated comment section at the bottom is more confusing
than helpful. It's just restating the thing that's drawn above it."). The finding is drawn from the
update already, so its Suggested change shows once. Under the keep row one line says what is so: an
undrafted finding says Draft comment (or Keep local) takes the comment as the follow-up updated it,
a draft the reviewer changed says it differs beside Update draft, and a draft in step with the
update says nothing more. The comment it replaced is not shown either.

A finding no follow-up updated keeps its suggested comment's words under the keep row. Its
`suggestion` block is not drawn there a second time: the Suggested change above is drawn from the
same lines (`core::comment_suggestion_lines`), so a plain box of its added lines under the words was
the same restatement. The label says the change goes with the words ("Suggested comment, with the
suggested change above:"), so the comment does not read as words only; a comment that is only its
suggestion is one line saying so. A fix written in the file's language keeps its box under the words
(owner, 2026-11-21: "The code block didn't appear in the suggested comment"), because nothing above
says the comment carries it, and so does a suggestion that is not the one drawn.

Go to draft, from a report finding or an Agent answer, goes to the draft and not only to its lines
(same review: "How come when I clicked goto draft it didnt switch to the comments tab? Then goto
draft went to the comment but didn't select it, it was still collapsed so it was hard to even tell
it was the draft."). Both end in `workbench_window::open_roster_draft`, the route a Threads row and
Finish your review's list already took: the file's own tab comes in front of the report, the right
tray turns to Comments, and the draft opens in its composer, whole in the drawer and holding the
keyboard. From a report the line is chosen only once the file's tab has its own reading back,
since a tab made active is given the line it remembered. A draft the pull request no longer lists
falls back to its lines. Closed, a draft is a card on a wash of the writing blue inside a dashed
frame in that blue, with "Draft" in that ink; a Local comment wears the same card in the quiet ink.

Go to comment, on a report finding kept as a Local comment, arrives the same way
(`workbench_window::open_local_comment`): the file's own tab in front of the report, the right tray
on Comments, and the Local comment's card open, whole in the drawer and holding the keyboard. It
went to the finding's lines only, and left the tray where it was and the comment a closed note. A
Local comment on the pull request opens where it is, on Overview's Comments tab. One the pull
request no longer holds falls back to the finding's lines.

A keep action's row is arranged for the width the report is drawn at (`report_page_fit`). Rich text
lays a table row out on one line at any width and takes the room it lacks from the cells that wrap,
so beside its side chat a report stood a row's sentence a letter to a line ("at renderer.cpp:11.
Nothing is published"). The page measures a row's chips and its sentence in the row's own font and
chooses one of three arrangements. Everything on one line where it fits. The sentence beside its
chips where it has room for two lines of whole words. Otherwise the sentence under its chips at the
row's whole width, and the chips on as many lines as they need, in their order. The word that says
a state ("Drafted", "Kept", "Dismissed") keeps its line as a chip does. The page reports the widths
at which some row's arrangement changes, and the view draws the page again only when its column
crosses one; between them a new width only lays the same page out.

A draft gone to shows its first column. The comment field never has a sideways range:
`composer_code_layout::documentSize` reports a document no wider than the field, because Qt's plain
layout otherwise reports its widest wrapped line and 8 px more after a change of width, and a caret
at the end of an unwrapped code line then panned the field by those pixels, cutting the first
letters off its words. Text that arrives in the field, not typed, shows each fenced block from its
lines' start; a suggestion's caret still goes to the end of its last line, and the block scrolls to
it when the reviewer moves the caret or presses a key.

Since [[BPR-1934]] (owner, 2026-11-07: "Tour side chat should get suggestions
like the agent tab has") an empty chat offers suggested prompts under its
invitation, in the Agent tab's own component (`agent_suggestion_list`,
[[BPR-1877]]) and the agent's accent. A stop's chat offers "What does this
code do?", "Why does this change matter?", "Rewrite this explanation more
simply" and "Is this the right place for this stop?". The Problem's and the
Solution's offer "Make this clearer", "What's missing?" and "Make it
shorter". The whole tour's offers "Too many stops?", "Suggest a better
order", "Focus on …" and "What's not covered?". A click sends the prompt as
if typed, with any quoted passage. Shift-click puts it in the composer to
edit, and "Focus on …" always goes there to be finished. The core's
`decide_agent_suggestion_press` decides the press, as it does for the Agent
tab. The prompts show only once the agent is set up ([[BPR-1881]]), and they
go with the chat's first turn. Since RFC-BPR-0125 milestone 2 the prompts
are built-in suggested-prompt macros (`core::shipped_prompt_macros`): the
chat asks the core's `decide_prompt_offers` what to show, and nothing in the
chat or the application layer builds a prompt's text.

BPR-1934 v002 (owner on v001: "I want a suggest prompt for explain selection
like agent has for code, but mine for the selected block on the tour") adds
**Explain the selected block**, as the Agent tab offers Explain the selected
block for code. While text is selected in the Problem, the Solution or a
stop's explanation (its source or its rendered text), the chat offers it
first, even when the chat already has turns. In another part's chat it names
the part ("Explain the selected block in Stop 1"). Pressing it opens that
part's chat if needed and asks about exactly the selected text, quoted as the
turn's passage. With nothing selected it is not offered. The tour tells the
chat as the selection changes (`tour_side_chat::offer_selection`). The prompt
is in the same list, marked `Selection`.

Since [[BPR-1914]] (owner, 2026-11-06: "I want to ask questions, get back and
forth and have it update it") that window is the **Tour conversation**, opened
by **Conversation (n)**, which is always offered. Selecting text in the
Problem, the Solution or a stop's explanation offers **Ask about this** beside
the field's Enhance control; it opens the conversation with the passage quoted
above the ask box. A question with no passage asks about the tour or the
change. Each turn runs read-only in the workspace like a draft, and is given
the tour as it is now and the earlier turns, so a follow-up keeps its context
whatever the agent. The conversation reads as one selectable document, oldest
first, with each reply rendered as Markdown; **Copy turn** and **Copy
conversation** copy it as text. Asked to change the tour, the agent proposes:
a changed Problem or Solution, new stops, or a new explanation for a stop
already in the tour, which join the proposal under Draft Tour and change
nothing until accepted. Since [[BPR-1915]] every built-in tour prompt asks for
GitHub-flavoured Markdown that scans (short paragraphs, lists, inline code, no
headings), and a proposed text shows rendered as the preview and GitHub show
it, with its pencil (Edit text) for its source. See the
[RFC-BPR-0092 amendment](../rfcs/RFC-BPR-0092-agent-first-run-setup.md#amendment-bpr-1914-bpr-1915-2026-11-06-the-tour-conversation-and-formatted-drafts).

The stop editor retains native explanation documents by stop ID, with a
wrapping outline and separate title, explanation and related-source controls.
The context menu offers insert after, duplicate, merge selected adjacent stops,
source replacement and remove. Add also inserts after the current stop and
selects the new one. Command/Control+D and Delete act only with the outline
focused, preserving native text editing in the fields. `Alt+Shift+Up/Down`
reorders while keeping the selected group; the window's `Alt+Up/Down` change
gestures ([[BPR-1328]]) remain free. The window's First and Last change hold
`Alt+Shift+Up/Down` too ([[BPR-1532]]) and are unbound while the outline has
focus, so the reorder runs there and the change gestures everywhere else. The owner removed the separate Arrange and split controls
at attended hand-back 70; the underlying split algebra remains tested.
`Ready and next` (`Alt+Return`) marks only a complete, resolved stop Ready.
An oversized edit remains in its native document for shortening, copying or Undo.
Other fields and tour mutations wait until that edit fits, preventing a later
projection from silently replacing refused text.

Previous, Next and Return to tour preserve the independent conceptual route.
Normal file exploration leaves the selected stop and editor intact. Navigation
reuses the workbench file/diff path, then compares immutable source material
before restoring the range under the current runtime comparison identity.
Unavailable or changed material remains explicit; it never selects a nearby
line as a substitute. The ordinary opt-in “mark read when fully seen” trigger is
suppressed while Tour is shown. Neither readiness nor visiting a stop creates a
review receipt, resolution, approval, remote mutation or agent invocation.

The preview is private and lists the brief, ordered explanations, exact source
links and compatibility requirements. Remote publication has its own later
explicit Preview/Publish and recovery boundary.

## Raw Markdown and cold import

The existing paged provider reads raw comment bodies separately from display
prose, with returned IDs, web addresses, actors, review membership, versions and
available source coordinates. Numeric identities preserve the full uint64 range.
Pagination must finish before an accepted snapshot is complete. Missing raw
observations in an older recording leave a candidate read-only.

The core enumerates ordinary ordered lists in review summaries and PR comments.
An explicit description link prioritizes a candidate; multiple roots/lists require
selection. Index order, local stop IDs and displayed comment numbering remain
separate. Missing, repeated, malformed, foreign, self and mixed-author entries
remain visible; none grants mutation authority. Links are compared to exact
returned same-PR destinations and are never recursively fetched. Import refuses
to overwrite an existing private draft.

The bounded Markdown scanner excludes fences, quotes, nested lists and HTML
regions from top-level mapping. It preserves ambiguous sections/lists for manual
selection. Every editable section retains the complete raw baseline and a byte
span. Native selection translates UTF-16 positions and CRLF normalization back
to exact UTF-8 boundaries; a changed display or split surrogate is refused.
Disjoint edits validate expected span bytes and preserve all untouched material.
A custom stop body is retained whole unless its generated heading and final
navigation paragraph are confidently recognized.

Payload v2 added remote attribution, index baselines and read-only state. Payload
v3 adds a comparison-independent source destination. Versions 1 and 2 remain
readable without rewriting their content; the next save uses the current payload version. The database
schema and private-root contract are unchanged.

## Exact source and compatibility

An imported destination retains commit, optional blob, path, side and inclusive
zero-based range. It has no invented comparison digest. Native right-side
comments prefer the original commit/range. Missing original left-side source
facts remain unavailable. File/PR comment fallbacks use the provider's canonical
commit-pinned first-line permalink. The explicit tour codec extends the existing
single-line codec with ranges and historical commits, sharing canonical path
escaping and Markdown `?plain=1` handling. Parsing establishes an address;
workbench navigation checks the actual admitted commit, blob, path and side before
constructing current comparison line references. Unavailable source retains its
explanation and visible source link.

Since [[BPR-2462]] (owner, 2026-12-01, of a tour Draft Tour had just made:
"Why can't I publish a tour that was just drafted by the agent") a source
no blob names is still one GitHub can show when its lines are head lines of
a file the pull request has at the tour's current head, as GitHub listed the
pull request's files (`core::tour_source_gap_of`). A stop Draft Tour proposes
is exactly that: a head path and lines, checked against those files when
proposed, with no bytes read on this computer. Publication had asked every
stop for a blob, which only a selection confirmed in a local comparison gave;
RFC-BPR-0106's Accept replaced that confirmation, so every drafted stop was
refused, on every host and with or without a linked clone. GitHub resolves
the commit, path and lines itself, and the blob was never sent. The window
and `bpr tour` both give the plan GitHub's file list at the draft's head,
read from GitHub, so a linked clone that lacks the pull request's commits,
or none, does not matter. When a source still cannot be shown the refusal
says why, per stop: lines the pull request's files do not have at its head,
an earlier head whose code was not kept, lines before the change that were
not read, no lines chosen, or the pull request's files not read yet. Lines
are the same on every connection, so that banner offers Move the stop (or
Preview again, when the files were not read) and never Use another
connection, which stays for a stop that needs an operation this connection
cannot make.

| Intended subject | Required exact operation | Publication boundary |
|---|---|---|
| Current diff line/range | Pending line batch | One pending review only when qualified |
| Current off-hunk range | Pending off-hunk batch | Separately qualified from standalone line creation |
| Changed-file permalink fallback | Pending file-thread operation | Joins the pending review only with exact support |
| Standalone file fallback | Standalone file-comment operation | Explicit compatibility plan |
| Historical/base/unchanged source | Tour PR-comment operation | Explicit compatibility plan |

Unknown, denied, throttled and indeterminate outcomes do not authorize another
representation. Exact unsupported evidence and exact fallback support are
separate facts. Suggestion bodies cannot silently become file/PR permalink prose.
The capability key separates operations and exact source digests in addition to
host, actor, repository, API/classifier revision and freshness. Existing
standalone evidence never qualifies pending file staging. The preparation host
has no live-qualified pending-operation observation and directs the author to the authoritative publication preview;
loading source or importing an own comment does not create write authority.

## Staged publication wire contract

BPR-0999 extends the existing review-submission/mutation family with finite
pending-review operations. A batch sends the exact head and line/range comments
without an event. The recorded review ID receives COMMENT only through its
separate submission operation. Body updates use explicit PATCH/PUT; owned
pending deletion uses DELETE. Native HTTPS witnesses each mutation before
creating its Qt request. Ordinary summary and source-line publication retain
their contracts.

Raw responses retain complete numerical IDs, returned same-PR web URLs, actors,
review membership and inclusive source coordinates. A page continuation must
name the exact collection and next bounded page; incomplete membership cannot
establish ownership. The wire ceiling remains 64 KiB including JSON overhead,
100 comments per batch and ten pages per collection. Single-object responses
retain 256 KiB. The three staged review/comment list operations use the existing
3 MiB/32,768-value list budget; their aggregate is bounded at 30 MiB and their
100 entries per page, exact identities and continuation validation remain. A
busy PR's existing discussion is not a single-object response ([[BPR-1976]]).
These are fixture-tested contracts. Pending comment editability and website
visibility are not yet qualified on a live host, and pending file-thread staging
remains unavailable. No compiler, parser or read observation grants write
permission; the staged coordinator owns the journal and author command boundary.

Staged publication extends the existing review-submission family. A frozen plan
contains ordered sources/prose, exact live binding, owner/generation and any
separate description edit. The host consumes one bounded parent grant; each
transmission consumes an exact child journal revision. SQLite recovery v5 (v6 since [[BPR-1540]]) stores
one finite pending step and confirmed returned identities in the existing
private recovery database. Unknown writes are reconciled by complete reads and
are never blindly repeated. Stop/restart retains receipts and requires explicit
Resume for further writes. Live pending mutation endpoints are on by the
[owner amendment of 2026-10-09](../issues/40-parked/BPR-1222-qualify-live-github-review-tours.md#owner-amendment-2026-10-09-publication-on-and-files-changed-links).

Publication diagnostics ([[BPR-1976]]) begin in the desktop workflow and
application host before a provider exists. Standard `tour.operation` records
name preview/admission, discovery, factory, Publish/Resume, recovery, Stop and
the terminal; real staged transport reads and writes name their finite operation.
The terminal retains each classified pre-write refusal: authority, plan
validation, recovery availability, lease, configuration, binding, journal read,
credential operation, identity check, request preparation, baseline read and
journal save. Stage, state, failure category and bounded HTTP status are safe
closed vocabulary. The attempt label is SHA-256 of the existing authority
fingerprint plus its idempotency key; no prose, key, account/repository name,
source, URL, response body or credential is recorded. The existing operation
classifier admits the trace to diagnostic export; anonymized export remaps the
attempt digest inside its fresh mapping namespace while preserving correlation
across its records. A failed new attempt
retains its private draft; a pre-provider failure on Resume retains the original
staged prefix. A prior unknown write stays unknown and cannot be repeated. A read or
normalization failure establishes no remote change: verification carries a
complete match/mismatch separately from its typed read failure, operation and
HTTP status. A failed verification pauses the known journal prefix before its
next write; failed reconciliation preserves any possibly-transmitted witness as
unknown. Check status remains read-only and only a fresh explicit Preview/Resume
continues the captured plan. A read failure after earlier writes does not claim
that the entire invocation sent nothing.

## Published maintenance

An explicit update preview freezes the observed owned root, original stop bodies
and desired route in the existing staged-publication journal. New destinations
use a later pending batch; confirmed IDs survive Stop and restart. Body-only
edits preserve original threads and replies. Derived navigation changes only
where its bytes change, and the original root index is updated last. Every stop
retains an overview link through a partial update. Retirement removes membership,
not the shared discussion. Explicit source replacement creates a linked new
comment and preserves the old source binding. Published split/merge operations
retain the original discussions and prepare local replacements.

The Tour payload reads versions 1–7 and writes version 7, retaining bounded retired
stop baselines, exact baseline/local/remote conflict versions, the observed head,
per-stop reaffirmation and locally observed website changes. The existing recovery database retains its schema; staged payload
version 3 additionally stores the frozen maintenance draft and confirmed edit
prefix, while still reading versions 1–2. Existing profile purge and private-store
retention cover these bounded prose records; no shared object is deleted by purge.

Before each write the session reads exact actor/head, current owned bodies and
relevant review memberships. Website replies are preserved. A changed baseline
stops the plan and retains its desired text. These endpoints provide no evidenced
conditional body write: preflight and reconciliation cannot eliminate a concurrent
website edit between them. No operation is qualified merely by these fixture
results. Production Tour writes are on by the owner's 2026-10-09 amendment and
are qualified by the pre-release itself; the operations the BPR-Test course did
not try stay listed as untried on
[BPR-1222](../issues/40-parked/BPR-1222-qualify-live-github-review-tours.md).

Refreshing a bound tour compares its previous raw bodies, current draft and
complete website observation. Equal versions adopt website truth without writes;
two disjoint contiguous byte edits can merge. Overlap retains all three versions
in the profile store and exposes explicit local/website choices. Source spans are
mapped again from the fresh raw body. Unavailable or ambiguous observations keep
local work visibly stale, and unresolved conflicts withhold publication. Store
revision checks continue to serialize local windows independently of website
conflicts. Description changes patch the mapped brief sections and preserve
unrelated template bytes. For a first publication with neither section present,
the explicit preview inserts the brief at the beginning while retaining every
original byte; partial/duplicate sections require mapping. imported custom stop layouts retain a whole-comment
editor. Reimport from a clean profile retains only shared identities and source
addresses, without private preparation provenance or inferred viewing history.


## Revision attention and observed changes

An admitted selected epoch comparison supplies the existing deterministic line and
move correspondence. Proposed later ranges retain their exact comparison, commit,
blob and renamed path separately from the original public source. They never
create replacement subjects without the author's explicit retarget. Missing or
ambiguous correspondence stays explicit. Observing another head clears previous
reaffirmations for every stop, because identical selected bytes cannot prove an
explanation about a changed caller or contract. The author can deliberately
reaffirm an explanation while retaining its original source, including a bound
imported address whose old blob is unavailable locally.

The locally observed website-change list compares retained raw baseline versions
and ordered remote URLs. It distinguishes added, removed, reordered, changed-text
and changed-source stops without counting unpublished local edits as shared
history. A repeated equal observation retains the last differing observation;
successful publication clears that difference list. A clean profile states
“No prior local tour version.” Changed-stop navigation uses the existing outline
and does not create viewed-file receipts, approval, acceptance or resolution.

### After the pull request moves ([[BPR-2676]])

The core owns one decision for a tour whose pull request moved,
`plan_tour_head_update` (`bpr/core/tour_head_update.hpp`): each stop is
current, follows (unpublished, the same code at these or other lines), changed,
gone or not compared yet, with where it was, where its code is now and the
choices it has. `prepare_tour_follow_head` is one undoable `restore` that moves
every following stop onto its lines at the new head with its acceptance;
`prepare_tour_keep_here` puts a changed stop on the lines the comparison found
and accepts it there, which for a published stop is the explicit retarget
above. `decide_tour_publish_blockers` names every stop that keeps the tour from
being published, in a sentence, and the first to go to; the head
(`decide_tour_head`), the publication section's status and its Go to stop N all
read it. The words (`tour_head_update_title`, `tour_stop_move_words` and the
rest) are the core's; Qt lays them out as the notice over the stops and as each
stop's group of actions. When a push brings the notice, the tab is scrolled to
it once (`reveal_moved_notice`), in the tab's next showing if it was behind a
file; the open stop does not take the view back while that happens.

The host compares accepted code with a new head when the window's epoch
presentation is published (`check_tour_material`), with no file on screen. It
did so only when a selected file's comparison was published, so a tour in its
own tab stayed "not compared yet" and its update was refused as incomplete.

An update's verification reads the comments of a review published before where
they were written (`observe_staged_comments(…, aWhereWritten)`,
`original_commit_id`, `original_line`, `original_start_line`): a push moves a
comment to the new head or leaves it outdated with no line, and neither is the
source the published stop recorded. A review pending under the same account is
reported by the first read, before any write (`staged_publication_result::
Leftover`); what the author can do about it is the next section.
`published_tour` keeps a stop accepted across the "Replaces [original
discussion]" note the application itself appends.

### A review left pending ([[BPR-2680]])

GitHub keeps one pending review per person on a pull request, and a tour's new
stops are a review, so a review the author started and never sent keeps the
tour from being published. The application never adopts it, and submits or
deletes it only when the author says so.

- **Core** (`bpr/core/tour_leftover_review.hpp`) decides and words everything.
  `leftover_review` is what the review holds: its comment count (unknown when
  the comments could not be read), whether it has a summary, and the first
  lines of up to three comments. `decide_leftover_review` gives the banner:
  a title that is the remedy, why, what each choice does, what stands on
  GitHub, and the offers (Submit is not offered for an empty review, which
  GitHub refuses). `plan_leftover_discard_question` words the question
  Discard asks, with what is lost. `decide_leftover_outcome` says whether the
  publication goes on after an attempt and what the status line reads;
  `leftover_review_working` words the waiting panel.
- **Application.** `review_submission_port::settle_leftover_review` is the one
  effect; `review_submission_application_host::settle_leftover_review` runs it
  as a serialized operation of its own, admitted for the plan whose Publish
  met the review and consuming a publication grant, with one terminal
  (`staged_leftover_result`). The grant is asked again at the write.
- **GitHub adapter.** `review_submission_session::execute_tour` reports the
  pending review with what it holds (`read_leftover`: the review list, then
  the review's own comments, held to their author and review but not to the
  expected head, since they were written at whatever head the author saw).
  `settle_leftover_review` reads again, refuses a review that is no longer
  the one shown (`changed`), and sends one request of the closed staged
  catalog: `submit_comment` with the review's own summary (an empty body is
  compiled for this operation alone; GitHub takes it for a review that holds
  a comment) or `discard_pending`. No journal row is written: the review's
  own state on GitHub is the record, and an answer that was lost is settled
  by listing the reviews again.
- **Composition.** `review_tour_publication_workflow` keeps the leftover
  review, the attempt that last failed and the choice under way; on a
  terminal it asks the core and, when the previewed plan is still the
  tour's, sends that same plan with a new grant (`send_publication`). Stop
  pressed while the review is dealt with holds the tour back even when it
  came too late for the review (`leftover_publication::stopped`): the status
  line says what happened to the review and asks for a new preview.
- **Qt.** The banner shows the core's lines and one button for each offer,
  wrapping in a narrow tab. Discard opens `destructive_question`
  (`tourDiscardPendingConfirmation`, Cancel under the keyboard); a banner
  that changes under an open question closes it. While the host works the
  section is the waiting panel (`tour_publication_phase::clearing`) with
  Stop. A banner that arrives is scrolled into view.

### Fixed by the agent or by hand ([[BPR-2679]])

`bpr/core/tour_fix_up.hpp` owns what the notice adds for the stops a push left
to the author.

**Fix with the agent.** `plan_tour_fix_request` lists the changed and gone
stops that are the author's to move and words the question; the application
host sends it as a turn of the whole tour's chat (`request_tour_fix`), so its
reply, its cost, Stop and a failure are that chat's. A whole-tour answer
(`bpr.tour-revise.v2`) may carry `move_stops`, decoded into
`tour_ask_answer::Moves`. `propose_tour_fix` checks each move against the tour
the agent was shown, the tour now and the pull request's head files, and makes
a `tour_fix_proposal`: a `tour_stop_fix` for each stop it can place, and an
unplaced stop with its reason for each it cannot. The proposal is the window's
transient state, for one head; a further push lets it go. Qt shows it on the
notice's rows (old place, proposed place, the code there, the explanation
before and after, Accept and Discard, and Accept all).
`prepare_tour_fix_accept` is one `restore` for any number of stops; the tab
dispatches it and then tells the window which stops were decided.

A stop takes a proposed place as `Mapped` with `author_selected`, exactly as
Use these lines leaves it, so `needs_tour_destination` holds and a published
stop is published again there. A `tour_source_range` names a comparison, and
the core never makes one up: the range is built on a `tour_fix_ground`, a file
some comparison has as its after side at the current head. `tour_fix_grounds`
reads the ones the tour's own stops hold; `review_tour_host::compared_files`
adds those the window observed (`observe_comparison`), in memory. An
unpublished stop with no ground takes the place as its `Destination`; a
published one is `not_compared` and keeps its choices.

**The trash.** `decide_tour_remove` says whether a press asks (a Shift-click
does not) and `plan_tour_remove_question` words the question; Qt opens it as a
menu at the control pressed, Keep active; under a trash, which ends its row, the menu's right edge is on the trash's. `tour_remove_hint` words the trash's
tooltip, and Qt draws it red while Shift is held with the pointer or the
keyboard on it.

**Picking new lines.** `review_tour_editor::picking_lines` names the stop Pick
new lines is choosing lines for; the window shows `tour_line_pick_band` over
the code while it does, with `plan_tour_line_pick`'s words and the host's
answer to what the selection is as a place in the pull request
(`set_tour_line_pick_source`). Use retargets the stop as the code's menu does
and ends the pick, which saves and accepts the stop; Cancel ends it with the
stop as it was. Either works with the tour's tab not yet back in front.

The complete fixture manual lifecycle and the separately pending operator course
are recorded in the [tour verification ledger](../verification/RFC-BPR-0039-0043.md)
and [website/native course](../verification/RFC-BPR-0039-0043.manual-course.md).


## Optional outline and author completion

The tour's tab offers **Suggest an outline** through the same selected
profile, versioned outline hook and restricted writing process as per-field
assistance. It sends at most eight bounded sources, including the current exact
selected source when available. Returned references resolve only against those
supplied identities. A reference to prose has no invented code destination; its
skeleton remains unresolved until the author selects a real source. Unknown or
duplicate references, extra bodies, Ready flags and tool directives are refused.

The author chooses retained suggestions, then **Insert selected skeleton stops**
adds them as one local structural undo transaction. Every inserted explanation is
empty and Suggested/unvisited. Private reasons and author questions are shown
beside its editor and retained in payload version 7; they never enter published
Markdown. Older payloads remain readable without inventing provenance.

A visible visit shows the selected editor with its exact code or an explicit
source-unavailable explanation. It never acknowledges later generated prose.
**Generate comment** invokes the existing in-place editor only for that visible
stop; native Undo/Redo remains unchanged. **Ready and next** supplies a fresh
observation of that editor and the exact displayed source to the core. Hidden
or background editors, other source ranges, and unavailable source cannot complete
a generated stop. The next stop is merely selected; it triggers no inference.

Initial publication and published updates refuse any retained generated stop
without current author completion. Text, title, mapping or website narrative
changes clear readiness; derived numbering and navigation do not. Duplicating,
splitting or merging a generated stop preserves its completion requirement.
Removing a stop removes that outstanding obligation. Cold import cannot reconstruct
private generated provenance or author visits that were never published.


## Shared local history and resumption

The CLI and desktop use database schema 3 and the same atomic tour-state
record. Its version-two envelope adds the originating presentation to each
reversible transaction and an optional section/stable-stop resume hint. Legacy
draft payloads and version-one journal envelopes remain readable; opening them
does not invent prior history or provenance. The resume hint is private workflow
position, never a mutation target or proof of an author visit.

Each direction retains at most 16 transactions and 8 MiB. Eviction affects only
old undo/redo entries. Current text, unresolved conflict candidates, source and
readiness bindings remain in the current draft; remote publication records stay
in their separately admitted journal. Undo restores exact stored content with a
new revision, and redo needs no AI or network. No-op edits add no transaction.
Both history and current content commit under the existing exact revision CAS,
so a failed or killed commit cannot retain only one half of an edit.


## Owner forwarding

While the desktop owns a profile, `bpr tour` forwards each local draft command to
it instead of opening the store. The CLI acquires the profile lease first; only
when that lease is busy does it try the owner's tour endpoint, which is a
separate rendezvous beside the activation endpoint. Activation frames keep their
fixed meaning and an owner without a tour endpoint answers
`owner_protocol_unsupported`. The CLI never opens a second writer, steals a lease
or starts the desktop.

The endpoint is a per-user local socket bound only while the owner holds the
exact-root lease. Each connection is authenticated as the same OS user and
begins with an owner-advertised 64-byte binding: protocol version, profile, root
digest and a per-owner-instance nonce. The caller sends nothing until the binding
matches what it resolved for that profile and root, and the owner accepts a frame
only if it echoes that binding. Frames declare a length of at most 5 MiB and are
decoded by a closed codec: `load`, `mutate` and `request_status` for one opaque
draft selector, with local editing commands only. Observation, restore, import,
publication and provider operations cannot be encoded. A path, a PID or a JSON
actor string is never authority.

The owner serves one request at a time on its effect lane from its own store, as
one bounded transaction. Every mutation carries a request ID and a payload digest
the receiver computes itself. The outcome is committed in the same compare-and-set
save as the edit, so the same ID with the same digest returns the stored outcome
and the same ID with another payload is refused. A caller that lost an answer
learns of it as `outcome_unknown` and is told to inspect the exact ID
(`status --request-id`) before any retry; nothing is replayed on its behalf.
The journal keeps at most 4096 outcomes per draft and refuses further requests
rather than forget one, and it records only the local outcome, never that GitHub
accepted anything.

On Windows the same framing runs over an owner-private named pipe beside the
activation pipe, in byte mode, rejecting remote clients; the caller checks the
owner's user and the pipe's descriptor before sending ([[BPR-1168]]). Protocol 3
added the `cycle` operation for `bpr cycle`, which protocol 10 removed with
Review Cycles ([[BPR-2308]]). An owner or caller of another
version is told so before a payload is sent.

### A draft the desktop has open

A draft that a desktop window holds, current or retired, is read and written
through that window's host, on the decision lane, so there is one committed
history and never a second copy read from the store beside it. The endpoint is
polled on the effect lane; each request is routed to the window session that holds
the draft's opaque selector. The desktop lists its own draft in the profile's
target catalog when it composes the pull request, so the CLI and the owner name
the same draft by the same selector.

Ordinary typing is committed to the host on every change, so there is no pending
buffer to flush. Uncommitted input-method text is the exception: while any field of
the shown draft holds preedit text the owner answers `editor_busy` and changes
nothing, and the CLI reports that nothing was changed. A forwarded mutation is
answered only after the host has saved it durably; if the save has not landed
within five seconds the caller is told `outcome_unknown` and inspects the request
ID, exactly as for a lost answer. A draft nobody has touched is never persisted
and counts as saved.

Another presentation's edit reaches an open editor as a projection. The author's
caret, selection and scroll carry across the change, focus is not taken or given
up, the selected stop stays selected unless the edit removed it, and no selection
change is announced. A stale command, whether from the CLI or an old AI reply,
is refused as a conflict; both texts remain. Structure follows stable stop IDs, and
undo from any presentation restores the same order and IDs through the one shared
history.

Pinned source is read where the pull request is open (BPR-1227). `add`,
`show --source` and `walk` send the owner a `source` request (owner protocol v6)
naming the draft and one pinned commit, path, side and line range; nothing else
rides along, and it carries no request ID because a read records nothing. The
window whose current tour is that draft reads the range through its own epoch host
and Git cache on its diff lane, with the same bounds as a standalone read: at most
200 lines and 256 KiB, exact UTF-8, no working-tree text. The CLI then builds the
stop exactly as it does standalone and forwards it as an ordinary mutation, so only
the stop is recorded. The CLI process reads no provider and opens no profile store.
A draft no window shows is refused as `interaction_required`; open the pull request
in the desktop and retry. A closing window stops its reads and waits for them.

`open`, refresh, publish and recover still answer `interaction_required` while a
desktop owns the profile: they observe the provider for a pull request the owner may
not have composed, or need publication authority at the invoking terminal. Assist
takes no source evidence from a running desktop either; ask without `--sources`.

## Assistance tickets

The active agent of RFC-BPR-0046 asks for writing help through two short-lived
requests rather than a nested model. An assist ticket is a bounded record in the
draft's shared journal, committed under the same compare-and-set as the draft. It
fixes the hook, the field, the exact byte interval, the draft revision, the field's
digest, the hook revision and a snapshot of the sources, and it expires after
thirty minutes. The draft holds one live ticket; a new one supersedes the old.
Answering names the ticket and supplies only a result. The result is decoded by the
parent RFC-BPR-0043 contract, the ticket is spent, and only a result whose revision,
field bytes and hook revision still match is spliced in through the shared text
transaction as one undoable edit. Outline answers become body-free proposals kept
in the same journal, and a chosen subset is inserted as Suggested stops through the
existing structural command. Read paths issue nothing, and nothing here reads a
provider or starts a process.

## Retained native tour conversations (RFC-BPR-0096)

The native catalog separates the whole tour, Problem, Solution and stable stop
IDs per agent, under the accepted profile/account/host/repository/PR authority.
Draft Tour shares the whole-tour session. Reordering changes no chat identity.
A removed stop retains readable history and cannot send while absent. Scoped
New session and history selection perform storage effects only; workspaces and
inference begin on an explicit send. Admission failure retains the previous
selection. Read-only detached-history inspection changes no active association.

Tour payload version 9 adds the active chat generation and its high water. Older
payloads read both as zero. Reset advances that namespace with the ordinary saved
draft, while Undo restores the active generation and preserves the high water,
so another reset cannot inherit an abandoned reset draft's native sessions.
Conversation selection leaves accepted source/prose, focus, notes and drafts
intact. Pending proposals retain their originating run and captured-tour checks;
selecting another history entry neither accepts nor replays them. Late terminal
text is stored against its original durable generation before presentation fences.

The host retains bounded per-generation question/reply history separately from
opaque backend handles and the invocation metadata catalog. Live projections
contain no native handle or workspace path. Claude stream-json and Codex App
Server retain their supervised connection; Codex JSONL resumes by exact ID.
Read-only permissions are reapplied to new and resumed tour connections and each
App Server turn. Installed-runtime and all-platform permission qualification
remains separate from composed fixture evidence in the
[RFC-0096 ledger](../verification/RFC-BPR-0096.md).
