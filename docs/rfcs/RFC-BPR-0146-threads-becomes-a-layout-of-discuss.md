---
id: "RFC-BPR-0146"
title: "Threads becomes a layout of Discuss: one page, one bar, two layouts"
status: "In Progress"
metadata: {"origin": {"date": "2026-12-07", "channel": "owner chat", "imported": "2026-12-08 from the discuss-absorbs-threads-v1 draft, where it was RFC-DRAFT-0031 r9"}, "authoring": "author-rfc; frontend-design:frontend-design loaded for the header mockup", "observed_at": "6aed7acd3", "baseline": "fbe8fae301394779ac5e6cf92645ca492f48cd00", "mockup": "docs/design/discuss-absorbs-threads-v1/index.html", "tree_mockup": "docs/design/discuss-tree-rails-v1/index.html (accepted by the owner 2026-12-08)", "milestone_plan": {"id": "discuss-absorbs-threads-v1", "path": "docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"}, "amends": ["RFC-BPR-0028 Modalities and AC-03", "RFC-BPR-0052 document-tab paragraph and AC-06", "docs/ux/workbench-specification.md"], "owner_questions": "Q1, Q2, Q4, Q5, Q6, Q9 and Q10 answered by the owner; Q3, Q7 and Q8 left to the author and decided; none open"}
depends_on: ["RFC-BPR-0028", "RFC-BPR-0052", "RFC-BPR-0085", "RFC-BPR-0127"]
---

# Threads becomes a layout of Discuss: one page, one bar, two layouts

Every observation below was read at `6aed7acd3`. The mockup is
[discuss-absorbs-threads-v1](../design/discuss-absorbs-threads-v1/index.html):
a working frame with both layouts and four header arrangements; D is the one
this draft proposes.

## Problem and grounded current behavior

The owner, 2026-12-07, verbatim:

> Should we merge threads into discuss? I know we had some good reasons them
> to be separate but I feel like there is a lot of feature overlap and perhaps
> threads is just better as a view toggle within discuss instead of a full on
> modality.

Then, to the offer of an RFC with a header mockup: "Yes, draft it".

### Why there are two

Threads was built to replace Discuss, not to sit beside it. On 2026-10-06 the
owner said of the finder prototype "What if we were to replace discuss with
conversations." Discuss was kept only because pull request comments and review
summaries had no other reader: "just keep discuss for now even after 1294"
([[BPR-1293]], Q2). Threads then listed threads on a file only, for navigation
only.

[[BPR-1601]] closed that gap: Threads lists pull request comments and review
summaries under **Not on a file**. Both pages now cover the same
conversations. What still differs is the job: Threads finds a thread and jumps
to it in Review; Discuss reads, replies, resolves and composes in place.

### What each page has today

| | Threads (`conversation_finder.cpp:1300-1336`) | Discuss (`github_conversation_panel.cpp:243-445`) |
|---|---|---|
| Find a thread (words, a person, a file, a line) | yes | no |
| Only new, Hide resolved | yes | yes, remembered separately |
| Replies to you, Threads you're in | no | yes ([[BPR-2456]], [[BPR-2471]]) |
| Bots | Hide bot threads: a bot-only thread is not listed ([[BPR-2504]]) | Fold bots: a run of bot comments folds to one row ([[BPR-2171]]) |
| One label | yes | no |
| Show All, Published, Draft or Local | yes (RFC-BPR-0127) | no; Discuss lists no draft |
| Only this file | no | yes, with a file chooser |
| An Overview count's listing, Clear filters, the counts line | no | yes |
| Return or a double click | opens the thread in Review | opens the card in place |
| Reply, Resolve, the review composer, New comment on the pull request | no | yes |

`core::view_filter_choice` (`view_filter_memory.hpp:40-61`) carries six
remembered filters, four of them marked as one view's alone, and
`view_filter_defaults` keeps a separate choice for `Discuss` and `Threads`.

### What the split costs

- **A filter request has to pick a page.** The owner, asking where to find
  drafts ([[BPR-2092]]): "I feel like discuss or threads is probably better."
  The result is the table above: neither page has the whole set.
- **Bots were decided twice.** Fold bots and Hide bot threads were built
  three weeks apart, and the owner had to ask that the second reuse the
  first's rule so the two could not drift ([[BPR-2504]]).
- **Roads between the pages keep being added.** Open in Discuss on a Threads
  row with its pill, Shift+Return and row menu ([[BPR-1356]]); Show in Discuss
  from Review, ⌥⌘3 ([[BPR-1581]]); Show in Threads from Review, ⌥⌘4
  ([[BPR-1586]]); the notice that says which of Discuss's filters a pick
  turned off. `core::route_workbench_thread` has three destinations
  (`workbench_interaction.hpp:609-614`) to carry them.
- **The window already treats them as one place.** Nine conditions in six
  `workbench_window_*.cpp` files read
  `current() == review_modality::discuss || current() == review_modality::threads`.
  Both pages hide the drawers and disable ⌘B.
- **Two segments and five keys.** The strip is Overview, Review, Discuss,
  Threads, and Author where offered; the keys are ⌘3, ⌘4, ⌘J, ⌥⌘3 and ⌥⌘4.

