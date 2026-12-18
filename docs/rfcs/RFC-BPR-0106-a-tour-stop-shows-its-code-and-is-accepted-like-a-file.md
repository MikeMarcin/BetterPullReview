---
id: "RFC-BPR-0106"
title: "A tour stop shows its code on arrival and is accepted the way a file is"
status: "Auto-Verified"
metadata: {"origin":"owner notes, 2026-11-10, notes 19 to 23","inspected_revision":"b12269ea9ad1ff07afe8ec31812875b89d870e5a","milestone_plan":{"id":"v0-5-0-prerelease-targets-v1","path":"docs/rfcs/plans/v0-5-0-prerelease-targets-v1/milestone-plan.json"},"mandate_revision":"v0-5-0-prerelease-targets-r1","baseline":"dc5453afa3ba0e1620fe30bf97b17211e09ba4bd"}
---

# A tour stop shows its code on arrival and is accepted the way a file is

## Problem and grounded current behavior

The owner finds that going to a stop costs an extra click to reach its code,
that a stop offers too much while it is not being edited, that "Ready, next"
is awkward, and that Suggest an outline is a button they have never used.
They want to keep an explicit accept for a stop, in the visual language
Review already uses for files, and they like the stop's yellow and green
ring ([notes 19 to 23](assets/v0-5-0-prerelease-targets-v1/SOURCE_NOTES.md)). In the inspected code:

- Making a different stop current triggers navigation to its code (the
  outline's row-change handler in
  [review_tour_editor.cpp](../../src/adapters/qt/src/review_tour_editor.cpp)).
  Clicking the stop that is already current changes no row and navigates
  nowhere, and the card keeps a **Show in code** button as the way to get
  there. Which path cost the owner the extra click was not reproduced.
- A stop that is not being edited shows its title, a Head changed chip when
  it applies, the pencil, its rendered text, Show in code, Ready, next when
  it can act, and its side chat button; the route's tools and menus add
  Insert after, Duplicate, Merge and Remove. Editing swaps in the title and
  text fields, Use selected lines, Enhance, the trash, Cancel and Save
  (`present_stop_view`). This list is read from the code, not from a running
  window.
- A stop carries three separate author acknowledgements. **Ready**
  (`tour_preparation`) is required for publication only of a stop that came
  from Suggest an outline; that is the only place a stop's `Suggestion` is
  set
  ([review_tour.cpp](../../src/core/src/review_tour.cpp)). **Head
  changed** is a chip clicked to confirm the explanation after the pull
  request's head moved; publication requires every stop reaffirmed at the
  observed head, whether or not its code changed
  ([review_tour_destination.cpp](../../src/core/src/review_tour_destination.cpp)).
  **Lines confirmed** applies to a stop an agent proposed, which has a
  destination but no confirmed range until the author chooses Show in code,
  selects lines, edits the stop and presses Use selected lines.
- RFC-BPR-0043 requires that generated text "receive an author completion
  decision while visible, e.g. **Ready and next**", and forbids a bulk
  Ready.
- A file in Review is accepted with one named **Accept** button and Alt+A,
  and its states include Accepted and Changed since accepted
  ([review-state-semantics.md](../ux/review-state-semantics.md)).

## Proposed behavior and boundaries

