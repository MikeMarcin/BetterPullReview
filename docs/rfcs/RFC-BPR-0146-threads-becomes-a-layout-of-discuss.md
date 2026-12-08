---
id: "RFC-BPR-0146"
title: "Threads becomes a layout of Discuss: one page, one bar, two layouts"
status: "In Progress"
metadata: {"origin": {"date": "2026-12-07", "channel": "owner chat", "imported": "2026-12-08 from the discuss-absorbs-threads-v1 draft, where it was RFC-DRAFT-0031 r9"}, "authoring": "author-rfc; frontend-design:frontend-design loaded for the header mockup", "observed_at": "6aed7acd3", "baseline": "fbe8fae301394779ac5e6cf92645ca492f48cd00", "mockup": "docs/design/discuss-absorbs-threads-v1/index.html", "milestone_plan": {"id": "discuss-absorbs-threads-v1", "path": "docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"}, "amends": ["RFC-BPR-0028 Modalities and AC-03", "RFC-BPR-0052 document-tab paragraph and AC-06", "docs/ux/workbench-specification.md"], "owner_questions": "Q1, Q2, Q4, Q5, Q6, Q9 and Q10 answered by the owner; Q3, Q7 and Q8 left to the author and decided; none open"}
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

- **List**: the rows of today's Threads page, unchanged in what a row
  draws.
- **Cards**: today's Discuss, unchanged in what a card draws and does.

Both layouts sit under one bar and show the same conversations: one filter
state, one search, one selection. The strip reads Overview ⌘1, Review ⌘2,
Discuss ⌘3, and Author ⌘4 where offered.

Both existing widgets stay (`conversation_finder` and
`conversation_cards_view`). The page, the bar, the filter state and the
modality are what merge.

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
   and the **List | Cards** switch.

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
| Find a thread | Conversations with a matching post, file, person or line. In Cards the list narrows as it does in List. |
| Only new, Replies to you, Threads you're in | As Discuss decides them today (`timeline_filters`, `decide_replies_to_me`). |
| Hide resolved | No resolved thread, in either layout. Cards still folds a file's resolved threads while it is off. |
| Hide bots | One predicate, `core::bots_alone` over `author_is_bot`. List leaves the conversation out. Cards folds each run to one row that says how many and opens on a press. |
| Label, Show | As today's Threads page decides them. In Cards, a draft or local comment is a one-line note in its file's place, labelled as its row is; pressing it goes where its row goes. |
| File | One file's conversations, or Not on a file. Replaces Only this file and its chooser. |

Rules both pages already keep carry over to both layouts: my drafts and local
comments are never hidden by Hide bots, and a thread holding my unsent reply
stays listed.

### Selection, and reading one thread in List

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
| ⌘J while Discuss shows | Switches layout, as the List \| Cards switch does: the selection kept in view, the keyboard in the list, and the layout remembered. |
| ⌘J elsewhere | Overview or Review: List with the search focused, for a look that does not change the remembered layout. Esc on an empty search returns to the modality it was pressed in. ⌘J again is the switch, to Cards, and remembers it. |
| ⌥⌘3, Show in Discuss | From Review: opens Discuss on that thread in the remembered layout. My draft still opens in the composer. |
| Space, ⇧↩ or the row's arrow, in List | Opens or closes that thread under its row. |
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
List.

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
  opens Discuss in List. Every other profile, new or carried over, starts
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
   to you, Threads you're in and File in List.

### Amendments to adopted text

Adoption replaces these; this draft leaves them untouched.

