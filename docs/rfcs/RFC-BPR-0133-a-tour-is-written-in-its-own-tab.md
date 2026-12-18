---
id: "RFC-BPR-0133"
title: "A tour is written in its own tab, in Author, with its chats in the drawer; following a tour stays in the drawer"
status: "Auto-Verified"
metadata: {"origin":"owner request 2026-12-01 (verbatim below)","inspected_revision":"fc88a7aa3","inspected_lane":"worktree-agent-abc4b2a2f005bc9c2, main at fc88a7aa3","design":"design/ inside the attended review's state directory: the draft, renders of the window before this RFC and the candidate mockups","attended_review":{"session":"017a037d3aeb753a0c549dc1aecc3ea0","state":"~/.mask/attended-review-sessions/bpr-tour-authoring-tab-20261201","status":"handed back 2026-12-01; seven verdicts recorded","design_copy":"design/ inside the state directory: the draft, the renders and the mockups"},"accepted":"owner, 2026-12-01 (question 1: Accept); the status field says In Progress because the documentation gate has no Accepted status","mandate":"owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0: 1 Accept; 2 A, opened when asked; 3 A, the drawer only; 4 Accept; 5 Accept; 6 B, the tab at the new stop, with the note \"And option should only exist for authors.\"; 7 A, kept on disk, shown nowhere","cards":["BPR-2445","BPR-2446","BPR-2447","BPR-2448","BPR-2449","BPR-2450","BPR-2451","BPR-2452","BPR-2453"],"reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json"}
depends_on: ["RFC-BPR-0085", "RFC-BPR-0100", "RFC-BPR-0106", "RFC-BPR-0112", "RFC-BPR-0128", "RFC-BPR-0130"]
---

# A tour is written in its own tab, in Author, with its chats in the drawer; following a tour stays in the drawer