The stop in each of its states is drawn in
[the stop mockup](../design/v0-5-0-targets-v1/stop.html); the Tour tab
around it is in the
[design round](../design/v0-5-0-targets-v1/index.html#tour).

### Arriving at a stop shows its code

Every way of arriving at a stop opens its file in Review and reveals its
lines, with no further click: choosing its row, including the row that is
already current; Previous and Next; Next changed stop; the tour's stop keys;
a link to the stop from a notice, a proposal or Overview; and a reader's
Start tour and Next stop. The Tour tab keeps its own scroll position while
the code moves, as it does today.

Show in code is removed as a button. The stop's file-and-lines line is the
way back after the reviewer has scrolled the code elsewhere: it is a link
that reveals the lines again.

### A stop is accepted, in the files' language

One acknowledgement replaces Ready, the Head changed chip and the separate
confirmation of lines. The author **accepts** a stop: its text, its
destination, and the code at that destination and at every reference in its
text, as they are when accepted. The core records what was accepted and
decides the state from it:

| State | Ring | When |
|---|---|---|
| Accepted | Green | What was accepted is what the stop is now |
| Not accepted yet | Yellow | The stop is new, or came into the tour through an agent proposal the author has not accepted for this stop |
| Changed since accepted | Yellow | The stop's lines, or lines a reference in its text names, differ at the pull request's current head or can no longer be found; or the stop was moved to another destination |

The words and their meaning are Review's: Accepted, and Changed since
accepted. The ring keeps its place and its other jobs: choosing and opening
the stop. Clicking it accepts nothing.

**What accepts a stop:**

- **Accept**, a named button on the current stop, shown only while the stop
  is yellow, with one line that says why ("Not accepted yet", "The code
  under this stop changed in the last push", "`frame_pool.cpp:41-47`, which
  this stop links to, changed"). It keeps the key Ready, next has today. It
  does not move to another stop.
- **Save**, when the author edits the stop.
- **Accept on that stop's own proposal** in its side chat.

Each is an act on one stop while its code is on screen, which arrival
guarantees. Accepting a stop an agent proposed accepts the lines it shows:
the author changes them first with Use selected lines when they are wrong.

**What does not:** opening a stop; **Accept all** on a revision of the whole
tour, which puts the changes in the draft and leaves each new or changed
stop yellow; any agent; any bulk action.

**What a new head does:** a stop whose lines and referenced lines are
byte-identical at the new head stays Accepted. Only a stop whose material
actually changed turns yellow. This replaces the rule that every stop is
reaffirmed at every head.

**Publication** requires every stop Accepted. The Tour tab's head counts
them, and the publication panel lists each yellow stop with its reason as a
link to it.

### A stop at rest, and a stop being edited

A stop that is not being edited is for reading and going. It offers exactly:

- its title, its ring, its file-and-lines link and its rendered text;
- **Edit** (the pencil);
- its side chat;
- **Accept** with its reason, only while the stop is yellow.

Everything that changes the stop is offered while it is being edited: the
title and text fields, Use selected lines, Enhance, Remove, Cancel and Save.
Route operations on a stop (Insert after, Duplicate, Merge, Move, Remove)
and Mark not accepted are in the stop's context menu and nowhere else on
the card. Adding a stop and drafting the tour belong to the route and the
agent bar.

**Owner look, 2026-11-11 ([[BPR-2014]], session `5ea0ce22`, `1d39ba1e`).**
"That text at the bottom is a giant waste of space. No one can or wants to
read that. We also don't need the \"Enhance\" label if we're using the new
enhance icon." A stop being edited has no explanatory text under its tools:
each tool says what it does in its own words and how in its tooltip.
Enhance on a written field (a stop, the Problem, the Solution) is its nib
alone; its name ("Enhance comment", "Enhance selection") is its accessible
name and leads its tooltip. Use selected lines and Link selected lines are
one kind of control, quiet links side by side. Opening a stop for editing
moves neither its title's place, its chat toggle nor its file-and-lines
link: the pencil keeps its room while hidden. The agent bar is gone
([[BPR-2051]]): drafting the tour belongs to the route's head, and the agent
is the window footer's.

### Suggest an outline leaves the application

Suggest an outline and Insert outline are removed from the Tour tab and the
tour page. Draft the tour is the one way to ask the agent for a route.

- The `bpr tour outline` commands and the outline hook are unchanged.
- A saved draft that holds outline-suggested stops shows them as Not
  accepted yet, and they are accepted like any other stop.
- The Suggested and Ready words leave the application's stop presentation.

### Boundaries

- This amends RFC-BPR-0043 (the application no longer offers the outline;
  the author's completion decision is Accept, Save or the stop's own
  proposal Accept, and there is still no bulk form), RFC-BPR-0042 and
  RFC-BPR-0096 (a stop is reaffirmed only when its material changed, and
  accepting an agent-proposed stop confirms the lines shown). Source
  mapping, repair and what GitHub receives are unchanged.
- Acceptance is local and private, like a file's. Nothing of it is
  published.
- No agent can accept a stop.
- The proposal cards keep their words (Accept, Accept all, Edit text,
  Discard) under
  [RFC-BPR-0100](RFC-BPR-0100-tour-conversation-that-changes-the-tour-in-one-turn.md).

### What is settled and what is proposed

Settled by the owner on 2026-11-10: arriving shows the code; the outline is
retired from the application; an explicit accept stays, in the files'
language; a stop is accepted again when the pull request's update changes
its hunk or a link in its text; the yellow and green ring stays; the ring is
not the accept control; Ready, next goes.

Accepted with the mockup. The rest of this section's rules were drawn and
listed in [the stop mockup](../design/v0-5-0-targets-v1/stop.html),
which named three of them as the owner's to judge. Asked on 2026-11-10
whether the mockup matched what they had in mind, the owner answered "Yes,
keep it". That covers, as drawn there: Save and the stop's own proposal
Accept counting as acceptance; Accept all not counting; accepting an
agent-proposed stop confirming its shown lines; unchanged stops staying
Accepted across a new head; the set a stop offers at rest; and folding the
Head changed chip into the ring and the reason line. The owner answered for
the mockup as a whole and not rule by rule, and has yet to see any of it
running; the owner's look on a frozen build stays a criterion.

## Implementation notes (2026-11-10)

Engineered in milestone `tour-stops` ([[BPR-2013]], [[BPR-2014]]); evidence in
the [verification record](../verification/RFC-BPR-0106.md). Decisions made
within the stated behaviour:

- What is accepted is recorded per range of code at the head it was accepted
  at: the stop's own lines and each range a reference in its text names that
  resolves to one changed file. A range at an earlier commit (a historical
  stop) is pinned bytes and is not re-checked; references "before the change"
  name the base and are not recorded.
- At a new head, a stop whose recorded code has not yet been compared is
  yellow, saying so ("not compared yet"), until the window's comparison of
  that file arrives; publication never goes ahead on unread evidence.
- Changed since accepted keeps a small mark on its ring so the two yellows
  differ in any colours; the reason line says which.
- Lines chosen with Use selected lines stay chosen across a new head.
- The terminal walk's Ready, which shows the stop's code to the person,
  accepts the stop; a relayed `bpr tour ready` and any agent do not. It
  accepts with the pull request's changed files, which a standalone walk's
  read observes and a desktop window showing the pull request supplies;
  without them a stop whose text names another file is Ready, not Accepted
  (critical review, finding 2).
- Accept at a head where the stop's own lines are not mapped keeps them to
  compare: what was accepted of them, with the comparison's verdict, or (never
  accepted) its lines at a head the tour had before the push, its own or a
  later one it observed (the tour keeps those heads while a stop has its lines
  there). The stop stays yellow until they are compared unchanged or its lines
  are chosen at the new head; only a stop pinned at a commit the tour never
  had as its head is accepted with no lines of its own to compare (finding 3,
  re-review finding 1).
- Accept, and the button that offers it, need the pull request's changed files
  when the stop's text names another file; the window supplies them only from
  its read of the tour's own pull request (re-review findings 2 and 4).
- A draft saved before acceptance carries a stop Accepted only when the
  author made it Ready (in the window or the walk), it was not suggested by
  an outline, it was reaffirmed at the current head and its text names no
  other file; its lines and bare line references are recorded. Every other
  stop comes over Not accepted yet (finding 4).
- A tour update already part sent resumes as it was sent: its frozen tour was
  authorized when the plan was made and is rendered without being judged
  again, so a record saved under the earlier rule still loads (finding 1).
- A comparison of accepted code that could not be read, or that was read and
  left the code uncompared, is asked again on a later presentation, at most
  three times at a head; one dropped when the window left the pull request is
  asked again uncounted (finding 7, re-review finding 3). The tour owner
  channel is protocol version 8, so a command client and a desktop on either
  side of the tour payload's version 12 refuse each other at hello (finding 8).
- Overview's stop rows say Accepted, Not accepted yet or Changed since
  accepted, as the route does.

### Amendment: Enhance on comments and notes (2026-11-10, [[BPR-2051]])

Owner request: "I want to add enhance to draft comment and notes like we have
it on tour stops" and "Enhance needs to be based on a prompt we can edit in
agent settings".

- A stop's Enhance (the whole comment or a selection) sends its own prompt,
  **Enhance a stop**; Generate comment on an empty stop keeps the stop-comment
  prompt. Before this a stop's Enhance borrowed the Generate comment prompt.
  The core decides which (`writing_instructions_for`).
- A draft comment (a new comment or a reply) and a private note offer Enhance
  as an icon in the field's own tool row, wearing the Agent accent. A press
  runs the same writing operation a stop's Enhance runs (the writing
  contract, the structured rewrite result and its decoder) with that
  surface's own prompt, **Enhance a comment** or **Enhance a note**.