| Source at `6aed7acd3` | Change |
|---|---|
| RFC-BPR-0028, Modalities paragraph (lines 186-197) and AC-03's amendments (lines 339-345) | Three modalities and Author: Overview ⌘1, Review ⌘2, Discuss ⌘3, Author ⌘4. ⌘J opens Discuss's List, and switches List and Cards in Discuss. A dated amendment, as [[BPR-1341]]'s was. |
| RFC-BPR-0052, document-tab paragraph (line 221) and AC-06 | "Threads" becomes "Discuss in either layout": no tab, the window's comparison underneath. |
| `docs/ux/workbench-specification.md`: the title-row diagram (line 39), Modalities, Threads beside Discuss, Hide bot threads, Open in Discuss from Threads (replaced by reading a thread under its row), Show in Discuss and back, and the shortcut table (lines 1966-1973) | Rewritten to this RFC. |
| `core::filter_view::threads`, `view_filter_choice::FoldBots` and `HideBots` ([[BPR-1844]], [[BPR-2492]], [[BPR-2504]]) | As under The core. |
| Settings › Reviews & queue, in the specification and the settings schema | Gains Quick filters. |
| Author on Command-5: RFC-BPR-0112 (line 34), RFC-BPR-0133 (line 85), `author_mode.hpp:66-67` | Author is on Command-4. |

Closed cards ([[BPR-1293]], [[BPR-1341]], [[BPR-1356]], [[BPR-1581]],
[[BPR-1586]], [[BPR-2504]]) keep their text.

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
  owner, 2026-12-08, verbatim: "One at a time".
- **Q10. When holding the row and one at a time cannot both be had.** Near
  the top of the list, and in a list that fits its page, closing the thread
  above would move the row pressed. Answered by the owner, 2026-12-08,
  verbatim: "Can't we just create temporary extra empty space for the scroll
  that ratchets down?" So both hold, as The row pressed does not move
  describes. The drafts before r9 proposed that the thread above stay open
  there; that is withdrawn.

## Acceptance criteria

- **AC01:** The strip and the View menu offer no Threads modality; Discuss offers
  List and Cards, and a restored or stored Threads modality opens Discuss in
  List.
- **AC02:** On `conversations-v1` and `bot-threads-v1`, with any combination
  of the bar's filters, List and Cards list the same conversations, save the
  bot runs Cards folds and says it folds.
- **AC03:** Switching layout keeps the selected conversation and post, in
  view, and the keyboard in the list.
- **AC04:** ⌘J from Overview and Review opens List with the search
  focused, and Esc on an empty search returns to the modality it came from,
  the remembered layout unchanged; ⌘J while Discuss shows switches between
  List and Cards as AC03 and AC13 say (owner amendment, 2026-12-08).
- **AC05:** In List, Return opens the thread in Review; Space, Shift+Return
  and the row's arrow open that thread under its row with the layout still
  List and every other thread still a row, closing any thread that was open,
  and Reply and Resolve work there;
  no control on a row changes the layout; ⌥⌘4 and Show in Threads are gone
  and each key in the shortcut table is bound once.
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
- **AC12:** For a pointer press and for Space, with another thread open
  above and room to scroll, above and no room to scroll, below, and at the
  end of the list: the row acted on is at the same place on screen after as
  before, to within one pixel, nothing but the list has scrolled, and at
  most one thread is open. Where there was no room to scroll, scrolling the
  list down then shrinks the space above the first row by what was scrolled
  with no row moving until it is gone, and scrolling back up does not bring
  it back.
- **AC13:** ⌘J while Discuss shows switches between List and Cards and
  is remembered as the layout, and ⌘3 opens Discuss in the remembered layout
  and does not switch it (owner amendment, 2026-12-08; it was ⌘3 that
  switched); ⌘4 enters Author where it is offered and does nothing where it
  is not; ⌘5 is unbound.
- **AC14:** A fresh profile, and a profile carried over from a build with
  two pages, open Discuss in Cards until the reviewer switches.

## Delivery

Imported 2026-12-08 at the owner's request ("Implement the RFC"); the
[import record](assets/discuss-absorbs-threads-v1.LIVE_IMPORT.md) keeps the
draft as written. The [plan](plans/discuss-absorbs-threads-v1/MILESTONES.md)
has one milestone per stage, each ending in an owner look:

1. [One page](../issues/40-parked/BPR-2576-one-page-discuss-with-list-and-cards-layouts.md)
2. [One bar](../issues/10-backlog/BPR-2577-one-bar-quick-filters-filters-menu-and-carry-over.md)
3. [Every filter in both layouts](../issues/10-backlog/BPR-2578-every-filter-in-both-layouts.md),
   then [closeout](../issues/10-backlog/BPR-2579-close-rfc-0146.md)