## Proposed behavior and boundaries

### One page

The Threads modality is removed. **Discuss** is the one page for the whole
pull request's conversation, and it has two layouts:

- **Tree** (named List before the owner amendment of 2026-12-08): every
  conversation as a tree on rails, one line per post, grouped by file.
- **Cards**: today's Discuss, whose open card draws its thread as the same
  tree, each post in full (owner amendment, 2026-12-08; before it, a card
  was unchanged in what it draws).

Both layouts sit under one bar and show the same conversations: one filter
state, one search, one selection. The strip reads Overview ⌘1, Review ⌘2,
Discuss ⌘3, and Author ⌘4 where offered.

Both existing widgets stay (`conversation_finder` and
`conversation_cards_view`). The page, the bar, the filter state and the
modality are what merge.

### The tree

Owner amendment, 2026-12-08. The owner accepted the mockup
[discuss-tree-rails-v1](../design/discuss-tree-rails-v1/index.html)
(commits `3077225bc`..`48e1431f4`), verbatim: "Okay good i accept this lets
build it". The mockup is the visual specification of both layouts; this
section says what it decides.

- **List becomes Tree.** The switch reads Tree | Cards. A thread's first
  comment is its line: its line number, author, label, first words, "N posts
  · N new" with a caret, the new post's dot and the post's age. A closed
  thread is that line alone; the counts open it, and every post then has its
  own line under it. (Amended 2026-12-09: a closed thread also shows its
  "⊕ N replies" stub, and threads start open.)