- On a comment or a note the answer is a suggestion under the field, beside
  the person's own text, with Use suggestion and Discard. It is never applied
  without Use; Use writes it in place of what was asked about as one edit
  Undo takes back, and only while the text is still what was asked about.
  A stop's Enhance keeps applying in place with Undo, as accepted before.
- The three prompts live in Settings › Agents & context › Built-in prompts,
  each with its built-in default and Reset to built-in. A run uses the prompt
  saved when Enhance was pressed: saving a changed prompt while it runs
  neither changes nor discards it. Enhance writes nothing to GitHub.

### Owner amendment: one Accept (2026-11-13)

The owner, rejecting the local draft's Tour panel in session `411e2c74…`:
"Seems like a lot of different button styles. I see 3 buttons that say
accept and they all look totally different and I'm not sure why." The panel
then showed the stop's Accept (the platform's default button), a proposed
stop's Accept (a bordered chip) and the tour chat card's Accept all (another
chip), and the proposal box's Accept all beside them, which did the same as
the card's.

This replaces "The proposal cards keep their words (Accept, Accept all, Edit
text, Discard)" above and RFC-BPR-0100's Accept all:

- **Accept** is said only where pressing it accepts a stop: the stop's own
  Accept, the edited stop's Accept, and the Accept on a stop's own proposed
  text (which accepts the stop with it). All three are one button: the
  platform's default push button, at one size.