Every observation below was read at `fc88a7aa3`, before this RFC changed
anything; line numbers are that revision's, to within a few lines, and
"today" in the first section means that revision. The owner answered the
draft's seven questions in the attended review named in the front matter,
handed back 2026-12-01; [Owner decisions](#owner-decisions) records each
answer, and the text below is written as decided.

The owner, 2026-12-01:

> I'm thinking about changing tour authoring from a drawer tab to a main pane
> tab. Maybe taking the tour is still a drawer. I'm not sure how we would
> open/author it. But if it's a tab in the main area like a report its side
> chats could use the drawer. I also think options like drafting a tour and
> tour side chats should only appear for authors and should take you into
> author mode.

## Problem and grounded current behavior

One widget, `qt::review_tour_editor`, is both the place a tour is written and
the place it is followed, and it lives in the right drawer. Writing has
outgrown that place three times: it gained a second column for its chats, a
page of its own behind Expand, and a rule that widens the drawer to hold both.
Nothing about it asks who wrote the pull request.

### Today's tour surfaces

| # | Surface | Where it is | What it holds | Who gets it |
|---|---|---|---|---|
| 1 | **Tour tab** (the route) | Right drawer: Review's Comments, Tour, Agent; Author's Workflow, Tour, Agent | Writing and following together: Draft Tour and Stop drafting, Add stop, the proposal's parts with Add to tour, Accept and Apply all, Reset tour, the stops as rings on the amber line, the open stop read or edited in place, Accept, the head's state and Publish…, the Load selected GitHub tour notice, Conversation (n) | Anyone in Review with a connected account |
| 2 | **Tour chat column** | A second column inside the Tour tab; the drawer widens to 740 px for it | A chat for the whole tour and one for each stop (`qt::tour_side_chat`), in RFC-BPR-0130's header, transcript and composer | Same as 1 |
| 3 | **Tour page** (Expand) | The main pane, both drawers hidden; Back to the code or Esc returns | The same controls moved: the outline, the open stop (with a place for its lines), what GitHub will show and the publication controls; the chat beside it | Same as 1 |
| 4 | **Overview's Tour tab** | Overview's drawer | Presents and routes only: Prepare review tour, Continue in Review, or Start tour | The author always; anyone once a tour exists; hidden for a non-author with no tour |
| 5 | **Conversation window** | A window of its own | Every run of the tour's agent session, copyable | Same as 1 |
| 6 | **`bpr tour`** and the `pr-tour` skill | Terminal | The same private draft, shared with the desktop (RFC-BPR-0045) | Whoever runs it |

Source: the tray's tabs and `open_review_tour` in
[workbench_window_comments_and_threads.cpp](../../src/adapters/qt/src/workbench_window_comments_and_threads.cpp)
(`open_review_tour` near line 1022, `wire_tour_page` near 1070,
`show_tour_chat` near 1290); Author's tabs in
[workbench_window_author_mode.cpp](../../src/adapters/qt/src/workbench_window_author_mode.cpp)
(lines 41 to 47, 186 to 200); Overview's decision in
[overview_tour.hpp](../../src/core/include/bpr/core/overview_tour.hpp);
the prose in [review-tours.md](../architecture/review-tours.md) and the
[workbench specification](../ux/workbench-specification.md) ("The Overview's
Status drawer", "No drawer pans sideways").

### How a tour is reached today

- **Pull Request menu:** Prepare review tour (⌥T) and Add tour stop (⌥⇧T).
  Both are enabled whenever the window has a tour draft to show
  ([window_tours.cpp](../../src/app/src/github_application/window_tours.cpp)
  lines 468 and 518), which is every opened pull request.
- **The code's context menu:** Add tour stop, on selected lines.
- **Review's Tour tab** itself, always in the tray.
- **Overview's Tour tab:** its one button.
- **A conversation card:** Open in tour, while a published tour exists
  ([[BPR-1806]]).
- **A link** to a published tour in rendered Markdown
  (`follow_in_app_link`).
- **Following:** Load selected GitHub tour in the Tour tab, or Overview's
  Start tour, imports a published tour as a read-only draft
  (`review_tour::ReadOnly`) into the same Tour tab; arriving at a stop opens
  its code in Review (RFC-BPR-0106).

### Who sees what today

- **Nobody is asked whether they are the author.** The composed drawer course
  opens `bpr-fixtures/nested-folders#21`, whose window offers no Author, and
  its Tour tab offers Draft Tour, Add stop, Accept and Publish…
  (`current/01-not-my-pull-request-tour-tab-offers-draft-tour.png` in the
  attended review's design copy).
  The only authorship rule in the tour's code is Overview's
  (`decide_overview_tour`, `aAuthor`).
- **Author already exists and already knows.** Author is the fifth mode
  (Command-5; the fourth, on Command-4, since RFC-BPR-0146), offered when `core::author_case_of` answers: a local draft, or
  an open pull request the signed-in login opened
  ([author_mode.hpp](../../src/core/include/bpr/core/author_mode.hpp)). Its
  drawer is Workflow, Tour, Agent; its Tour tab is the tray's Tour page, the
  same widget.
- **A reader's tour is the writer's widget with its fields locked.** There is
  no separate following surface.

### What the pull request's other document already does

RFC-BPR-0128 made an agent's report a tab in the strip the files' tabs are in
(`document_tab::Report`,
[document_tabs.hpp](../../src/core/include/bpr/core/document_tabs.hpp)).
[[BPR-2434]] made the Comments drawer hold no file's comments while a report
is in front (`core::decide_comments_drawer_content`). [[BPR-2443]], in
flight when this was drafted and landed since ("Beside a report in front,
the Comments drawer holds the report's side chats", owner 2026-11-30: "when
a report is open maybe the drawer should just contain the side chat
sessions"), makes the drawer the home of the report's chats: none yet, a row for each chat, or one chat, with the report
keeping its full width. This RFC reuses that pattern and does not restate it.

### What goes wrong

- **Three places for one job.** The route, the chat column and the tour page
  hold the same controls in three layouts, and each layout is held to the
  drawer's fit rules separately. The composed drawer course spends 23 of its
  40 states on the Tour tab and its chat column
  ([composed_drawer_fit_public_path.cpp](../../tests/end_to_end/composed_drawer_fit_public_path.cpp),
  the `reached` list).
- **The drawer changes width by itself.** Opening a chat takes the drawer to
  740 px and closing it gives the width back; the code beside it moves each
  time.
- **A tour's chats and a report's chats will sit in different places** once
  the report's move to the drawer lands: one in a column inside a drawer tab,
  the other in the drawer itself.
- **Draft Tour is offered on other people's pull requests.** A reviewer who
  opens the Tour tab to follow a tour is offered the writer's tools first.

## Proposed behavior and boundaries

### Decision

A tour has two faces and each gets one place.

- **Writing a tour** is a document in the main pane: a tab titled
  **Tour of #22** (the pull request's number) in the strip the files' and
  reports' tabs are in. It is
  offered only to the pull request's author, and reaching it puts the window
  in Author.
- **Its chats** (the whole tour's and each stop's) are in the right drawer
  beside that tab, in the same component and pages the report's chats use.
- **Following a tour** stays in the drawer's Tour tab, for anyone, beside the
  code, with nothing of the writer's in it.

The tour page behind Expand, the chat column inside the Tour tab and the
740 px widening go away: the tab is the page, and the drawer is the chats'.

### The tour's tab

- **Title and mark.** "Tour of #" and the pull request's number, with the
  drawer's route glyph where a report's tab has its page glyph. A local
  draft that has no number yet says "Tour of this draft".
- **One per pull request.** Opening it again brings the open one in front,
  as a report's tab does.
- **The document**, top to bottom, drawn in the report's own language (a
  title, one line under it, cards on the base ground):
  1. The title and one line of state: private draft or published, how many
     stops, how many to accept.
  2. The head card: **Draft Tour** (Stop drafting while it runs), the whole
     tour's chat toggle with its count, the focus chip, Reset tour, and at
     its right end the head's publication state and **Publish…**
     (RFC-BPR-0099's head, unchanged in what it says and does).
  3. The stops in order on the amber line. Each is a card: its ring, title,
     place (`path:first-last`, pressed to show it in the code), explanation,
     **its code** (the stop's lines under the amber bracket) and its row:
     pencil, trash, the stop's chat toggle with its count, Accept. A proposed
     stop waits in its place on the line under a grey ring, with its row as
     it is today. Editing a stop opens its fields in the card. The tour page
     has a place for a stop's lines today (`tour_excerpt`) that the composed
     window left empty for both fixture stops
     (`current/05-expand-tour-page.png`); in the tab a stop whose lines are
     known always shows them.
  4. Add stop, at the line's end.
- **Code and explanation stay together** (RFC-BPR-0039: "Keep the code and
  explanation visible together"): each stop shows its own lines in the tab.
  The whole file is one press away (the stop's place opens the file's tab at
  those lines) and one press back, as a report's code reference works.
- **The review bar** draws the file's controls in place and off while the
  tour's tab is in front, as it does for a report (RFC-BPR-0128, Q9).
- **Both drawers stay.** The tab never hides them.

### How the tab is opened

Decided (question 2: A, opened when asked). The draft's other candidate, a
tab always there in Author, was not chosen.

Entry points. Each brings the tab in front, and whatever brings the tab in
front puts the window in Author:

| Entry point | Where | Shown |
|---|---|---|
| **Prepare review tour** (⌥T) | Pull Request menu | To the author |
| **Review tour** row | Author's Workflow checklist, under Prepare: "Not started", "Draft, 2 stops, 1 to accept" or "Published", with Prepare or Open tour | To the author |
| **Prepare review tour** / **Open tour** | Overview's Tour tab (its Continue in Review is renamed) | To the author |
| **Edit tour** | The drawer's Tour tab, while the author follows their own tour | To the author |
| **Add tour stop** (⌥⇧T) | The code's context menu and the Pull Request menu | To the author only (question 6's note) |

- **Opened when asked.** The tab appears when an entry point asks for it and
  closes like any tab. The draft is saved, as before, whether its tab is open
  or not. With no tour yet the tab holds the empty tour: Draft Tour and Add
  stop.
- **Reopening.** The draft's candidate A also said a window reopened on the
  pull request brings the tab back if it was open when the window was left.
  The window's remembered tabs are files' (`window_review_tabs`; a report's
  tab is not remembered either, RFC-BPR-0128 Q10), so the tour's tab comes
  back through any entry point and its draft is where it was. Remembering
  the tab itself needs a field in the restoration store and is not built by
  this RFC's cards; [[BPR-2452]] records it as not delivered.
- **Not chosen:** a tab always there in Author, at the head of the strip with
  no close button.

The cost of opening when asked is that an author must know one of the entry
points; the Workflow row is there so that Author always shows one.

### Author only, and Author is where it happens

Decided (question 4: Accept).

- **Who is the author:** whoever the window offers Author to
  (`core::author_case_of`): a local draft's owner, or the signed-in login
  that opened an open pull request. No second rule is written.
- **For the author:** Prepare review tour, Add tour stop, Draft Tour, every
  tour chat, Publish… and the tour's tab exist. Whatever brings the tour's
  tab in front, from Overview, Review, Discuss or Threads, puts the window in
  Author. Nothing else changes mode: ~~the author who chooses Review with the
  tab in front keeps the tab and its chats.~~ The tab is Author's alone; see
  the [owner correction of 2026-12-16](#owner-correction-2026-12-16-the-tours-tab-is-authors-alone).
- **For anyone else:** none of those exist. The Pull Request menu has no
  Prepare review tour or Add tour stop, the code's context menu has no Add
  tour stop, and no surface offers Draft Tour or a tour chat. What remains is
  following a published tour.
- **A consequence:** a closed or merged pull request offers no Author, so its
  tour can be followed and not edited. Today the tour's entry points do not
  ask whether the pull request is open (read from their enabling condition;
  not exercised here on a closed pull request).
- **`bpr tour` and the `pr-tour` skill are not changed** by this RFC. They
  write the same private draft; whether they refuse a pull request the
  account did not open is not decided here.

### The tour's chats are in the drawer

Decided (question 5: Accept). The mechanism is the report's
([[BPR-2443]]); this RFC names only what differs.

- **Which drawer tab.** The drawer's **Tour** tab. Beside the tour's tab it
  holds the tour's chats; beside a file's or a report's tab it holds the tour
  to follow. Author's drawer (Workflow, Tour, Agent) has no Comments tab. In
  Review, beside the tour's tab, the Comments tab holds no file's comments
  and says so, as [[BPR-2434]] has it say beside a report.
- **Three pages**, as beside a report: none yet ("Chats about this tour" over
  how to start one); a row for each part that has a chat, in the tour's order
  with the whole tour first; one chat, whose Close returns to the list. A row
  says the part (the stop's number and title, or "The whole tour"), its place
  and how many questions, what is new in the agent's accent, and the last
  thing said.
- **Opening one.** A part's chat toggle in the tab opens the drawer if it is
  closed, turns it to Tour and shows that part's chat with the keyboard in
  its composer. The toggle on the open part closes the chat to the list.
  While a chat is open, going to another stop in the tab brings that stop's
  chat, as today.
- **The part under discussion** keeps the agent's wash and rule on its card
  in the tab.
- **The drawer keeps its width.** No chat changes it.
- **Unchanged:** RFC-BPR-0130's header, History, composer, transcript and
  notices; RFC-BPR-0100's turn that changes the tour and its revision card;
  RFC-BPR-0096's sessions and their scope; which thread a chat is.

### Following a tour stays in the drawer

Decided (question 3: A, the drawer only).

- **The drawer's Tour tab is the follower.** It shows the stops in order as
  rings on the line, the current stop's explanation, Previous and the next
  stop, and Load selected GitHub tour when GitHub offers one. Arriving at a
  stop opens its code beside it (RFC-BPR-0106, unchanged). It has no Draft
  Tour, no Add stop, no pencil, no trash, no proposal, no chat and no
  Publish….
- **The author follows their own tour there too**, published or not: it is
  how the tour reads beside the code. Accept stays the author's (RFC-BPR-0106)
  and is offered there, since it is judged against the code. **Edit tour**
  opens the tab at the current stop.
- **When the tab shows.** As Overview already decides
  (`decide_overview_tour`): a tour to follow shows it; the author with no
  tour sees one sentence and Prepare review tour; anyone else with no tour
  has no Tour tab in Review either.
- **The drawer only.** There is no main-pane tab for following. The author
  sees what GitHub will show in Publish…'s preview, as before.
- **Not chosen:** a read-only document tab for following as well.

### Adding a stop from the code

Decided (question 6: B, go to the tab at the new stop; the owner's note:
"And option should only exist for authors."). Before this RFC Add tour stop
opened the new stop's fields in the drawer beside the code it was taken
from. With the fields in a tab, the code and the new stop's fields are no
longer side by side at that moment.

- **Go to the tab.** The stop is added at the end of the tour, not accepted.
  The tab comes in front, in Author, with the new stop's fields open over
  its lines. The file's tab keeps its place and is one press back.
- **Authors only.** Add tour stop exists in the Pull Request menu and the
  code's context menu only for the pull request's author; for anyone else
  neither holds it.
- **Not chosen:** staying in the code with a status-bar line and Open tour.

**Use selected lines** moves to where the lines are: the code's context menu
offers "Use these lines for stop 3" while that stop is being edited in the
tab, and the stop's card says which lines it has.

Owner amendment (2026-12-18, [[BPR-2679]]). **Pick new lines**, which a moved
pull request offers on a stop, is a mode the window says it is in. The owner,
of landing on the code with the one sentence that said what to do left on the
tab behind it: "no guidance on what to do". While a stop's new lines are
picked, a band stands between the document tabs and the code: the stop, where
it was, what to do, what is selected, **Use these lines for stop N** and
**Cancel**. Use returns to the tour's tab with the stop on its new lines,
saved and accepted; Cancel returns with the stop as it was. The context
menu's entry is unchanged and does the same as the band's Use.

### What happens to what exists

- **Drafts** are not migrated: the store, its records and their owner
  binding are unchanged (`state/v1/review-tours.sqlite3`). A saved draft
  opens in the tab as it was.
- **Chats and sessions** are unchanged: the same threads, under the same
  native scopes, shown in the drawer.
- **A non-author's private draft** (question 7: A) is kept on disk untouched
  and shown nowhere; nothing is deleted. A tour imported to follow (a
  read-only draft bound to a published tour) is not such a draft and is
  followed as before.
- **The window's layout record** no longer holds a chat-column split. A saved
  drawer width above the drawer's ordinary limit is clamped to it.
- **Removed:** Expand and the tour page with Back to the code; the Tour tab's
  chat column, its splitter and the 740 px rule; the writer's controls in the
  drawer's Tour tab; Overview's "Continue in Review" wording.
- **The composed drawer course** loses the Tour tab's writing states and its
  chat column's states and gains the follower's states, the three pages of
  the tour's chats in the drawer, and a composed course of the tab at the
  window's narrowest centre. No state is dropped without its replacement in
  the same change.

### Stages

Each stage leaves a window that works; the drawer's writing controls go only
after the tab holds them.

1. **The tab exists.** The tab kind, its title and mark, and the document
   drawn from the editor's existing parts. Expand opens the tab; the tour
   page and Back to the code are removed. Both drawers stay.
2. **The chats move.** The tour's chats are the drawer's Tour tab beside the
   tour's tab (three pages); the chat column, its splitter and the widening
   are removed.
3. **The drawer follows.** The drawer's Tour tab becomes the follower; the
   writer's controls leave it; Edit tour; the tab's visibility rule.
4. **Author only.** The entry points are the author's and enter Author; the
   Workflow row; Overview's wording; a non-author's draft kept on disk and
   shown nowhere (question 7: A).
5. **From the code.** Add tour stop goes to the tab at the new stop, for the
   author only (question 6: B); Use these lines.
6. **Courses, documents and the owner's look.** The composed courses and fit
   sweeps for the new states; the documents; one frozen build on a fixture
   that holds an authored pull request with a tour and chats.

### Proposed amendments to adopted RFCs

Each is recorded on its RFC as an owner amendment (2026-12-01), this RFC
being adopted;
each keeps every obligation not named, and no acceptance criterion of a
closed RFC is rewritten.

| RFC | What changes |
|---|---|
| RFC-BPR-0039 | Prepare review tour opens the tour's tab in Author, not the Tour page beside the tray. Code and explanation stay together through each stop's excerpt. |
| RFC-BPR-0085 (D4) | The drawer's Tour tab is the follower's route. The writer's route and the expanded tour page become the tour's tab. |
| RFC-BPR-0100, RFC-BPR-0130 | The tour's chat is hosted by the drawer, not by a column of the Tour tab. Component, header and conversation contract unchanged. |
| RFC-BPR-0106 | Arriving at a stop shows its code for the follower, as written. In the tab a stop shows its own lines, and its place opens the file. Accept is unchanged. |
| RFC-BPR-0112 (Author) | Author's Workflow gains the Review tour row. Author's Tour drawer tab holds the tour's chats beside the tour's tab. |
| RFC-BPR-0128 | The tab model gains a tour kind beside a file and a report. "The Tour tab and the tour's chat keep their places while a report is open" becomes: the drawer's Tour tab follows. |
| [[BPR-1781]] | Overview's Tour tab: Continue in Review becomes Open tour and enters Author. Start tour is unchanged. |

### Boundaries

- The tour's model, limits, store, publication, reconciliation, repair and
  import are unchanged. No stop, proposal or acceptance rule changes.
- No agent may read or do anything it could not before. Draft Tour, Enhance
  and the chats keep their tools, sessions and costs.
- The report's chats and the Comments drawer beside a report are
  [[BPR-2443]]'s; this RFC builds on what it landed and changes none of it.
- The follower gains nothing it does not have today except Edit tour.
- No drawer pans sideways, and no new surface is exempt from it.

### Architectural allocation

- **Core:** the tab model's tour kind; whether tour writing is offered and
  where an entry point leads (from `author_case_of`); what the drawer's Tour
  tab holds (chats, the follower, the invitation, nothing) and which chats
  page; the tour's chats in brief, in order; the Workflow row's state.
- **Host:** every held tour chat published in brief, and a settled chat
  published whether or not it is open, as the report's are.
- **Qt:** the tab's document from the editor's parts; the follower; the
  chats' pages in the drawer; the entry points' actions and their absence;
  focus, accessibility and fit.

## Owner decisions

The draft asked seven questions one at a time in attended review session
`017a037d3aeb753a0c549dc1aecc3ea0` (state
`~/.mask/attended-review-sessions/bpr-tour-authoring-tab-20261201`), handed
back 2026-12-01. Each answer is the owner's; where it differs from the
draft's recommendation the table says so.

| # | Question | Candidates | Draft's recommendation | Owner's answer | Scope |
|---|---|---|---|---|---|
| 1 | Is this the direction: a tour written in a main-pane tab, followed in the drawer? | Accept or Reject | Accept | **Accept** | Everything |
| 2 | How does the tour's tab open? | A opened when asked; B always there in Author | A | **A, opened when asked** | Stage 1's entry points, stage 4 |
| 3 | Does following a tour get a main-pane tab too? | A the drawer only; B a read-only tab as well | A | **A, the drawer only** | Stage 3 |
| 4 | Are Draft Tour, Prepare review tour, Add tour stop and the tour's chats the author's alone, entering Author? | Accept or Reject | Accept | **Accept** | Stage 4 |
| 5 | Do the tour's chats sit in the drawer's Tour tab beside the tour's tab, as a report's sit in the drawer? | Accept or Reject | Accept | **Accept** | Stage 2 |
| 6 | Where does Add tour stop from the code leave the author? | A in the code; B in the tab at the new stop | A | **B, the tab at the new stop** (differs from the recommendation). The owner's note: "And option should only exist for authors." | Stage 5 |
| 7 | What becomes of a private tour draft on a pull request the account did not open? | A kept on disk, shown nowhere; B shown read-only in the drawer with Discard; C those drafts stay editable | A | **A, kept on disk, shown nowhere** | Stage 4 |

## Acceptance criteria

- **AC01:** On an authored pull request, each entry point of the table puts
  the window in Author with one "Tour of #N" tab in front, both drawers
  shown, and a second use brings the same tab in front.
- **AC02:** In the tab, every stop shows its title, place, explanation and
  its own lines; Draft Tour, a proposal's parts, a stop's edit, Accept, Reset
  tour and Publish… each do what they do today, observed on the fixture
  agent.
- **AC03:** A part's chat toggle opens that part's chat in the drawer's Tour
  tab with the drawer's width unchanged; closed, the chat is a row of the
  list that opens it again with its turns; an answer not seen is marked new.
- **AC04:** Beside a file's tab the drawer's Tour tab shows the tour to
  follow with none of the writer's controls, arriving at a stop shows its
  code, and Edit tour (the author only) opens the tab at that stop.
- **AC05:** On a pull request the account did not open, no menu, context
  menu, drawer or Overview offers Prepare review tour, Add tour stop, Draft
  Tour, a tour chat or Publish…, and a published tour can still be followed.
- **AC06:** No Expand, tour page, Back to the code or chat column remains,
  and no gesture changes the drawer's width.
- **AC07:** A draft and its chats saved before this change open in the tab
  and the drawer with their stops, acceptance, proposals and turns as they
  were.
- **AC08:** Add tour stop from selected lines brings the tour's tab in
  front, in Author, with the new stop's fields open (question 6: B), and is
  offered to the author only; Use these lines for a stop being edited sets
  that stop's lines from the code's selection.
- **AC09:** Every state of the tab, the follower and the chats' pages fits:
  the composed courses and the fit sweeps hold them at the drawer's widths
  and the window's narrowest, in the application's own window.
- **AC10:** The owner accepts the tab, the chats beside it and the follower
  on a frozen build whose fixture holds an authored pull request with a tour.

## As built

Recorded 2026-12-01 by the implementing lane, where the build differs from or
adds to the text above. Each is for the owner's look ([[BPR-2453]]) to keep
or change.

- **Reopening a window does not bring the tab back** (see How the tab is
  opened). Any entry point does.
- **A local draft's tour's tab closes for its code.** A local draft's files
  are not tabs, so the tour's tab is its one tab: choosing a file, or a
  stop's place, closes the tab and the drawer follows the tour beside the
  code; Edit tour, Add tour stop or a chat opens it again.
- **Expand on a tour chat widens the drawer** ([[BPR-2455]], landed on main
  while this was built). Opening or closing a chat changes no width, as
  AC06 asks; Expand and Restore are the owner's separate request for every
  chat with an agent and put the drawer back exactly.
- **Reading is Review's.** The tab puts the window in Author, where a file
  shown is not marked seen. A reviewer's file is marked seen in Review.
- **A stop's place waits for a refresh.** Pressed in the tab while a refresh
  is still settling on a new head, it opens the file once the window has
  settled, at the window's comparison.
- **The tab's stops are reordered from their menu and keys.** Dragging a
  stop's card, which covers its row, is not verified in the tab.
- **Text zoom** scales the tour's chats (the drawer's) and the tab's own
  document: its title, stops, explanations, fields and proposed parts, with
  its code from Code size ([[BPR-2459]], after the owner's look of
  2026-12-01: "No author tour document isn't affected"). Its native push
  buttons keep the interface's size, and the drawer's follower keeps the
  drawer's.

### Owner amendment (2026-12-01): the drawer's tabs follow the document tab

The owner looked at the frozen build (attended review
`42a5915968b032e1ca9099e6d224c144`) and asked for one change to how the
drawer stands beside a document, built by [[BPR-2458]]:

- Of the tour's chats in the drawer (accepted, with a note): "the right
  drawer tabs should be context sensitive to the document tab open, meaning
  there should be only tour when the tour document is active."
- Of the report's chats in the drawer ([[BPR-2443]]'s look, rejected): "I
  think the drawer's tabs need to get swapped out depending on which document
  tab is active."
- Of the follower (rejected as shown): "Can't tell I'm the author in this
  fixture." The follower is to be judged on a pull request the viewer did not
  open, which carries a tour its author published.

What changes in this RFC's text:

- **The tour's chats are in the drawer** ("Which drawer tab"). Beside the
  tour's tab the drawer has **Tour alone**: no Comments, Workflow or Agent
  tab stands beside the tour's document, in Review or in Author. The sentence
  that the Comments tab beside the tour's tab holds no file's comments and
  says so no longer applies: there is no Comments tab there.
- **Beside a report's tab** the drawer has the report's chats alone, in a tab
  named Chats; it no longer holds the tour to follow there. Following a tour
  from beside a report brings a file's tab in front.
- **Beside a file's tab** nothing changes: the mode's own tabs, with the
  follower in Tour.
- **Each context keeps its own state**: the code's tab in front, the report's
  chat or list, the tour part whose chat was open, anything half typed and
  each page's scroll come back as they were left. The drawer's width does not
  change with its tabs (AC06 holds).
- **A tab the document's drawer does not hold** is the code's: only a
  person's gesture for it (Open Agent, following a tour) leaves the document,
  by bringing the nearest file's tab in front.

The core decides the tabs (`core::decide_drawer_tabs`,
`core::route_drawer_tab`); the
[workbench specification](../ux/workbench-specification.md) ("The drawer's
tabs follow the document tab in front") holds the rule. AC03, AC04 and AC06
are unchanged in what they ask; AC10's look is taken again on this.

### Owner correction (2026-12-16): the tour's tab is Author's alone

The owner rejected candidate `tour-tab-close` in attended session
`9f8c59baa19939056007b3a5d8230194`, 2026-12-16:

> The tour tab closes but tour tab stays open in review and discuss when it
> should be author only.

This reverses the decision under "Author only, and Author is where it
happens" that the author who chooses Review with the tab in front keeps the
tab and its chats. Built by [[BPR-2644]]:

- **The tour's tab is Author's**, as Feedback's report is ([[BPR-2639]]):
  choosing Overview, Review or Discuss takes it out of the strip and its
  document off the page. Returning to Author brings it back if it was open
  when Author was left, in front or behind as it was left, right after the
  code tab it stood after. A tour's tab the author closed stays closed.
- **Opening the tour from anywhere enters Author**, unchanged: Prepare review
  tour, Edit tour, Open tour, Add tour stop and a tour chat.
- **The follower is not changed.** Following a tour, the author's or a
  published one, is the drawer's Tour tab beside the code in Review ("Following
  a tour stays in the drawer"); it was never the tour's document tab.
- **The cross stays**: the tab's close control at rest ([[BPR-2639]]), Close
  tour and Close review tour.

The core decides (`core::decide_author_tab`, which Feedback's report now
shares); the window performs it through the tab host whenever the mode is
applied or the tabs are published. The tab's chats in the drawer leave with
it: beside the code in Review the drawer's Tour tab is the follower.

### Owner correction (2026-12-16): Author's drawer has no Tour tab

The owner, after accepting `tour-tab-author-only` and the six other
candidates of attended session `29993bc4f280f1f875d47937854b3b35`,
2026-12-16:

> I'm not sure that the tour drawer tab or feedback drawer tab justify their
> existence anymore. Both could just be opened from a button in workflow I
> think.

And, asked where: "in author that is, in review tour tab is still fine."

This corrects "Author's drawer (Workflow, Tour, Agent)" under "The tour's
chats are in the drawer" and the owner amendment of 2026-12-01 where it
gives Author's own tabs. Built by [[BPR-2653]]:

- **Author's drawer beside the code is Workflow and Agent.** It has no Tour
  tab, whatever the tour is: no invitation, no follower.
- **The Workflow's Review tour row is the way in**, as "How the tab is
  opened" already gave it: "Not started", "Draft, 2 stops, 1 to accept" or
  "Published", with **Prepare tour** (was Prepare) or **Open tour**. That
  line is the tour's state the drawer's tab showed in Author; the stops,
  their readiness and Accept are in the tour's tab itself. The Pull Request
  menu's Prepare review tour, Overview's Tour tab and Add tour stop are
  unchanged.
- **The tour's chats are unchanged.** Beside the tour's tab the drawer has
  its one tab, Tour, holding the tour's chats (the owner amendment of
  2026-12-01). That is the tour's document's drawer, not a tab of Author's
  own row.
- **Review keeps its Tour tab**, for the reader who follows a published tour
  and for the author who reads their own beside the code, with Accept and
  **Edit tour** as before.
- **A tour is followed in Review.** Start tour, a tour's link, Open in tour
  and Import, asked for in Author, put the window in Review, where the
  follower is; before this they stayed in Author on its Tour tab.
- **A stop's place pressed in the tour's tab keeps Author.** It still opens
  that file's tab beside the tour's ("Code and explanation stay together"),
  and the drawer beside it is Author's Workflow and Agent: no follower
  stands there, where one did. The tour's tab is one press back in the
  strip, and each stop's card in it has Accept. Stepping through the stops
  beside the code, with Accept and **Edit tour**, is Review's Tour tab.

The core decides (`core::decide_drawer_tabs`, `core::route_drawer_tab`,
`core::tour_follow_mode`). AC04 ("Beside a file's tab the drawer's Tour tab
shows the tour to follow") now holds in Review; AC03 and AC06 are unchanged.
The entry-point table's **Edit tour** row is Review's: the author follows
their own tour there.

## Cards

Allocated 2026-12-01 (`docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json`).
Every card's `rfcs` is this RFC. Platforms: mac, win, linux.

| Card | Title | Stage | Depends on | Covers |
|---|---|---|---|---|
| BPR-2445 | The tab model has a tour kind, and core decides who may write a tour and where an entry point leads | 1, 4 | none | AC01, AC05 (decisions) |
| BPR-2446 | The tour's tab: "Tour of #N" in the strip, its document drawn from the editor's parts, both drawers kept; Expand opens it and the tour page is removed | 1 | BPR-2445 | AC01, AC02, AC06 (page) |
| BPR-2447 | The tour's chats are the drawer's Tour tab beside the tour's tab: none yet, the list, one chat; the chat column and the widening are removed | 2 | BPR-2446, BPR-2443 | AC03, AC06 (column) |
| BPR-2448 | The drawer's Tour tab follows: no writer's controls, Edit tour for the author, shown only where there is a tour or an author | 3 | BPR-2447 | AC04 |
| BPR-2449 | Tour writing is the author's and enters Author: the menu, the context menu, Overview's Open tour and the Workflow row | 4 | BPR-2445, BPR-2448 | AC01, AC05 |
| BPR-2450 | A private tour draft on a pull request the account did not open | 4 | BPR-2449 | AC05, AC07 |
| BPR-2451 | Add tour stop and Use these lines from the code, with the tour in a tab | 5 | BPR-2446 | AC08 |
| BPR-2452 | Composed courses, fit sweeps and documents for the tab, the follower and the chats' pages; saved drafts and chats open as they were | 6 | BPR-2447, BPR-2448, BPR-2449, BPR-2451 | AC07, AC09 |
| BPR-2453 | Verify and close RFC-BPR-0133: the owner's look on a frozen build with an authored tour, the amendments recorded on their RFCs, the documentation gate | 6 | BPR-2445 to BPR-2452 | every criterion; AC10 (`closeout_for`) |