- **Rails.** A post's replies hang as leaves off its rail, which runs down
  its avatar's column; each leaf joins it by a rounded elbow. A straight run
  of single replies hangs as leaves off the rail of the post it started from,
  one step in rather than one per reply; the run's last post carries its own
  forks (the mockup's `leavesOf`). The core shapes the lines
  (`core::shape_discuss_tree`); Qt draws and hit-tests them.
- **The same tree in both layouts.** Cards' open card draws its thread with
  the same rails, larger, each post in full; a closed card is unchanged.
- **One click opens a post** under its line, its words and Reply, Quote,
  Resolve and Open in Review; a second click closes it, and one post is open
  at a time. A double click or Return opens it in Review. Reply and Quote
  write the reply in Cards, at the foot of its thread, Quote with the post
  quoted.
- **No selection fill.** The line under the pointer has a quiet ground; the
  selected line has none, and the keys show where they are by a 2px ring
  only while they move.
- **The branch lit.** Hovering a post rings its avatar and every avatar back
  to the first comment, and lights the rails between them as one line; a
  sibling the branch only passes keeps its grey elbow.
- **Folding by rail.** A press on a rail folds the post it comes from: the
  post stays, and one elbow down from its rail a bead with a plus says "N
  replies, N new"; a press there unfolds them. Hovering a rail darkens it and
  shows a bead with a minus by its post. In Tree the first comment's rail
  closes the thread instead; in Cards it folds the replies.
- **Keys.** ↑ and ↓ move by line, ← goes to the post answered (on the first
  comment it closes the thread), → opens the thread or goes to the first
  reply, Space opens or closes the post under its line, Return opens it in
  Review, ⇧↩ opens it under its line.
- **Accessibility.** Each line's name says its level, whether its thread is
  open, a post's reply count and whether it is folded or expanded; a fold
  stub says how many replies it holds.
- **The layout key stays ⌘J.** The owner offered to change it (2026-12-08:
  "also if there's a better hotkey than cmd+j for switching between tree and
  cards you can change it"). Kept, for three reasons: ⌘1 to ⌘4 are the
  modalities, which is where Finder and Mail put their view switches, so
  that convention is taken; ⌘J is already the owner's habit and already
  doubles as "open Tree with the search focused" from Overview and Review,
  which a split pair would make two keys to learn; and Xcode's ⌘J (Move
  focus) is a navigation key in the same spirit. No other binding in the
  shortcut table uses ⌘J.

### Owner amendment, 2026-12-09: reading it whole, Cards' keys, one bar

The owner looked at the tree build (`555bc2516`, session `253bf9c1…`) and
answered, verbatim:

> I think clicking rail to replies should also expand them.

(Accepting Cards' open card.)

> I can't tell what the heck is going on in tree view, everything is cut
> short, its all collapsed. I think both modes need expand all collapse all
> button and need to start expanded. There's no reason for the cards view to
> only show one thread open at a time either.

> It's not easy to see files and where they begin and end. They look more
> like replies than a separate heading. There's absolutely no indication this
> thread has children until I hit the right arrow on it.

> Arrow keys in cards view seem to only navigate between threads. I dont
> think I can navigate within an expanded thread at all.
>
> Next file and previous file shouldn't take me out of discuss. It's very
> useful when I'm showing only things in this file.

And, handing the session back: "the top bar on each mode needs to be further
unified, I think it should be mostly the same maybe even entirely the same."

Decided, and drawn in the tree mockup
([discuss-tree-rails-v1](../design/discuss-tree-rails-v1/index.html)):

- **Both layouts start expanded.** Every thread is open in Tree and in Cards
  when Discuss is first shown and when a thread arrives. Which threads are
  open is one rule (`core::discuss_expansion`): all open or all closed, and
  the threads the reviewer turned the other way since. A thread opened in
  Cards by being expanded is not marked read; opening it by choosing it is,
  as before.
- **Expand all and Collapse all** sit beside the Tree | Cards switch and act
  on both layouts. Each is enabled when it would change something.
- **Cards opens many threads.** Any number of cards are open at once. The
  card the reviewer last chose is the current one: the keys, Reply, editing
  and the arrival mark are its; a press in another open card makes that one
  current. Q9's "one at a time" now holds only for a post opened under its
  line in Tree.
- **A line reads whole.** A post's name keeps its natural width; only the
  first words are cut, and the name is cut last, when the line has no room
  for anything else. The owner, the same day, on the label that cut the
  names: "we can use the conventional comment icons instead to shorten that
  part". On a Tree line the label is its Conventional Comments mark, the one
  every surface draws (`paint_feedback_mark`), 16 px in the label's colour,
  with the label's word in its tooltip and accessible name. Cards keeps the
  word: an open card has the room, its post's words begin with the label,
  and the word beside the mark there is where a reviewer learns what each
  mark means.
- **A file is a heading.** A file's heading is a band across the reading
  column: a rule above it, the file's name in the strong weight a size up,
  its folder, and how many threads it holds; space above the band parts it
  from the file before. A post's line never has a rule or a band.
- **A closed thread shows it has replies.** Under a closed thread's line, one
  elbow down from its rail, the "⊕ N replies" stub says how many, as a folded
  post's does; a press on it, or on its rail, opens the thread. The counts
  and caret at the line's end stay.
- **The rail to a stub unfolds it.** A press on the rail or elbow that leads
  to a "⊕ N replies" stub unfolds those replies, in both layouts; only a rail
  that leads to shown replies folds.
- **Cards' keys move by post.** ↑ and ↓ move post by post through every open
  card and step over a closed card as one line, as Tree does; ← goes to the
  post answered (on the first post it closes the card), → opens a closed card
  or goes to the first reply; Return opens the current post's thread in
  Review. One rule decides both layouts' moves (`core::step_discuss_cursor`).
- **Next file and Previous file stay in Discuss.** In Discuss they step
  through the files Discuss lists, in its order: with Only this file on, the
  file chosen becomes the next or previous file and the list shows its
  threads; otherwise the list brings that file's heading to its top, and in
  Tree the keys go to it. The bar's File N of M counts those files while
  Discuss shows. Review's file is not changed (`core::step_discuss_file`).
- **One bar.** Discuss's bar is one bar in both layouts; see the second
  owner amendment of 2026-12-09 below. (This bullet first read the owner's
  "top bar on each mode" as the window's bar under the title row across all
  four modes; the owner corrected that the same day.)

### Owner amendment, 2026-12-09 (second): Discuss's one bar, ⌘F, Space

The owner looked at the next build (`4d140851f`, session `cf2526fc…`),
accepted the reads, the headings, the file steps and the rail that unfolds,
and rejected two looks, verbatim:

> not really no, arrow keys and space bar dont act in a normal sensible way
> on cards view, for example I would expect space twice to toggle open and
> close but it doesnt always do so. Works better in tree view. cmd+j shows up
> as the hotkey for find here, but its the toggle. Looks like cmd+f is free
> here can probably use that.

> Functions properly for threads view. Should use the consistent expand
> collapse all style from overview. Missing from cards view.

On the bar, after handing back "the top bar on each mode needs to be further
unified, I think it should be mostly the same maybe even entirely the same",
the owner corrected the reading that took it for every mode's bar: "no you
got it wrong and mixed up" / "the top bar im talking about is the one for
cards and tree under discuss".

What the two layouts' bars differed in, from the renders of `4d140851f` at
1440, 1100 and 820 wide, and what each becomes:

| Tree's bar had | Cards' bar had | Now, in both |
|---|---|---|
| Find a thread, first | nothing | Find a thread, first |
| nothing | Only this file and its file | Only this file and its file |
| Only new, Hide resolved | Only new, Hide resolved | the same chips |
| Hide bots, an icon alone, that leaves out threads only bots wrote | Fold bots, with its word, that folds runs of bot comments | Hide bots, with its word: Tree leaves those threads out, Cards folds the runs, as its tooltip says |
| nothing | Threads you're in, Replies to you | both chips |
| Label and Show ("All 28") menus | nothing | both menus, after Replies to you |
| nothing | the counts and Clear filters | the counts and Clear filters, which clears Find, Label and Show too |
| Expand all and Collapse all as words | nothing | Overview's two double-chevron icons, Collapse all then Expand all, one control shared with Overview's folders |
| its own Tree \| Cards switch | its own Tree \| Cards switch | one switch at the right end |
| one row at 820 | two rows at 820 | one bar, so one height at every width |

Decided:

- **It is one widget.** Discuss's bar is the band Cards showed, and the
  window moves that very widget to the top of the layout shown; Tree's own
  bar is never shown. ⌘J changes nothing on the bar: the same controls in the
  same order and places, the same styling and states. Its order is one rule
  (`core::discuss_bar_items`). Overview, Review and Author keep their bars;
  nothing here changes them.
- **One filter state.** Each control filters both layouts: the chips Cards
  had narrow Tree's list to the threads they leave, and Find, Label and Show
  narrow Cards' list to the threads Tree finds.
- **One expansion.** Collapse all and Expand all act on the layout shown,
  and the other follows (`core::discuss_expansion` is shared). Each is
  enabled when it would change something.
- **⌘F finds, ⌘J toggles.** While Discuss shows, ⌘F takes the keyboard to
  Find a thread on the bar, in either layout, and its hint shows ⌘F. ⌘F is
  Home's filter on Home and the file's Find elsewhere; one action holds the
  key at a time (`core::decide_find_key`). ⌘J's tooltip, menu item and
  shortcut entry say it switches between Tree and Cards.
- **Cards' keys are Tree's.** Space opens or closes the current thread's
  card, every time, from wherever the keyboard is in Cards outside a field
  being typed in or a button, which Space presses; ↑ ↓ ← → move as Tree's do, across every open card. One
  rule decides both (`core::step_discuss_cursor`, its `toggle` key).

### The bar

The owner, 2026-12-07, on the first round's three arrangements, verbatim:

> Could we do something like filters menu but let you select quick filters
> which also show up in the one row bar, maybe as a settings option i think
> we may have done something similar in the past,
>
> I think some version of 2 rows is probably right when the window is too
> narrow.

That is arrangement **D** of the mockup. The two things done before that it
follows: the Overview chips, ticked and dragged into order in Settings
([[BPR-1088]]), and quick asks, ticked per prompt with **Edit Quick Asks…**
in the menu that lists them (RFC-BPR-0128).

**One row**, left to right:

1. **Find a thread**, as Threads' search is today.
2. **The quick filters**: the filters the reviewer chose to keep on the bar,
   in the order they chose, each with its words and its count. Label, Show
   (All, Published, Draft, Local) and File are menus when they are quick.
3. **Filters**: one menu holding every filter, grouped as Waiting on me
   (Only new, Replies to you, Threads you're in), Leave out (resolved
   threads, bot threads), Label, Show and File, each with its count. Choosing
   in it keeps it open. It ends with Clear filters and **Edit Quick
   Filters…**.
4. **A pill for each filter that is on and not quick**, with its own ×, as an
   Overview count's listing has today. Nothing that is filtering is out of
   sight. Filters shows how many of these there are.
5. Clear filters while anything is chosen; then, trailing, the counts line
   Collapse all and Expand all, and the **Tree | Cards** switch (List | Cards
   before the owner amendment of 2026-12-08; the expansion icons since the
   second owner amendment of 2026-12-09).

**Choosing the quick filters.**

- Settings › Reviews & queue gains **Quick filters**: one list, ticked rows
  first in the bar's order with a grip, a rule, then the rest; drag or ⌥↑ and
  ⌥↓ to reorder. It is built as the Overview chips list is.
- Each filter in the Filters menu has a pin at the end of its row that ticks
  or unticks the same box. Edit Quick Filters… opens Settings at the
  list.
- It is a setting of the profile, so it applies to every window at once. It
  is not a filter: which filters are on stays each window's own.
- A fresh profile has Only new, Replies to you, Threads you're in and Hide
  resolved. No filter is required to be quick; with none ticked the bar
  is Find, Filters and the pills.

**Two rows when one does not fit.** When the row does not fit with Find at
its least width, the bar becomes two rows, decided from the row's measured
width, never by letting a chip shrink or lose its words:

- above: Find, the counts line and the layout switch;
- below: the quick filters, Filters, the pills and Clear filters. This row
  wraps again only when it must.

In the mockup the four default quick filters fit one row down to 1080 points
of page width and take two from 1040; all eight take two below 1440.

Chips keep [[BPR-1337]]'s faces (off: hairline box, dimmed glyph; on:
filled). An Overview count's listing keeps its pill and ×, and the notice
that names the filters a reveal turned off stays, for both layouts.

### One filter state

Every control on the bar acts on both layouts and means the same in each:

| Filter | Lists |
|---|---|
| Find a thread | Conversations with a matching post, file, person or line. In Cards the list narrows as it does in Tree. |
| Only new, Replies to you, Threads you're in | As Discuss decides them today (`timeline_filters`, `decide_replies_to_me`). |
| Hide resolved | No resolved thread, in either layout. Cards still folds a file's resolved threads while it is off. |
| Hide bots | One predicate, `core::bots_alone` over `author_is_bot`. Tree leaves the conversation out. Cards folds each run to one row that says how many and opens on a press. |
| Label, Show | As today's Threads page decides them. In Cards, a draft or local comment is a one-line note in its file's place, labelled as its row is; pressing it goes where its row goes. |
| File | One file's conversations, or Not on a file. Replaces Only this file and its chooser. |

Rules both pages already keep carry over to both layouts: my drafts and local
comments are never hidden by Hide bots, and a thread holding my unsent reply
stays listed.

### Selection, and reading one thread in List

Superseded in part by The tree (owner amendment, 2026-12-08): a thread no
longer opens a card under its row; its posts open on their own lines, and a
post opens under its line. What follows on the row's controls, Return and
switching layout still holds.

The owner, 2026-12-08, on the row's button that switched the whole page to
Cards, verbatim:

> I think going from the threads view (list) to the cards view is not my
> favorite. There's probably a middle way where you can sit in list view and
> still expand just a single thread into cards instead of everything.
> Like i stil like cards view, but i just mean that little button on the row
> i dont like so much

- **A row opens where it is.** In List, a disclosure arrow at the start of a
  thread's row, Space, or Shift with Return or a double click opens that one
  thread under its row: the open card Cards draws, with its posts, Reply,
  Resolve and Open in Review. The other threads stay rows. The same gesture
  closes it, and opening another closes the first (the owner, 2026-12-08:
  "One at a time").
- **Nothing on a row changes the layout.** The row's Discuss pill
  ([[BPR-1356]]) and its menu's Open in Discuss are removed; the menu offers
  Open in Review and Read Here. The row's Review pill ([[BPR-1582]]) stays.
  Only the List | Cards switch changes the layout.
- Return or a double click opens the thread in Review, as today. A comment
  not on a file has no place in Review, so Return opens it under its row.
- A thread opened this way is marked read as opening its card in Cards marks
  it, and stays open while the filters still list it. My draft and my local
  comment do not open here: they are written beside their line, and Return
  goes there.
- Switching layout keeps the selected conversation and post, scrolled into
  view, with the amber wash, and keeps the keyboard in the list. A thread
  open in List is the open card in Cards, and the other way round.
- In Cards, Open in Review is unchanged.

### The row pressed does not move

Amended 2026-12-08 with the tree: Q10's space above the first row is
withdrawn. Opening or closing a post, a thread or a fold leaves the line acted
on where it was when the list can scroll; when it cannot, the list moves up
and no blank space is made above the first line. Space under the last line is
kept while the line acted on needs it, as before. The rest of this section is
the text it amends.

The owner, 2026-12-08, verbatim:

> make sure that if i expand one thread and it collapses another that my
> screen doesn't go wild and move what i'm looking at underneath me

Opening or closing a thread in List, by pointer or by key, leaves the row
acted on at the same place on screen, and never scrolls anything but the
list.

- A thread that closes **below** the row changes nothing above it. If the
  list then ends above the bottom of the page, it keeps blank space under its
  last row rather than move the row; the space goes once it is out of sight.
- A thread that closes **above** the row takes its height out of the list,
  and the list scrolls by exactly that height in the same frame.
- Where the list cannot scroll that far (near its top, or a list that fits
  its page), the list puts **empty space above its first row** for the
  height it could not scroll (the owner, 2026-12-08, Q10). The thread above
  still closes, so one thread is open, and the row pressed stays where it
  is; the rows above the closed thread move down by that height.
- That space only shrinks. Scrolling the list down, by wheel, scroll bar or
  a key that moves the selection, uses the space up before any row moves,
  and it never comes back. A list short enough not to scroll keeps it.
  Whatever rebuilds the list for another reason (a filter, the search, the
  layout) drops it, and the space under the last row with it.
- Heights change at once, with no animation; only the row's arrow turns.

The mockup does this: over 300 presses at random scroll positions, by pointer
and by Space, the pressed row moved at most a quarter of a pixel, the page
never scrolled, and no more than one thread was open; 89 of the presses
needed space above the first row. Scrolling 60 points down took 60 points
off that space and moved no row, and scrolling back to the top did not
bring it back.

### Keys and entries

| Gesture | Does |
|---|---|
| ⌘3, the Discuss segment | Opens Discuss in the layout this window used last. A fresh profile opens Cards (the owner, 2026-12-08: "I think cards is the better default I find myself using discuss more than threads today"). While Discuss shows it does nothing. |
| ⌘J while Discuss shows | Switches layout, as the Tree \| Cards switch does: the selection kept in view, the keyboard in the list, and the layout remembered. |
| ⌘F while Discuss shows | Find a thread on Discuss's bar, in either layout (owner amendment, 2026-12-09). |
| ⌘J elsewhere | Overview or Review: Tree with the search focused, for a look that does not change the remembered layout. Esc on an empty search returns to the modality it was pressed in. ⌘J again is the switch, to Cards, and remembers it. |
| ⌥⌘3, Show in Discuss | From Review: opens Discuss on that thread in the remembered layout. My draft still opens in the composer. |
| Space or ⇧↩, in Tree | Opens or closes the post under its line (owner amendment, 2026-12-08: a post, not a thread, opens there). |
| Space, in Cards | Closes the current thread's card if it is open and opens it if not, every time (owner amendment, 2026-12-09). |
| ⌘4 | Author, where offered. It was ⌘5. |
| ⌥⌘4, Show in Threads | Removed, with its menu items. |

Owner amendment, 2026-12-08, from the Stage 1 look (session
`8e41058c…`): ⌘3 no longer switches layout; ⌘J does. On the find-and-return
question the owner wrote "Let's get rid of the cmd+3 toggle and jst keep cmd
j as toggle between threads and cards", and on the switch-keeps-place
question "Let's get rid of cmd3 as toggle and just have cmdj toggle". The
table above is the amended text. Before it, ⌘3 while Discuss showed switched
layout, and ⌘J from anywhere, Discuss included, opened List with the search
for a look that ⌘J again or Esc ended. Decided with it: ⌘J from Overview or
Review is still a look that Esc on an empty search ends, since the owner
asked only for ⌘J to toggle, and once in Discuss ⌘J is the switch and goes
nowhere back.

Every entry that lands in Discuss today (an Overview count, Replies to you,
the Status drawer's new-comments line, a `#pullrequestreview-` link, Compose
review, Maximize, Next new comment) lands in Cards. Every entry that lands in
Threads today (the draft roster's rows, Show All/Draft/Local of mine) lands in
Tree.

### The core

- `workbench_modality` and `author_mode` lose `threads`.
  `workbench_thread_destination` loses `threads`; a route to Discuss carries
  the layout.
- One `view_filter_choice` for Discuss holds Only new, Hide resolved, Hide
  bots, Replies to you and Threads you're in. `FoldBots` and `HideBots`
  become one field. Review's Comments keeps its own choice, unchanged.
- The layout is remembered with the filters, by [[BPR-1844]]'s rules: per
  profile, taken when a window opens a pull request, never pushed into an
  open window.
- The quick filters and their order are decided in the core from the stored
  setting; an unknown or repeated filter in the stored value is dropped and
  the rest kept.

### What is carried over from an older profile

- Discuss's remembered filters are kept. Where only Threads has a remembered
  choice, it is taken. Hide bots is on when the choice taken had its own bot
  filter on.
- A stored or restored Threads modality (a restored window, "Last used")
  opens Discuss in Tree. Every other profile, new or carried over, starts
  with Cards as its remembered layout.
- An older build reading the newer stored value repairs it as [[BPR-1844]]
  already describes.

### Not changed

Review's Comments drawer and its filters; Overview's Comments; what a row or a
card draws; the composer; Reply and Resolve; reading width; the bot marks per
repository; the `conversation_*` internal names, fixtures and settings
columns.

### Stages

Each stage ships on its own and ends in an owner look.

1. **One page.** The switch, the shared selection, the keys and entries
   above, and the strip without Threads. Each layout still shows the bar it
   has today.
2. **One bar.** The merged bar with its quick filters, Filters menu, pills
   and two-row form; the Settings list; one filter state and the carry-over.
3. **Every filter in both layouts.** Find, Label and Show in Cards; Replies
   to you, Threads you're in and File in Tree.

### Amendments to adopted text

Adoption replaces these. Each was carried into its text at closeout
([[BPR-2579]]), with the owner amendments and the stage deviations below; the
[product contract](../architecture/product-contract.md) and the
[system architecture](../architecture/system-architecture.md) say the same.

| Source at `6aed7acd3` | Change |
|---|---|
| RFC-BPR-0028, Modalities paragraph (lines 186-197) and AC-03's amendments (lines 339-345) | Three modalities and Author: Overview ⌘1, Review ⌘2, Discuss ⌘3, Author ⌘4. ⌘J opens Discuss's Tree, and switches Tree and Cards in Discuss. A dated amendment, as [[BPR-1341]]'s was. Done at closeout ([[BPR-2579]]). |
| RFC-BPR-0052, document-tab paragraph (line 221) and AC-06 | "Threads" becomes "Discuss in either layout": no tab, the window's comparison underneath. Done at closeout. |
| `docs/ux/workbench-specification.md`: the title-row diagram (line 39), Modalities, Threads beside Discuss, Hide bot threads, Open in Discuss from Threads (replaced by reading a thread under its row), Show in Discuss and back, and the shortcut table (lines 1966-1973) | Rewritten to this RFC at closeout: Discuss: one page, Tree and Cards; Hide bots; Reading a post in Tree; Discuss's bar; Quick filters in Settings; Reading width; the shortcut table with ⌘3, ⌘4, ⌘J, ⌘F, the arrows, Space and Return. |
| `core::filter_view::threads`, `view_filter_choice::FoldBots` and `HideBots` ([[BPR-1844]], [[BPR-2492]], [[BPR-2504]]) | As under The core. Built in [[BPR-2577]]; the system architecture says so since closeout. |
| Settings › Reviews & queue, in the specification and the settings schema | Gains Quick filters. Built on Settings › Comments, in a Discuss group (the page was renamed before [[BPR-2577]]); workbench settings schema 43, `quick_filters`. |
| Author on Command-5: RFC-BPR-0112 (line 34), RFC-BPR-0133 (line 85), `author_mode.hpp:66-67` | Author is on Command-4. Done: `author_mode.hpp` in [[BPR-2576]], the two RFCs at closeout. |

Closed cards ([[BPR-1293]], [[BPR-1341]], [[BPR-1356]], [[BPR-1581]],
[[BPR-1586]], [[BPR-2504]]) keep their text.

### As built: names and deviations the owner accepted

**List is Tree.** The owner amendment of 2026-12-08 renamed the List layout
Tree. Every "List" in this RFC's older text, its questions and AC01, AC02 and
AC03 means Tree.

Each stage's look was accepted on a frozen build that had these deviations,
and the governing text says them:

- **Stage 2** ([[BPR-2577]], accepted in session `40dd34e8…`):
  - File keeps Only this file and its chooser; Not on a file is the chooser's
    last choice since Stage 3.
  - The Quick filters list is on Settings › Comments, in a Discuss group: the
    Reviews & queue page was renamed before the stage.
  - The Filters menu shows a count only where the filter's face has one.
  - The quick filters are not in the portable settings export.
  - Hide bots writes both stored bits, so an older build reads it.
  - Clear filters shows only while a filter is on.
  - On one row Find gives a new pill room, so Filters may move left; it never
    moves right.
  - Tree's column follows [[BPR-2597]] (no zoom).
  - Only new and Hide resolved keep their words on Discuss's bar; beside the
    code they stay two icons.
- **Stage 3** ([[BPR-2578]], accepted in session `3e2798fd…`):
  - Under File with one file chosen, Cards keeps its one-file list (the
    file's threads beside the code, its drafts as cards for the shown
    comparison); the notes are drawn in the whole pull request's list and
    under Not on a file.
  - Cards keeps the thread that is current listed while filters change, as
    it did before; Tree does not. AC02's comparison allows that one thread.
  - A Local comment on the pull request itself is not listed by Tree, as
    before this RFC, so it is not a note in Cards either.
  - Cards' notes are pressed, not reached by Cards' arrow keys.
- **Closeout** ([[BPR-2579]]): the words that still named Threads or List
  were changed with the governing text. The Discuss segment's tooltip says
  "as a Tree or as Cards"; the shortcut catalogue's Tree entries are "In
  Discuss's Tree" and Space's entry names both layouts; the Overview's
  new-threads link and draft counts and the review sheet's Local comments
  Show say Discuss's Tree; Reading width's Advanced rows are Discuss's Tree,
  Discuss's Cards and Reports, and a settings import names Tree width and
  Cards width. Stored keys (`reading_threads`, `reading_discuss`) and
  internal `threads` names are unchanged.

### Questions and answers

No question is open. An answer the owner left to the author is recorded as
that, with what was decided.

- **Q1. The bar's arrangement.** Answered by the owner, 2026-12-07, as
  quoted under The bar: a Filters menu, quick filters chosen by the reviewer
  on the one row, and two rows when the window is too narrow. Arrangements A,
  B and C of the mockup are not proposed.
- **Q2. Hide bots in Cards.** Answered by the owner, 2026-12-08: "fold to
  one row I guess is fine".
- **Q3. Drafts in Cards.** The owner, 2026-12-08: "you decide". Decided: a
  draft or local comment is a one-line note in its file's place, so Show
  means the same in both layouts.
- **Q4. A key for the switch.** Answered by the owner, 2026-12-08: "⌘3 in
  discuss is clever lets try it". Amended by the owner the same day after
  trying it on the Stage 1 build: "Let's get rid of cmd3 as toggle and just
  have cmdj toggle". ⌘J switches layout in Discuss; ⌘3 only opens Discuss.
- **Q5. ⌘4.** Answered by the owner, 2026-12-08: "Author moves up to 4".
- **Q6. The layouts' names.** Answered by the owner, 2026-12-08: "List and
  Cards". The owner first offered "Thread and Card?" and then "Comments and
  Threads"; both name content, and two content words on a switch read as a
  filter over conversations that are the same in both layouts.
- **Q7. The quick filters of a fresh profile.** The owner, 2026-12-08: "You
  decide". Decided: Only new, Replies to you, Threads you're in and Hide
  resolved.
- **Q8. The pin in the menu.** The owner, 2026-12-08: "You decide". Decided:
  a pin on each filter's row in the menu, as well as the Settings list.
- **Q9. How many threads are open in List.** Answered by the
  owner, 2026-12-08, verbatim: "One at a time". **Superseded 2026-12-09**
  by the owner amendment: both layouts start with every thread open and any
  number can be; one post at a time still opens under its line in Tree.
- **Q10. When holding the row and one at a time cannot both be had.** Near
  the top of the list, and in a list that fits its page, closing the thread
  above would move the row pressed. Answered by the owner, 2026-12-08,
  verbatim: "Can't we just create temporary extra empty space for the scroll
  that ratchets down?" So both hold, as The row pressed does not move
  describes. The drafts before r9 proposed that the thread above stay open
  there; that is withdrawn. **Withdrawn 2026-12-08** with the tree, whose
  mockup the owner accepted: no space is made above the first line, and
  where the list cannot scroll it moves up.

## Acceptance criteria

- **AC01:** The strip and the View menu offer no Threads modality; Discuss offers
  List and Cards, and a restored or stored Threads modality opens Discuss in
  List.
- **AC02:** On `conversations-v1` and `bot-threads-v1`, with any combination
  of the bar's filters, List and Cards list the same conversations, save the
  bot runs Cards folds and says it folds.
- **AC03:** Switching layout keeps the selected conversation and post, in
  view, and the keyboard in the list.
- **AC04:** ⌘J from Overview and Review opens Tree with the search
  focused, and Esc on an empty search returns to the modality it came from,
  the remembered layout unchanged; ⌘J while Discuss shows switches between
  Tree and Cards as AC03 and AC13 say (owner amendment, 2026-12-08).
- **AC05:** In Tree, Return opens the post in Review; one click, Space and
  Shift+Return open that post under its line with the layout still Tree,
  closing any post that was open, and Resolve and Open in Review work there,
  Reply and Quote writing in Cards (owner amendment, 2026-12-08); no control
  on a line changes the layout but Reply and Quote; ⌥⌘4 and Show in Threads
  are gone and each key in the shortcut table is bound once.
- **AC06:** A profile with remembered Discuss and Threads filters opens with
  the choice described under What is carried over from an older profile, and
  a window already open keeps its own.
- **AC07:** At every page width from 640 points up, at 1.0x, 1.25x and
  2.0x, in the light, dark and both high-contrast themes, the bar is one row
  when it fits and two when it does not, with no chip clipped, shrunk or
  without its words; every chip has a tooltip and an accessible name that
  say whether it is on.
- **AC08:** Each of Find, Label, Show, Replies to you, Threads you're in and
  File changes what both layouts list.
- **AC09:** The governing text in Amendments to adopted text describes the
  build, and `python3 scripts/verify_documentation.py --root .` passes.
- **AC10:** The owner accepts each stage on a frozen tests-on build whose
  fixture holds threads, bot threads, drafts and comments not on a file: one
  Accept or Reject question per stage.
- **AC11:** Ticking, unticking and reordering in Settings changes the quick
  filters on the bar of every open window, in that order, and survives a
  relaunch; a filter that is on and not quick shows as a pill whose × turns
  it off; with no quick filter the bar is Find, Filters and the pills.
- **AC12:** Rewritten by the owner amendment of 2026-12-08. Opening posts
  never walks the list: alternating between opening two posts near the top
  of the list any number of times leaves the first line where it was and
  makes no blank space above it; with the list scrolled, the line clicked is
  at the same place on screen after as before, to within one pixel, and at
  most one post is open.
- **AC15:** Tree and Cards' open card draw a thread as the accepted mockup
  `docs/design/discuss-tree-rails-v1` does: rails with rounded elbows, a run
  hung as leaves of its fork's rail, the branch under the pointer lit to the
  first comment, a rail folding its post with a "N replies" stub and a bead,
  no selection fill (owner amendment, 2026-12-08).
- **AC13:** ⌘J while Discuss shows switches between Tree and Cards and
  is remembered as the layout, and ⌘3 opens Discuss in the remembered layout
  and does not switch it (owner amendment, 2026-12-08; it was ⌘3 that
  switched); ⌘4 enters Author where it is offered and does nothing where it
  is not; ⌘5 is unbound.
- **AC14:** A fresh profile, and a profile carried over from a build with
  two pages, open Discuss in Cards until the reviewer switches.
- **AC16:** Both layouts show every thread open when Discuss is first shown;
  Expand all and Collapse all beside the switch open and close every thread
  in both layouts; Cards has several threads open at once; no post's name or
  label is cut while its line has room for it (owner amendment, 2026-12-09).
- **AC17:** A file's heading is a band with a rule above it and its thread
  count, taller than a post's line and spaced from the file before; a closed
  thread with replies shows a "⊕ N replies" stub under its line, and a press
  on a stub or on the rail leading to it opens those replies in both layouts
  (owner amendment, 2026-12-09).
- **AC18:** In Cards ↑ and ↓ move post by post through open cards and over a
  closed card as one line; Next file and Previous file in Discuss stay in
  Discuss and go to the next or previous file it lists, the file chosen
  following while Only this file is on (owner amendment, 2026-12-09).
- **AC19:** Discuss's bar is the same widget in Tree and in Cards: the same
  controls in the same order and places, the same styling and states, so ⌘J
  changes nothing on it; each filter on it filters both layouts; Collapse all
  and Expand all are Overview's icons and act on both; ⌘F in Discuss focuses
  Find a thread and is held by one action alone; Space in Cards opens and
  closes the current card every time. Other modes' bars are unchanged
  (second owner amendment, 2026-12-09; [[BPR-2598]]).

## Delivery

Imported 2026-12-08 at the owner's request ("Implement the RFC"); the
[import record](assets/discuss-absorbs-threads-v1.LIVE_IMPORT.md) keeps the
draft as written. The [plan](plans/discuss-absorbs-threads-v1/MILESTONES.md)
has one milestone per stage, each ending in an owner look:

1. [One page](../issues/60-done/BPR-2576-one-page-discuss-with-list-and-cards-layouts.md)
2. [One bar](../issues/60-done/BPR-2577-one-bar-quick-filters-filters-menu-and-carry-over.md)
3. [Every filter in both layouts](../issues/60-done/BPR-2578-every-filter-in-both-layouts.md),
   then [closeout](../issues/30-in-progress/BPR-2579-close-rfc-0146.md)

The owner amendments of 2026-12-09 added [One Discuss bar in Tree and
Cards](../issues/60-done/BPR-2598-one-discuss-bar-in-tree-and-cards.md),
first filed from a misreading as one bar in Overview and Author.