- A proposed part that accepts no stop says what it does: **Add to tour** (a
  new stop), **Use this text** (the Problem or Solution), and as before
  Remove, Merge, Split, Reorder. These keep the quiet button.
- **Apply all** replaces Accept all, offered once per set of parts: the tour
  chat's revision is applied from its card in the chat; the panel's
  Proposed line offers it only for parts that have no card (a Draft Tour run).
  It still accepts no stop.

Checked by `qt_tour_chat_in_tab` (every visible Accept in the window is the
default button at the stop Accept's size; no other button starts with
Accept) and `qt_tour_agent_session_view` (one Apply all per revision).

### Owner amendment (2026-12-01): a tour is written in its own tab

The owner accepted [RFC-BPR-0133](RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md) on 2026-12-01 (attended review `017a037d3aeb753a0c549dc1aecc3ea0`). For this RFC: arriving at a stop shows its code for the follower in the drawer, as written. In the tour's tab a stop shows its own lines on its card, and its place opens the file's tab at those lines. Accept is unchanged and stays the author's, in the tab and in the follower. Every obligation not named stands, and no acceptance criterion here is rewritten.

### Owner amendment (2026-12-18): a tour after its pull request moves

The owner, 2026-12-18 ([[BPR-2676]]): "Updating an already published tour
after updating a PR is so freaking janky that I want to give up", "The trash
can button is on the other side of the universe from the keep/remove options
when the window is big" and "I also don't think the trash can should be
locked behind the edit anymore now that we're in a report and out of a
drawer."

- **Compared without a file on screen.** The code a stop was accepted on is
  compared with a new head as soon as the window holds that head, whatever
  tab is in front. Before, it was compared only when a file's comparison was
  published, so a tour read in its own tab stayed "not compared yet".
- **One decision in the core** (`plan_tour_head_update`) says where each stop
  stands against the current head: current; follows (not yet published, the
  same code, at these or other lines); changed (its code is there and
  differs); gone (its lines can no longer be found, or could be several
  places); not compared yet. A published stop whose code is the same is
  current: GitHub keeps its comment on that code itself.
- **The tab says so once**, over the stops: "The pull request moved since
  this tour was published" (or "was written"), what needs nothing, and then
  only the stops that need the author, each with where it was and where its
  code is now ("review.cpp:5-6 → review.cpp:6-7", "review.cpp:8 → no longer
  in the file") and its state in words. **Update tour to the new head** is
  offered when unpublished stops follow: one undoable edit moves each onto
  its lines at the new head, accepted as it was. When a push brings the
  notice the tab is scrolled to it, once; the author's own scrolling after
  that is left alone.
- **A stop's choices**, on the notice's row and on the stop's own card: a
  changed stop is **Kept at its new place** (Keep on these lines when its
  code changed where it stood), given lines by **Pick new lines**, or
  dropped by **Drop stop**; a gone stop is given lines or dropped. Keep puts
  the stop on the lines the comparison found and accepts it there, the
  author's deliberate reaffirmation; a published stop is then published
  again on those lines by RFC-BPR-0042's Retarget. For such a stop these
  take Accept's place in the application. Pick new lines opens the stop
  written with its file in the code; Use selected lines is unchanged.
- **One group.** Accept, the choices and the trash stand side by side at the
  start of the stop's foot, with the line that says where it stands beside
  or over them and no stretch between them, at any width.
- **Remove at rest, undone rather than confirmed.** In the tour's tab every
  stop has its trash at rest. It removes at once, written or at rest; the
  notice names Undo, which brings the stop back. The question it asked and
  its Escape key are gone, and with them the red the trash turned while Shift
  was held: red said a click would not ask, and none asks now. This amends AC06: Remove is no longer among the
  controls that appear only while a stop is edited. Use selected lines,
  Enhance, Cancel and Save still are.
- **What blocks, named.** `decide_tour_publish_blockers` names every stop
  that keeps the tour from being published and what to do about it, and the
  first of them to go to. RFC-BPR-0099's amendment of the same date says
  where it is shown.

### Owner amendment (2026-12-18, later): fixed by the agent or by hand

The owner, the same day, on [[BPR-2676]]'s look ([[BPR-2679]]): Pick new
lines "landed on a diff with no guidance on what to do"; "there is no agentic
way to fix up the tour, which is what I want most of the time"; the trash
"should sit in a consistent place so deleting several stops needs no
hunting"; and "Delete should ask for confirmation, with Shift bypassing it;
otherwise a stop is too easy to delete by accident."

- **Fix with the agent.** The notice leads with one action, worded by the
  core (`plan_tour_fix_request`): "Fix 2 stops with Claude". It asks the
  whole tour's chat where each listed stop's code is at the new head and what
  its explanation should say there. The answer is a proposal, shown in the
  notice on each stop's own row: where the stop was, the place proposed, the
  code at that place at the new head, and the stop's explanation as it is and
  as it would be. Each row has **Accept** and **Discard**; **Accept all N**
  accepts every row at once. Nothing in the tour changes and nothing is sent
  to GitHub until the author accepts. Accept, for one stop or for all, is one
  edit that one Undo takes back.
- **Accepting a proposed fix is the author's own acceptance.** The owner's
  explicit Accept on a proposal row that shows the old place, the new place,
  the new code and the explanation before and after counts as the author's
  own acceptance of that stop, as Keep on these lines does. Accept all is the
  same act on every row shown. This is the one place a press on something an
  agent proposed accepts a stop without a second press, and it is so because
  the row holds everything Accept is an act upon; "No agent can accept a
  stop" stands, and Apply all on a revision of the whole tour still accepts
  none.
- **Where an accepted fix puts a stop.** A stop takes the proposed lines as
  the author's choice of lines, exactly as Use these lines leaves it, so a
  published stop is published again there by RFC-BPR-0042's Retarget and its
  earlier comment stays. Those lines are lines of a comparison the
  application made with the new head; the core never makes one up. A
  published stop the agent places in a file that has not been compared says
  so and keeps its own choices. A place outside the pull request's head
  files, or no answer for a stop, likewise leaves that stop to the author.
- **Picking new lines is a mode the window says it is in.** Pick new lines
  brings the stop's file in front under a band over the code: which stop,
  where it was, what to do ("Click a line in the code below, or drag across
  several, then choose Use these lines. The stop keeps its words."), what is
  selected now, **Use these lines for stop N** and **Cancel**. Use puts the
  stop on those lines, returns to the tour and saves the stop, which accepts
  it as Save does. Cancel returns to the tour with the stop as it was. The
  code's menu still offers the lines to the stop.
- **The trash leads.** On every stop, written or at rest, the trash is the
  first of the stop's actions, so the trashes of a tour stand in one column.
- **The trash asks; Shift does not.** This replaces "Remove at rest, undone
  rather than confirmed" above. A click on a trash, or on Drop stop, asks at
  the control pressed: "Remove stop 3 “Title”?", what stays on GitHub and how
  to take it back, **Remove stop 3** and **Keep stop**, with Keep under the
  keyboard and Escape keeping. A Shift-click removes at once. While Shift is
  held with the pointer or the keyboard on a trash it turns the danger red
  and its tooltip says a click will not ask. Undo still brings a removed stop
  back.

## Acceptance criteria

- **AC01:** Each listed way of arriving at a stop, including choosing the
  row that is already current after the code was scrolled elsewhere, leaves
  the stop's file open in Review with its lines revealed, and no Show in
  code button exists.
- **AC02:** For each row of the state table, a fixture stop in that
  condition yields that state from the core and that ring colour.
- **AC03:** Accept on the current stop, Save of an edit, and Accept on that
  stop's own proposal each leave the stop Accepted; opening the stop,
  clicking its ring and Accept all on a tour revision do not.
- **AC04:** After a push that changes one stop's lines and the lines one
  other stop links to, exactly those two stops are Changed since accepted,
  each with its reason, and every other stop stays Accepted.
- **AC05:** Publication is refused while any stop is yellow, naming each
  with its reason, and allowed once all are Accepted; the published result
  for an all-Accepted tour equals the result before this change.
- **AC06:** A stop at rest shows only the listed items; Use selected lines,
  Enhance, Remove, Cancel and Save appear only while it is edited; no Ready,
  next button and no Head changed chip exists; and every operation offered
  before this change is still reachable.
- **AC07:** Suggest an outline and Insert outline are absent from the
  application, `bpr tour outline` behaves as before, and a saved draft with
  outline-suggested stops opens with them Not accepted yet and can be
  accepted and published.
- **AC08:** The owner accepts the stop at rest, being edited, and in each
  ring state on a frozen build.
