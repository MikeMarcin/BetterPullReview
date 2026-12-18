# Workbench Specification

Review Cycles were retired on 2026-11-20 ([[BPR-2308]]): there is no Open
Project…, no Home Review Cycles section and no local cycle page. Passages
below that still mention them record how a rule was first written for both
surfaces; the rule now holds for pull requests and local drafts.

## The daily-workbench redesign

The daily-workbench design registered on 2026-09-04 is implemented and closed
for the scopes reconciled under RFC-BPR-0028:
[Settings and direct sign-in](../rfcs/RFC-BPR-0018-robust-settings-center.md),
[BPR profiles and independent windows](../rfcs/RFC-BPR-0024-bpr-profiles-multiple-windows.md),
[review drawers and navigation](../rfcs/RFC-BPR-0025-review-workspace-navigation-browser-tabs.md)
(document tabs are implemented by
[RFC-BPR-0052](../rfcs/RFC-BPR-0052-review-workbench-scaffolding.md)),
and [personal Home and PR URL navigation](../rfcs/RFC-BPR-0026-personal-review-home-pr-url-navigation.md).
Their entry and closeout cards, [[BPR-0592]] through [[BPR-0599]], are Done.
Home, the Accounts & hosts card page, the empty desktop and Settings › Profiles
are a later revision of those surfaces and are described as they behave
(RFC-BPR-0032, RFC-BPR-0033, RFC-BPR-0034). The list on Home shows exactly what
the queue projection supplies; personal discovery fills it with the viewer's
authored and directly requested pull requests of the saved repositories
([[BPR-0988]]–[[BPR-0990]]).

## Architectural interaction contract

- Navigation, epoch selection, current file/change, command legality, and review semantics are functional-core state and policy.
- GitHub/Git/ledger/diff observations and background work are supplied by the application host.
- The main window, drawers, toolbars, actions, Qt models, focus, splitters, scrolling, painting, and accessibility are Qt-presentation-adapter responsibilities.
- Every user gesture becomes a semantic intent, and every bounded state change reaches Qt as an incremental projection or delta. No workbench widget directly calls an effectful service.
- Epoch rows and comparison endpoints use stable authority, catalog-incarnation,
  and anchor IDs. Qt never derives an epoch cause, resolves an alias, checks
  object residency, opens a cache, or infers a fallback.

## Primary layout

```text
┌ Title row: Home | Repositories | Files | name ↗ ······ Overview Review Discuss (Author) | Refresh | Comments (n) | Hide drawers | Account | Settings ┐
├ Review bar: ▸ Updates  Comparing …, dates ▾ | File 3 of 40 « » | Changes 3 of 11 ‹ › | progress ▾ │ ◫ ⇄ ···· (● Review · 2 pending │ Finish review) Compose review | Comment ┤
├ Updates line, while open: the timeline, full width ┤
├──────── file drawer ────────┬──────── comparison workbench ────────┬──── conversation drawer ────┤
│ filters and review map       │ natural-layout panes + DiffLinkMap      │ tabs: Comments | Notes      │
│                              │ one shared vertical scrollbar          │                              │
│                              ├ Line details: current line, base/head ┤                              │
└──────────────────────────────┴────────────────────────────────────────┴──────────────────────────────┘
```

[RFC-BPR-0052](../rfcs/RFC-BPR-0052-review-workbench-scaffolding.md)'s
chrome is built in part ([[BPR-1129]], [[BPR-1130]]). Above the comparison sit,
in order, the title row, the review bar and, while it is open, the Updates
line's timeline, with no scroll area and no separate title bar. The **title row** carries the window, the pull
request and the modality: Home, the repositories and files toggles and the pull
request's name at its left; the modality at its right beside refresh, the
comments toggle (which carries the current file's count of threads with new
comments), the
hide-drawers icon, account and settings; on Windows the application menu and
the caption buttons. Its first control starts after one named per-platform
inset ([[BPR-1596]]): the 78 points macOS's window buttons take, and nothing
on Windows and Linux, where the row starts at the window's edge (on Windows
with the application menu, whose glyph is repainted in each theme's ink so it
never reads as an empty gap before Home).

**Open on GitHub** ([[BPR-1338]], the owner, 2026-10-08: "I think an open in
browser button next to the pr title would be nice", and "Open in GitHub from
the home page on a pr would also be useful"). A small borderless icon button
sits right after the pull request's name, tooltip "Open on GitHub (⇧⌘O)"
(Ctrl+Shift+O off macOS). It is the window's Open on GitHub action, also first
on the Pull Request menu. It is shown only while an accepted GitHub pull
request's name is, never for a local cycle, so nothing in the row reads as
disabled. On Home the same action and key act on the row the keyboard is in;
each queue row shows the icon on hover and while it is current in a focused
list, in a column the row keeps for it, and its right-click menu holds the
action, as does a Recently viewed row's. A gesture names a pull request,
never an address: the application host admits it against the window's current
publication, or the accepted session's host and account, and builds the
canonical page from the accepted hostname, owner, repository and number. The
system browser opener still refuses anything but an absolute HTTP(S) address
with a host and no userinfo.

Accepted content settles the name, browser button and their width allocation
from the current publication at the existing window width ([[BPR-1418]]).
This includes first acceptance after a loading surface, replacement,
republication and clear; neither a resize nor a Home round trip is required.
A content update that preserves navigation keeps Home, the chosen modality
and selected file; a retained local cycle keeps its own name without the button.

**Window title** ([[BPR-1864]], the owner, 2026-11-04: "Window title in the
dock on Mac id like to see the open PR if there is one rather than the app
name and the profile"). macOS hides the title bar, but the window's title is
what the Dock's window list, the Window menu and Mission Control name it by,
as do the Windows and Linux taskbars. While a pull request is in front of the
window, accepted or already named by GitHub's first answer, the title names
it: number, title, repository, "#188875 Add the Flow Control panel —
MikeMarcin/BPR-Test". The number leads because it is short and tells windows
apart in a narrow menu; a title longer than 48 characters is shortened at a
word with "…", so the repository is never what is cut. The profile follows
("— Work profile") only when more than one profile exists. Home, a local
cycle in front of the review, and a window with nothing open keep "BetterPullReview —
Work profile" (with "Reading without signing in" before the profile while
signed out in public preview). A window shows one pull request, so the
document tabs, all files of it, never change the title. The title follows a
Home round trip, a retitle arriving with a refresh, a close and a profile
added or removed. The core words it (`core::window_title`); the window sets
it and its accessible name. No proxy icon or represented file is set: a pull
request is not a local file and the title bar that would carry one is hidden.

**Modalities** ([[BPR-1295]], owner direction 2026-10-06; RFC-BPR-0146,
2026-12-08). The modalities are Overview, Review and Discuss, on `Ctrl+1` to
`Ctrl+3` (⌘1 to ⌘3), set per modality rather than by position, and Author on
`Ctrl+4` (⌘4) where it is offered (RFC-BPR-0112; ⌘5 until RFC-BPR-0146, and
⌘5 is now unbound). Threads, the fourth modality on ⌘4 from [[BPR-1293]] until
RFC-BPR-0146, is Discuss's Tree layout. The strip reads in its keys' order:
Overview, Review, Discuss, and Author where offered. A stored or restored
Threads modality (a restored window, "Last used") opens Discuss in Tree. Read is merged into Review: every path that entered
Read (an Overview file row, Open in Review, Resume, a link to a file, a tour)
enters Review. Review remembers the drawer arrangement it last
had in the window, hidden drawers included, and applies its preset (Files and
Comments open, Repositories as they were) only on the window's first entry and
when ⌘2 is pressed while already in Review (the strip's Review button is the
same gesture). Entering Review any other way, while it shows, changes nothing.
"Continue review enters" is gone from Settings, and "A pull request opens in"
offers Overview, Review, Last used and Author, a stored Read opening in Review.
Loading a pull request never switches to Author by itself, the viewer's own
draft included ([[BPR-2689]]; the owner, 2026-12-18: "It's fairly disruptive
when I'm trying to look at the overview"): it opens as the setting says, and
Author opens the viewer's own pull request in Author, anyone else's on
Overview. Last used never names Author. A local draft still opens in Author,
the mode it is shown for, and the explicit ways into Author (⌘4, Open tour,
the Feedback report) are unchanged. The
Overview has no Start review or Continue review button (RFC-BPR-0085 D1, owner
2026-10-17: "Start review is probably unnecessary now that the Review tab is so
convenient"): the first entry into Review (⌘2 or the Review segment) from the
Overview of a pull request the reviewer has not started (nothing read, no
earlier review) selects the first unseen change's file, as the button did;
later entries, a started review's restored reading place, a link and a file row
the reviewer opens are never replaced.

**Discuss: one page, Tree and Cards** (RFC-BPR-0146; the owner, 2026-12-07:
"Should we merge threads into discuss? ... perhaps threads is just better as a
view toggle within discuss instead of a full on modality"). Discuss is the one
page for the whole pull request's conversation. It has two layouts under one
bar, with one filter state, one search and one selection:

- **Tree**: every conversation as a tree on rails, one line per post, grouped
  by file. It is the page that was Threads ([[BPR-1293]], built as
  Conversations and renamed Threads by [[BPR-1341]]); the switch first named
  it List.
- **Cards**: the page that was Discuss, whose open card draws its thread as
  the same tree, larger, each post in full.

The switch at the bar's right end reads **Tree | Cards**. ⌘3 or the Discuss
segment opens Discuss in the layout this window used last, and does nothing
while Discuss shows. ⌘J while Discuss shows switches the layout as the switch
does: the selected conversation and post stay selected and in view, the
keyboard stays in the list, and the layout is remembered for the profile with
Discuss's filters ([[BPR-1844]]'s rules: taken when a window opens a pull
request, never pushed into an open window). A fresh profile, and one carried
over from a build with two pages, opens Cards (the owner, 2026-12-08: "I think
cards is the better default"). ⌘J from Overview or Review opens Tree with Find
a thread focused, as a look that changes no remembered layout; Esc on an empty
search ends the look and returns to the modality it was pressed in, and ⌘J
during it switches to Cards and remembers that. Until the owner's amendment of
2026-12-08 ("Let's get rid of cmd3 as toggle and just have cmdj toggle") ⌘3
switched layout. Both layouts hide the drawers and disable ⌘B, as Threads and
Discuss each did, and Review comes back with the arrangement it last had.

Every entry that landed in Discuss (an Overview count, Replies to you, the
Status drawer's new-comments line, a `#pullrequestreview-` link, Compose
review, Maximize, Next new comment) lands in Cards; every entry that landed in
Threads (the draft roster's rows, Show All, Draft or Local of mine, the
Overview's new-threads link) lands in Tree. ⌥⌘4 and every Show in Threads item
are removed.

**Words.** The Comments drawer and its "Comments (n)" toggle keep their names.
Every other visible or accessible word for a review thread says thread
([[BPR-1355]]): the drawer's list and its column header ("Threads"), Discuss's
counts and file scope, the Overview's counts, chips and Label key, Settings'
Overview counts help, the queue's attention reason and the tour CLI's count
summary. Internal names, persisted keys, fixture names and GitHub API terms
keep `conversation` (and `threads` where a stored value or setting key already
says it), and the Agent tab's conversations (agent chats) are a different
thing. The Discuss segment's tooltip names both keys ("Read and answer the
pull request's threads, as a Tree or as Cards (⌘3; ⌘J switches layout, and
finds a thread from elsewhere)."); every other segment's tooltip names its key
too ("Read the pull request overview, with every drawer closed (⌘1).",
[[BPR-1324]]), so a segment that has dropped the key beside its name still
offers it. The segments drop those keys below 1100 points wide, and on Windows
below 1300, where the title row also holds the menu control and the caption
buttons: the whole pull request name, title included, fits at 1280 on every
platform.

**The tree** (owner amendment, 2026-12-08, accepting the mockup
[discuss-tree-rails-v1](../design/discuss-tree-rails-v1/index.html): "Okay
good i accept this lets build it"). A thread's first comment is its line: its
line number, author, label, first words, "N posts · N new" with a caret, the
new post's dot and the post's age; every other post has its own line under it
while the thread is open. A post's replies hang as leaves off its rail, which
runs down its avatar's column, each joined by a rounded elbow; a straight run
of single replies hangs off the rail of the post it started from, one step in
rather than one per reply. The core shapes the lines
(`core::shape_discuss_tree`); Qt draws and hit-tests them
(`discuss_tree_paint`), in Tree and in Cards' open card. There is no
selection fill: the line under the pointer has a quiet ground, and the keys
show where they are by a two-pixel ring only while they move. Hovering a post
rings its avatar and every avatar back to the first comment and lights the
rails between them as one line. A press on a rail folds the post it comes
from, leaving one elbow down a bead with a plus that says "N replies, N new";
a press on that stub, or on the rail or elbow that leads to it, unfolds them.
In Tree the first comment's rail closes the thread; in Cards it folds the
replies. A closed thread shows the same "⊕ N replies" stub under its line, and
a press on it or on its rail opens the thread.

- **Every thread starts open**, in both layouts, when Discuss is first shown
  and when a thread arrives (owner amendment, 2026-12-09: "I think both modes
  need expand all collapse all button and need to start expanded"). Which
  threads are open is one rule for both layouts (`core::discuss_expansion`):
  all open or all closed, and the threads the reviewer turned the other way
  since. **Collapse all** and **Expand all**, Overview's two double-chevron
  icons and the same control as Overview's folders (`expansion_buttons`),
  act on both layouts; each is enabled when it would change something
  (`core::offer_discuss_expansion`). Cards has any number of cards open; the
  card the reviewer last chose is the current one, and the keys, Reply,
  editing and the arrival mark are its. A card opened by Expand all is not
  marked read; choosing it is.
- **A line reads whole.** A post's name keeps its natural width; only the
  first words are cut, and the name only when the line has no room for
  anything else. On a Tree line the label is its Conventional Comments mark
  (`paint_feedback_mark`, 16 px in the label's colour), with the label's word
  in its tooltip and accessible name; Cards keeps the word.
- **A file is a heading**: a band across the reading column with a rule above
  it, the file's name in the strong weight a size up, its folder and how many
  threads it holds, with space above it (`discuss_page::paint_file_band`).
  Comments not on a file stand last, under **Not on a file**.
- **Keys.** ↑ and ↓ move post by post, through every open thread, and step
  over a closed thread as one line; ← goes to the post answered (on the first
  post it closes the thread), → opens a closed thread or goes to its first
  reply. In Tree Space and ⇧↩ open or close the post under its line, and
  Return opens it in Review. In Cards Space opens or closes the current card,
  every time, from wherever the keyboard is in Cards outside a field being
  typed in or a button, and Return opens the current post's thread in Review
  (owner amendment, 2026-12-09). One rule decides both layouts' moves
  (`core::step_discuss_cursor`).
- **Next file and Previous file stay in Discuss** and step through the files
  it lists, in its order: with Only this file on, the file chosen becomes the
  next or previous file; otherwise the list brings that file's heading to its
  top, and in Tree the keys go to it. File N of M counts those files while
  Discuss shows; Review's file does not change (`core::step_discuss_file`).
- **Opening never walks the list.** Opening or closing a post, a thread or a
  fold leaves the line acted on where it was when the list can scroll; when it
  cannot, the list moves up, and no space is made above the first line
  (`core::keep_list_row`). Space under the last line is kept while the line
  acted on needs it.
- **Accessibility.** Each line's name says its level, whether its thread is
  open, a post's reply count and whether it is folded; a fold stub says how
  many replies it holds; opening, folding, Expand all and Collapse all are
  announced.

**Hide bots** ([[BPR-2504]], the owner, 2026-12-04: "In the threads view, I
would like to be able to hide bot threads with no human comments as a filter
option."; [[BPR-2171]]'s Fold bots; one filter since RFC-BPR-0146 (Q2, the
owner, 2026-12-08: "fold to one row I guess is fine")). One filter on
Discuss's bar, with its word. On, Tree leaves out every thread whose every
post is a bot's (a single post by anyone else keeps the thread), and Cards
folds each run of bot comments to one row that says how many and opens on a
press; its tooltip says both. A bot is one predicate for both layouts:
the core's `author_is_bot`, a GitHub App's account (`<name>[bot]`) unless this
repository marks the author otherwise, and `bots_alone` asks it of every post.
A post whose author GitHub no longer names (a deleted account, shown as ghost)
is not a bot's, so a bot's thread a deleted account answered stays. Its
accessible description says what a bot is. Drafts and Local comments are mine
and never hidden by it, and a thread holding my unsent reply stays listed. It
is remembered for the next pull request with Discuss's other filters
([[BPR-1844]]), as one stored choice that writes both of the older builds'
bits, so a build with a Threads page reads it as Fold bots in Discuss; a fresh
profile shows bots. The fixture `bot-threads-v1` holds a pull request with
bot-only, answered and human threads, and comments not on a file by a person
and by a bot.

**Reading a post in Tree** (RFC-BPR-0146, owner amendments of 2026-12-08;
it replaces [[BPR-1356]]'s Open in Discuss from Threads). One click on a post's
line, Space or Shift+Return (keypad Enter too) opens that post under its line,
with its words and **Reply**, **Quote**, **Resolve** and **Open in Review**;
the same gesture closes it, and opening another closes the first: one post is
open under its line at a time. The layout stays Tree. Reply and Quote write
the reply in Cards, at the foot of its thread, Quote with the post quoted:
they are the only controls on a line that change the layout. A double click or
Return opens the post in Review ([[BPR-1582]]: a single click does not
navigate). A comment not on a file has no place in Review, so Return opens it
under its line. My draft and my Local comment do not open here: they are
written beside their line, and Return goes there. A post opened this way is
marked read as opening its card in Cards marks it. The row's Discuss pill and
Open in Discuss ([[BPR-1356]]) are removed.

A right click on a line, or the menu key or Shift+F10 on the cursor's line,
opens the line menu: **Open in Review** (the default, drawn bold, ↩) and
**Open Post** or **Open Thread** (⇧↩; Close when it is open), then, on my
draft or Local comment, **Make Draft** or **Keep Local**; then **Mark as Read**
for a conversation with new posts or **Mark as Unread** for a read one: Mark
as Read is the card's Mark read, and Mark as Unread is the core's
`mark_conversation_unread`, which moves the seen cursor back so the latest
post someone else wrote is new again (a thread whose every post is mine
offers it disabled). The list selects one line at a time. The finder reads
those keys itself; the menu's shortcuts are bound to the menu and never act
from the window, and no window command holds them. In the search, the menu key
and Shift+F10 keep the field's own menu.

The core routes every move between Review and Discuss
(`route_workbench_thread`): the window reports the destination asked for and
the layout, whether the target is my draft, and which of Discuss's filters
would hide the thread (File scope on another file, Only new on a thread with
nothing new, Hide resolved on a resolved thread, an Overview count's list that
leaves it out, Replies to you on a thread with no reply to me that waits,
Threads you're in on a thread I never posted in). Discuss turns off exactly
those and no other, and its notice says so: "To show this thread, Discuss
turned off File scope, Only new and Hide resolved." The notice goes when the
reviewer changes a filter or picks again, and it stands in both layouts.

[[BPR-1601]] adds pull-request comments and review summaries under a final
**Not on a file** group in Tree (Threads when it was built), with their new count. These posts carry the
same new markers and Mark read/unread actions in Discuss. The Status drawer's
**N new comments in the conversation** line opens Discuss when pressed
([[BPR-2314]]: the line is the action, with no Go to them beside it) and
disappears when the count reaches zero. Next new comment (⌥N on macOS)
visits file threads first, then pathless posts in Discuss order, widening
Discuss's file scope when needed. Open in Review is unavailable for a pathless post.

**Replies to me that still wait** (owner, 2026-12-01: "I should be able to
click on '1 reply to you' in the overview to see the replies to me in discuss?
Although more useful would be unread, unresolved, and unresponded to (by me)
replies to me."). A reply to me waits while three things hold: I have not read
it, its thread is not resolved, and I have not answered it (no post of mine
follows it in the thread). It is to me when I wrote in the thread before it, or
when it mentions me as GitHub links a mention; a pull request comment or a
review summary that mentions me is one too. An outdated thread counts as any
other. The core decides this per conversation (`decide_replies_to_me`), and
the Status drawer and Discuss both show that one decision:

- The Status drawer's Needs attention ends with **N new replies to you**, and
  under it who wrote them ("From jiayin and tbutler"), led by "In 5 threads,"
  when a thread holds several. The row is the action, as the conflicts row is:
  a press, Return or Space opens Discuss on the whole pull request with
  **Replies to you** on, the list holding the keyboard and no thread opened,
  so arriving reads nothing. With none waiting there is no row.
- Discuss's bar has the filter **Replies to you**, a quick filter on a fresh
  profile, with the same count in blue. On, Discuss lists only the conversations holding such a reply;
  the open thread is kept while it is read, as with Only new. Up, Down and next
  new comment move among what is listed, and next new comment leaves the chip
  on. A press of it is remembered for the next pull request, as Only new and
  Hide resolved are ([[BPR-2494]]); the Overview's replies row turning it on
  is not. Clear filters and an Overview count's drill-down turn it off.
- Reading a reply, answering it or resolving its thread takes it out of the
  count and, once the thread is closed, out of the list, without a refresh.
  With the chip on and nothing left the list says "No new replies to you.
  Clear filters to show every thread."

**Threads you're in** ([[BPR-2471]]; owner, 2026-12-02: "more commonly what I
want to see is all threads i commented on, even if there are no new replies
sometimes my comments get outdated because people make changes without
posting replies and those are hard to find. Or sometimes I can't recall if I
have open questions that havent been addressed."). A conversation is mine when
I posted in it: a thread I started or replied in, a pull request comment or a
review summary of mine. Read or not, answered or not, outdated or not; whether
it is resolved is Hide resolved's to say, so the two are separate controls
that combine. A mention alone does not make a thread mine, nor does a draft or
a comment of a review still pending on GitHub: none of them is posted. The core
decides (`decide_posted_in`).

- Discuss's bar has the filter **Threads you're in**, a person's head and
  shoulders and its words, a quick filter on a fresh profile. It
  carries no count; its accessible description says how many threads are mine
  and how many of them are not resolved. On, Discuss lists only my
  conversations, and none of them folds (a resolved one is listed under its
  file rather than counted on the file's row, and a bot's thread I answered
  is not folded with the bots), so Hide resolved alone decides whether a
  resolved one shows. The open thread is kept, as with every filter.
- With Only new, Hide resolved or Replies to you it narrows further: each
  must hold. Next new comment walks the new threads among mine and leaves it
  on. The Overview's replies-to-you row turns it off, since a reply that
  mentions me may wait where I never posted.
- A press of it is remembered for the next pull request, as Only new and Hide
  resolved are ([[BPR-2494]]). Clear filters, an Overview count's
  drill-down and a thread asked for that it would hide turn it off; the last
  says so ("To show this thread, Discuss turned off Threads you're in.").
- Emptied, the list says why: "You have not commented in any thread here.",
  "Every thread you're in is resolved. Turn off Hide resolved to show them."
  or "Nothing new in the threads you're in."

[[BPR-1667]] distinguishes an empty overall review comment from that review's
file comments. Approved and Commented summaries without prose say “No overall
review comment.” When file comments exist, the notice states how many are linked
below; each link names its file and opens that exact comment in Review. Inline
comments and PR comments with actual empty bodies retain their explicit empty
state.

[[BPR-1668]] opens a New-badged Discuss card and requests Mark read for that
conversation. Pointer activation, Return, Space and next-new navigation use the
same path. The badge clears when the existing ledger reports a durable read;
selection alone, passive refresh and unrelated cards do not advance a read
cursor. The private result survives restart.

**Mark all as read** ([[BPR-1699]], the owner, 2026-10-21: "We have
some automated review bots that are very spammy on reviews. I think I want
the ability to Mark all comments as read and Mark all comments from a
particular user as read."). The Pull Request menu's **Mark All Comments as
Read** reads every comment on the open pull request: file threads,
pull-request comments and review summaries. It is offered while anything is
new. **Mark all from coderabbitai[bot] as read** reads one author's comments,
named by the login as GitHub writes it (an app's with its `[bot]`; logins
compare without case, and `name` and `name[bot]` are two accounts). A
thread's menu (More, a right click, the menu key, Shift+F10) offers it for
the author of the thread's first post, a post's body menu for that post's
author, and Tree's line menu, as **Mark All from coderabbitai[bot] as Read**,
for the post under the pointer or else the thread's first post. My own posts
are never new, so nothing offers me. Each is offered disabled, its tooltip
saying why, until the read state is known or while nothing that author wrote
is new; enabled, its tooltip counts that author's new comments. The core
decides (`core::mark_conversations_read`) over every conversation at once,
against the stored receipts, and the ledger host commits the receipts it
changes in one transaction: all are read or none are. The counts, the
badges, the Status drawer's lines, Next new comment and the actions
themselves follow the committed state at once; the status bar then says what
was marked ("Marked 12 comments from coderabbitai[bot] as read."). A refused
change marks nothing and says so: "Your read state could not be saved, so no
comment was marked read. Try again." Read is a cursor through each
conversation, so one author's mark never passes a newer post by someone else
that I have not read: in a thread where a person answered the bot, the
answer stays new, and so does any later post of the bot's there, which the
status bar counts ("2 more stay new: they follow a reply from someone else
that you have not read."). The mark is of the comments shown now; whatever
the author posts later is new as usual, and nothing is muted. Read state is
private to the profile's review ledger: nothing reaches GitHub.


As built ([[BPR-1293]], RFC-BPR-0146): Tree is `conversation_finder`, which
reads the forest the Comments drawer reads, the ledger's read state and
[[BPR-1087]]'s label lists. Which conversations Discuss lists is one rule for
both layouts, `core::discuss_lists` over the bar's filters; the words, a
label's members and the Within set stay facts the host decides, and Cards
reads Tree's current list while Tree is hidden. A conversation's label is its
root's, as the Overview's chips count it; the label menu counts the
conversations on a file, and a post carrying the chosen label is ringed in its
tint while the others fade. Typing in Tree goes to Find a thread, and Up from
the first line returns to it. The search, the filters, the open threads and
the cursor are kept in the window, in memory only. Return on a post waits for
its file's comparison before it opens the thread in Review, so the drawer's
notes are that file's; the post is then brought into view once the code has
settled. Three entries land in Review the same way: a `#discussion_r<id>`
link the read identified, the reveal of an inline comment just published
(Review stays, the thread open at the published post), and Previous or Next
defect for a thread the drawer does not hold. A `#pullrequestreview-` link, an
older-pair tab's Show them and the review page's preflight rows land where
they did.

**Open in Review from Discuss** ([[BPR-1383]], [[BPR-1384]], owner request,
2026-10-10). An open thread has an explicit **Open in Review** button, with
its filename:line beside it and the full path in the tooltip and accessible
name. The same action is in the collapsed or open thread's context menu.
It enters Review on the thread's file, opens the Comments
drawer and selects its Comments tab. The exact thread opens at its first post
beside the source line once that file's comparison is ready, using the same
pending pick as Return in Tree. This also works when the Comments drawer was closed,
Notes was selected, or a different file was shown. The menu keeps PR-wide
comments disabled with their explanation; since [[BPR-1581]] a thread on a
file with no current line opens among its file's unplaced threads.
Right-clicking an individual comment or reply body, or opening its keyboard
context menu, also offers **Open in Review** in rendered and source view.
That gesture selects the exact post that was clicked, including a reply,
rather than the first post. Its disabled action explains a missing current
code anchor; draft bodies do not offer it. Review's own body menu stays the
native reader menu.

**Show in Discuss, and back** ([[BPR-1581]], the owner, 2026-10-17: "Why
can't I go from a selected comment in Review to see it in Discuss easily?").
Beside the code a thread's menu (More, a right click on its note or open card,
the menu key, Shift+F10) offers **Show in Discuss** after Show line; a post's
own body menu offers it for that post (the native menu, extended); the code's
menu on a line with a thread offers it after Open thread, showing its key; and
my draft's note offers it too. **Show Thread in Discuss** (`Ctrl+Alt+3`, ⌥⌘3,
beside ⌘3) and **Show Thread in Review** (`Ctrl+Alt+2`, ⌥⌘2, beside ⌘2) are
View menu items for the selected thread: with the keyboard in the code, the
selected line's thread; otherwise the open thread at its picked post, then
the drawer's current thread at its selected post, then the selected line's
(`core::choose_workbench_thread_target`). Both step aside while the keyboard
types, since Ctrl+Alt is AltGr on Windows. Every move between Review and
Discuss goes through the one route (`core::route_workbench_thread`, with
the gesture's origin): the thread opens at the post, selected, in view and
holding the keyboard, Discuss's hiding filters turned off and said as above.
On arrival the post's amber wash is drawn stronger with an amber ring, held
for 0.7 seconds, then dissolves over 0.65 seconds to the pick's resting wash:
a dissolve, not motion. An outdated thread is listed in Discuss, and its
closed card wears an **Outdated** mark ([[BPR-2493]], the owner, 2026-12-03):
the word in a hairline outline, in the secondary ink, at the right of the
author row left of the new count and the resolved check, faded with a
resolved card. Only GitHub's own outdated state (`isOutdated`) wears it
(`core::decide_thread_outdated_mark`); a thread the shown comparison cannot
place, or one on the whole file, does not. Hovering the mark says
"Outdated: this thread's line has changed since it was written", and a
thread's chip names it outdated. Open in
Review now opens it among its file's threads without a line, as Return in
Tree does, saying so in the status bar. A pull request comment or review
summary is not on a file: Review has no place for it, so its Open in Review
is disabled with that reason and ⌥⌘2 leaves Discuss where it is. Show in
Discuss opens Discuss in the remembered layout. Show in Discuss on my draft,
written or pending, opens it in Discuss's composer as Maximize does, and the
status bar says so. **Show in Threads** and **Show Thread in Threads**
(⌥⌘4, [[BPR-1586]]) were removed by RFC-BPR-0146: Tree is Discuss, so Show
in Discuss reaches it.

**Reading width** ([[BPR-1584]], the owner, 2026-10-17: "is it weird that
threads is seemingly fixed-width"; "We can make that capped width a
setting"). Threads' rows had been held to 880 pixels, the prototype's measure
for its drawer-sized frame, where its window-filling frame had none. Discuss's
Tree lines fill the page from its left edge up to the reading width. Since
[[BPR-2299]] (the owner, 2026-11-19: "I think we can just use reading with for
everything") the same width is Discuss's Cards, a centred list which had its
own Discuss column setting (680, 820 by default, 1100 or Full width; removed,
and a store that holds it loads with it ignored), and a report tab's centred
page, which had been held to 572 pixels. Settings › Review › Reading has
**Reading width**: Narrow (720 pixels), Medium (900), **Wide** (1100, the
default) and Full width, applied at once, with its own reset; until
[[BPR-2299]] the presets were 960, 1600 and 2560, which mostly never limited
anything. Its note reads "Discuss and reports stop at this width on a wide
screen. The code comparison always uses the whole window." Beside it,
**Advanced…** (the owner: "advanced can set the width per feature including
to arbitrary custom values") opens a dialog with one row each for Discuss's
Tree, Discuss's Cards and Reports (Threads and Discuss until RFC-BPR-0146):
Use Reading width (the default, naming the width it is now), Narrow, Medium,
Wide, Full width or Custom width, a width in logical pixels from 720
(Narrow's; the owner: "we probably just use narrow as the minimum") to 3840,
applied at once; Use Reading width for all takes them back, as the group's
Reset does. A settings import names them Tree width and Cards width. The core
holds the vocabulary and the rules (`core::reading_surface_limit`,
`core::reading_override_of`, which holds a width to the bounds wherever it
comes from); the profile stores the width (workbench settings schema 22, a
migrated profile reads Wide) and each surface's own (schema 36,
`reading_threads` for Tree, `reading_discuss` for Cards and `reading_reports`:
0 follows the Reading width, -1 is the whole page, a width below 720 loads as
720). It never applies to the code comparison, the Comments drawer's own
bounds, the search field or the composer's list.
**Finishing a review** ([[BPR-1816]], the owner, 2026-10-29: "Finishing a
review should take you to Home and close that review"). Once GitHub confirms a
review the reviewer submitted with Comment, Approve or Request changes, the
Finish your review sheet closes, the review closes as Close review closes it
(its drafts kept), Home shows with the Open bar focused, and the status bar
says "Review submitted. Closed the review of owner/name#N." Settings › Review
› Finishing a review has one line, **Close and go Home after**, with a box per
verdict, each ticked by default and each its own preference; an unticked
verdict returns to the pull request as before ([[BPR-1345]] v003). Request
changes has its own box rather than sharing Comment's: the three finish
buttons are three gestures, and a reviewer who asks for changes may want to
stay where one who approves does not. Nothing leaves the pull request on a
refused or unknown answer (the page keeps its summary, verdict and comments),
on a confirmation found by Check status or on reopening, or while another of
the pull request's submissions still awaits its answer.

The **review bar** is full width under it and always shown with a review: from
its left the Updates disclosure, the comparison's menu naming the comparison and its
dates, File and its position before the file arrows, Changes and its position
before the change arrows, and the **progress track** ([[BPR-1578]], the
owner's choice of 2026-10-17 after two rounds of designs): Seen, Read and
**Accept** as the steps of one control, with private progress's chevron as its
last cell, on one accent rail parted from the Changes rail by a gap. The step
the file has reached is solid in the accent, or in the acceptance green once
accepted, when Accept reads **Accepted**; steps still to come are in full ink,
and the step still to take shows the acceptance green's tick. Every step is a
toggle, as Accept always was ([[BPR-1701]], the owner, 2026-10-21: "In
the toolbar I can uncheck accepted by clicking the accepted button. I should
be able to do the same for read and seen"; this replaces BPR-1578's rule that
a step already reached does nothing). Seen and Read are checked buttons, and
a screen reader hears them as checked. Seen marks an unread file seen. On a
seen file it marks the file unseen, which clears Read too, because Read
implies Seen. Read marks a file read, which marks it seen as well, and on a read file takes
Read off and leaves the file seen. Neither touches acceptance: an accepted
file stays accepted and done when Seen or Read comes off, as revoking
acceptance leaves how far the file was read. Each step's tooltip and
accessible description say what a click does ("This file is read. Click to
mark it unread; it stays seen."). A step waits for the saved receipt before
it changes, as Accept does. The menu offers the same two inverses by name:
its Seen item reads **Mark unseen** on a seen file and its Read item **Mark
unread** on a read file. Seen still comes back by itself: a file marked
unseen stays unseen while it is shown, and the next time it is opened
(another file and back, a tab, or a return from Overview or Discuss) it is
marked seen again, as opening an unread file always is. With "when fully
seen", a window marks a file read at the end once for its material, so Read
taken off is not put back. There is no key for unchecking, as Option-A never revokes.
An excluded file rests the track, its chevron cell
carrying the excluded mark. The track's last width yield shows Seen and Read
as marks alone; their names stay in their tooltips and accessible names.
Accept is the named one-click file action, and the menu button's tooltip names
the file's state. Accept uses
the selected exact file material and becomes **Revoke acceptance** after the
saved receipt arrives. It is disabled while no comparison is selected, private
progress is unavailable, or the file is excluded. The adjacent state menu keeps
Seen, Read, acceptance and exclusion actions; use Include there before accepting
an excluded file. **Option-A** on macOS (**Alt+A** elsewhere) accepts the
current file without opening the menu ([[BPR-1515]]; the owner replaced
Command-Shift-A with it on 2026-10-15, [[BPR-1531]]). The menu and Accept
tooltip show the key. It works outside text input and never revokes an
accepted file; use Revoke acceptance explicitly. Wherever the reviewer can
type (a field, a comment, reply or note editor, an editable list, the Review
Cycle suggestion editor) the key is the editor's, so Option-A still types
`å` there. On macOS the key is the one labelled A in the current layout; a
non-Latin layout whose A key types another letter does not offer it.
Opening or seeing
a file does not accept it. Right of the track, after a rule, are the
**layout toggle** and **Go to header/source** ([[BPR-1815]], the owner,
2026-10-29: a toggle for one pane or two with a key, and Go to header/source,
on the row with Seen, Read and Accept). They are icon buttons on no rail,
presenting the View menu's One pane and Go to header/source, so the bar, the
menu and the keys are one command each and the core decides the layout. The
toggle's glyph is the layout showing, two panes parted down the middle or one
whole pane, as Hide drawers' glyph is the drawers showing; it is checked in one
pane. Its tooltip names the other layout and its key ("One pane (⌥⇧P)" or "Two
panes (⌥⇧P)") and Go to header/source's names its key ("Go to header/source
(⌥O)"); a second line says what the layout is or why the command is
unavailable. At the bar's right
are **Compose review** (Option-R, Alt+R) and **Comment**
(Option-C, Alt+C), whose tooltips name the command and its key. Comment is an
icon. With no review in progress Compose review says what it is for:
"Approve or comment…" beside its pencil, its edge in the accent and its face
the bar's own, so a reviewer new to the window finds where the whole pull
request is approved, sent back or commented on ([[BPR-1700]]; the owner,
2026-10-21: "I think the compose review button is a little too subtle when
there's not a active review"). Its accessible name is "Compose review: approve
or comment", and its tooltip names Approve, Request changes and Comment. It
only opens the review: the verdict is chosen there. While a review is in
progress the chip below leads and Compose review is its plain icon. As the
window narrows its words shorten first, to "Approve…". It shows at 1280
beside the positions; since the view controls came ([[BPR-1815]]) the
comparison's dates yield to them at 1280 and show again from 1366. "Approve…"
is the review bar's last yield, and the pencil and its edge stay after it.
Compose review carries an amber mark while a review draft is kept. Review details is
reached from the comparison's menu. Both composition commands are also in the
Pull Request menu. Compose review opens the whole-review summary in Discuss,
beside the conversations (owner's Q3 answer on [[BPR-1212]]: "A: move to
Discuss"), and Esc or Back returns to where it was opened. While a review is
in progress ([[BPR-1345]]) a chip before Compose review says "Review · N
pending", N exactly the drafts pending in it (or "Review · submitting" while a
submitted review holds them), with **Finish review**, which opens the same
summary in Discuss. Finish review is also Command+Option+Return
(`Ctrl+Alt+Return`), from anywhere in the window, while a review is in
progress and not being submitted; the chip's tooltip names the key
([[BPR-1345]] v002). Each navigation
label and its pair share a horizontal accent rail, as the progress track has
its own. File and Changes stay named
at every width and when their position is unavailable; narrow layouts shorten
only the position wording.

**Comment and Reply** ([[BPR-1133]]). Comment answers the selected review
thread when there is one (the thread the reviewer chose, or the thread on the
line they selected) and otherwise starts a comment on the current line. It
names that target wherever it is offered: its tooltip ("Comment on line 431
(⌥C)", "Reply to tbutler's thread (⌥C)"), the Pull Request menu, and the menu
its arrow opens on the review bar, which offers that plain comment alone. Labels
are chosen in the comment editor's chip, never in this menu (owner, BPR-1083
`comment-menu-v001`, 2026-10-05). [[BPR-1212]]: a new comment opens as a draft
thread in the drawer at its line, and a reply in place at the foot of its
thread, so the code stays in view; nothing is published without the draft's
explicit Publish. [[BPR-1207]] requires an admitted editable draft, or an explicit recovery for its
retained text, at the named current-head target before Comment opens. Otherwise the tooltip and
menu state why it is unavailable. A draft whose retained text is in conflict, and a comment-workshop proposal,
open in Discuss's full composer instead, which hides empty workshop panels
and inactive revision-recovery controls; refused draft text stays available
for explicit recovery. Every thread card offers **Reply**, beside the code as in
Discuss, through the one Reply path: the card's thread becomes current, its
line is selected (even when another line was), and the draft on that line
answers it. No card offers a comment that would start a second thread on the
same line.

Nothing else sits between the title row, review bar and Updates line.
Loading, preparation and unavailable-comparison words occupy the open Updates
track, or the review bar's summary when folded ([[BPR-1201]]). The track stays
34 pixels high; complete readiness words remain selectable there and available
in the summary's tooltip and accessible description. The separate readiness
and composition entry rows are gone. Home has no review bar.

**The Updates line folds** ([[BPR-1130]]). The disclosure at the bar's left,
a triangle and the word Updates, folds the timeline away and opens it again;
the View menu's **Updates Line** does the same from the keyboard, and the
disclosure itself takes focus and answers Space. The fold takes no key of its
own. Open, the timeline is one 34-pixel row across the whole window directly
under the bar; folded, it leaves no row, and the bar, which names the
comparison and its dates either way, does not move. The fold is window state
the core decides, like a drawer: a new window starts folded, each window keeps
its own choice in its own layout record (never in the profile's defaults), and
nothing folds or opens on its own: no modality, drawer or refresh changes it.
Review details still open under the bar while the line is folded. The line has
no permanent caption: its history statement ("Known updates · display order is
not push order") is its tooltip away from a node and its accessible
description. When history is incomplete or ambiguous, as RFC-BPR-0029
defines it (a cut-off or refused read, a provisional current snapshot, an
occurrence that cannot be matched, or local records alone), a mark, a ring
with an exclamation point, sits at the line's start before the track, and the
disclosure carries the same mark after its name, so a folded line still says
so; both tooltips carry the statement. The line's "pair ready" words left its
row with the caption; their sentence is the comparison menu's tooltip, and
loading or an unreadable pair uses that summary when folded and the track when open.

**The line starts with the pull request's base** ([[BPR-1557]]; the owner,
2026-10-16, on both handles stacked on the newest update: "Surely the left
side should be at whatever the PR's merge base is, no?"). Every comparison
resolution names, whatever is selected, the anchor Whole PR compares from,
from the same core function Whole PR's left side takes: today the newest live
epoch's `Branch base` (below), which follows the base when the base branch
moves or a force push rebases the branch, and is never an imported epoch's.
The line only presents it: when the base Whole PR uses changes, the line's
base changes with it. The line draws it as a solid post in the ink at the
track's start, labelled "Base", and spreads the updates over the rest, so one
update sits at the far end. The handles are solid brackets, `[` on the left
and `]` on the right, 15 pixels tall, their arms reaching round a filled span
in the accent (v002; the owner, on v001's hollow handles: "I find these
handles quite difficult to see"). The theme's accent is a selection colour
that stands only 1.2:1 to 2.1:1 off the ground in the built-in themes, so the
brackets and the span carry an outline: the accent moved towards the ink only
as far as it must to stand 4.5:1 off the ground and 3:1 off the track. On a
dark ground (Dark, High Contrast Dark) that kept the selection navy's family,
and the owner asked for "a different color so they stand out" (v003): there
the brackets are the accent's hue turned towards cyan, saturated and at full
value, at least 7:1 off the ground and the track, with a rim darker than the
ground that draws their arms; the span is that colour tinted into the ground,
a step below the brackets; the focus ring is the bright colour. Amber stays
"my last review"'s. Each
bracket stands on a ground-coloured halo, so neither the track nor a node
runs into it, and a held update's node is its bracket's stem. Under the
pointer, or while dragged, a bracket fills with its outline colour (the ink on
a dark ground) and the
pointer shows sideways arrows; with the keyboard on the line, the handle the
arrow keys move wears a ring. Whole PR puts the left bracket on the base and
the right on the newest update. An update's own base sits 18 pixels before its
node, so "Show this update alone" draws two brackets that never touch, and two
handles on one place are drawn either side of it. It is the left handle's first
stop for Left and Right and a drag; a click on it, its label or its menu's
Compare from here compares from it, and the menu copies its commit; the
right handle never takes it, and an older history page keeps it at the start.
An older update's own base, which Show this update alone compares from, keeps
its place just before that update. The tooltip names the commit and that
Whole PR compares from here, and claims nothing about how the base was
chosen; the line's accessible name says where both handles are. It is
labelled Base, not Merge base, because today it is the base GitHub records,
not a computed merge base; which base Whole PR should compare from is
[[BPR-0944]]'s decision. The core decides the places, stops and steps
(`bpr/core/update_line.hpp`); the line draws.

**Document tabs fill the comparison's header** ([[BPR-1132]]), replacing
its status row. Each tab keeps an exact file, comparison and semantic reading
position. Clicking a file or using previous/next file changes the active tab;
Cmd-click (Ctrl-click elsewhere) and **Open in New Tab** open a background tab
on the window's comparison; from Find in files the new tab becomes active,
so its result shows. **Duplicate Tab** and the strip's **+** copy and
activate the exact view. Names elide from the left, retain enough path to tell
same-named files apart, and expose the full path in the tooltip. A tab with its
own comparison carries a date pill and names the pair accessibly. When the
strip has room, tabs share it equally; at a 220-pixel minimum they scroll
sideways with the mouse wheel or trackpad. Activating a tab brings all of it
into view. The plus stays at the right outside the scrolling region and
focuses its duplicate. There is no count or overflow menu at any width.
Loading, refusal and approximate-alignment status appear beside the tabs.
That single line can elide; its tooltip and accessible description keep the
complete text. When there is no source text to read, the empty comparison also
shows the complete, wrapping explanation with text selection and Copy
([[BPR-1197]]). A successful text comparison uses the compact header alone.

The tab menu offers Duplicate, Close, Close Other Tabs, **Use the Window's
Comparison**, and **Make New Tabs Use This Comparison**. Ctrl+Tab and
Ctrl+Shift+Tab step between tabs on every platform; Cmd-W (Ctrl+W elsewhere)
closes the active tab, choosing the next neighbour or the previous one at the
end. Closing the last tab leaves the pull request and its file chooser open.
Overview and Discuss, in either layout, show the window's comparison
(Discuss keeps it underneath; RFC-BPR-0146); Review shows the active tab's. When no tab is open, changing the comparison sets the window's
pair; the first file opened takes that pair. Resume restores the retained tab order, active tab, exact pairs
and reading positions. Unavailable material stays unavailable on its own tab.

An older-pair tab places only threads belonging to its revisions and disables
new Comment when neither endpoint is current. The Comments tray counts current
threads on later updates of that file and offers **Show them**. It activates an
existing same-file tab on the window's pair, returns this tab to that pair, or
opens Discuss. Later threads remain listed with unavailable code anchors; the
owner's choice about hiding them until Show them is pending, as is whether
**+** should duplicate the active view.

The chrome is inside the review state's space budget ([[BPR-0246]]). In Review
at 1280x1000 with every drawer collapsed, the comparison takes 872/1000 of the
window's height on macOS with the Updates line folded and 838/1000 with it
open (offscreen, where the menu bar takes a row), measured with the 28-pixel
review bar, the 28-pixel tab strip and the 34-pixel timeline; the Linux figures, 876 and 842, are
derived from the Linux stack [[BPR-1036]] measured until the Linux station
measures them, and Windows keeps the owner's 850 for the open line, so 884
folded. `application_uiforetw_selected_diff_contract` holds those floors both
ways: its window starts folded, it opens the line through the window's own
command to measure the open stack, and a further row that takes height from the
comparison fails that course, whose failure line names every row stacked with
the comparison, folded and open ([[BPR-1036]]).

The file and conversation regions are true collapsible drawers. Their open widths are independently resizable and persisted. Collapsing one returns its width to the central review surface. Their toggles remain at the opposite edges of one compact icon-only row, so both surfaces stay reopenable without a second drawer toolbar.

Files and Search form the file drawer's header, using the same compact native
document tabs as Comments and Notes ([[BPR-1509]]). The drawer keeps its
accessible name without a separate visible heading. Switching pages retains
the file selection, Files filter and Search query/results; native tab focus,
arrow navigation and disabled states remain available.

**Hide and show every drawer** ([[BPR-1295]]). One checkable window command,
Hide Drawers, on `Ctrl+B` (⌘B on macOS) and an icon immediately right of the
comments toggle. While any drawer is open it closes every open drawer
(repositories, files and comments) and remembers which were open; pressed
again it reopens exactly that set at the saved widths, or Review's preset when
nothing is remembered. Opening a drawer by hand while they are hidden, or ⌘2 in
Review, drops the remembered set; leaving Review and coming back keeps it. The
core decides it, as it decides every drawer gesture. Overview refuses it with
its existing reason, and Discuss disables it in either layout, because there
the conversation is the page ([[BPR-1293]], RFC-BPR-0146). The icon is a window outline with a column on each side, filled while
the drawers show and outlined and checked while they are hidden; its tooltip
names what it hides or brings back with the key ("Show Files and Comments
(⌘B)").

### Refresh

[[BPR-1575]] (the owner, 2026-10-17: "I wish that refresh on both Home and PR
was more visible as an action. It's kind of hard to tell it's doing
anything."). The title row's refresh glyph, the open pull request's and on
Home personal discovery's ([[BPR-0990]]), says its whole lifecycle, decided
in the core (`bpr/core/refresh_feedback.hpp`) from the read's own stages: the
pull request read the core names in its transition, and discovery's state.

- **Pressed.** In the same turn as the gesture the button reads as engaged,
  in the accent, and its arrow turns; under reduced motion it holds a still
  arrow with a dot at its heart. It keeps full ink while the core refuses a
  second press. A note under the button says "Refreshing the pull request…"
  or "Finding my pull requests…", and a screen reader hears it start.
- **Under way.** After the pattern's reveal the review (or Home's list) is
  veiled with its rule ([[BPR-1576]]); after six seconds the note says what
  the read still waits on. The status bar's right end says "Refreshing…".
- **Finished.** A tick stands in the button for a moment and the note says
  what the read brought, compared between the two accepted reads: "Updated:
  2 new comments and 1 new push.", a new review, commits, a state change, or
  on Home new pull requests; with nothing new, "Up to date: nothing new." The
  note puts itself away after a few seconds or on a press. The status bar then
  says how old the content is, "Updated just now", "Updated 2 min ago", aging
  by itself exactly when its words change; an opened pull request starts
  "Updated just now".
- **Failed.** The note says why in the failure ink, offline, rate limited with
  how long GitHub asked to wait, signed out or otherwise, says how old what is
  still shown is, and offers Retry. The button keeps a dot in the failure ink
  and the status bar says "Not refreshed · Retry" until the next refresh
  answers. The review stays.
- **By itself.** A read the window makes after publishing or resolving a
  thread, Home catching up on arrival, or an answer another window read and
  handed over, turns the button and says "Updating…" in the status bar, but
  shows a note and is announced only when it brought news ("Updated
  automatically: 1 new comment.", "Updated from another window: …") or failed.
- **Keys.** Refresh is the platform's Refresh key (⌘R on macOS, F5 or Ctrl+R
  elsewhere), and it does whichever refresh the window shows ([[BPR-1600]],
  the owner's 2026-10-17 amendment of [[BPR-0990]]): on Home, Home's refresh
  with the same note, result, failure and Retry as its button; on a pull
  request, the pull request's. The key is on one of the two actions at a time,
  so a press is never ambiguous, and like the pull request's it acts while the
  keyboard is in Home's Open bar. Keyboard Shortcuts lists "Refresh the pull
  request" (with a pull request showing) and "Refresh my pull requests" (on
  Home).

Every result and failure is announced once, politely, from the button; the
button's description carries the state and the age. The note is laid over
the content right-aligned under its button and the status bar's words keep
their own width, so nothing moves.

### No drawer pans sideways

A drawer scrolls up and down, never sideways (the owner, look
`workflow-v002`, 2026-11-15: "It's panning horizontally again. I don't like
my drawers doing that. This should be a rule by now."). Everything in a
drawer fits its width, down to the narrowest the drawer can be dragged to:
text wraps, a row of buttons wraps under what it follows, a command line
scrolls inside its own field, and a button that names something the
reviewer or a file supplied (an agent, a workflow's publisher) shortens the
name and keeps it whole in its tooltip. A drawer's scroll area shows no
horizontal bar and has no sideways range, since a trackpad pans one whose bar
is only hidden. This holds for every tab of every drawer: Overview's Status,
Commits, Comments, Tour and Agent; Review's Comments, Tour and Agent;
Author's Workflow and Agent ([[BPR-2653]]); a local draft's tabs; and the one tab the
drawer has beside a report (Chats) or the tour's tab (Tour), [[BPR-2458]].
`qt_drawer_surfaces_fit_scale_100`, `_125` and `_200` hold each of them to it
at the narrowest and a wide width in all four themes.

The right drawer is held to it in the application's own window as well (the
owner, 2026-11-25: "This made the drawer have a horizontal scroll which
should have been disallowed by our tests."). `application_composed_drawer_fit_scale_100`,
`_200` and, on macOS, `_cocoa` run the composed desktop with the Fixture agent
through Comments (with a file in front), the report's drawer (beside a
review's report in front the drawer's one tab is Chats, [[BPR-2458]]: how to
start one, the finding's chat open in it and answered, and the list of chats
after it closes), the Agent tab (ready, answered, a report, a running turn
over its pending list, the report of a run that stopped and that run's log
shown, and after a push the card of a session that read the earlier head, the
card of a refused question, a question typed while that card waits, and the
new session its New session opens with the refused question running and then
answered), the tour (RFC-BPR-0133: the author's invitation in the drawer; the
tour's tab with nothing drafted, Draft Tour running, its proposal waiting
before any of it is applied, a proposed text being edited, Reset tour asked
and done, one proposed stop added while the other waits, the stops as cards, a
stop being written and its removal asked, a revision's parts waiting on the
stops they change, and the tab in the narrowest window; beside the tab, the
drawer's Tour tab holding the tour's chats: none yet, a stop's chat new,
answered, queued, with a suggestion, with that suggestion being edited and
after the stop's Enhance, the list of chats, the whole tour's chat as its
toggle opens it after Draft Tour, answered and with a revision, and a chat
whose session read the earlier head; beside a file, the follower at a stop and
at the next), the three document tabs in front in turn ([[BPR-2458]]: the
file's tab with the Agent tab it was left on, its thread where it was read and
a question half typed; the report's tab with its chats alone; the tour's tab
with Tour alone and the chat that was open; each back as it was left, at the
drawer's width, and Open Agent beside the tour's tab bringing the file's tab
in front), and the side chat about a finding beside
the code, answered, at each width its column can have. It also holds those states to what their
cards say: the prompts wait while the revision card does, New session shows
the empty session before the kept message runs in it, and the first question
after a draft or an Enhance starts from that answer, which the Fixture agent's
reply confirms, and words typed while a turn runs make the one composer's Send
Queue or Steer with Stop beside it, in the Agent tab and a stop's chat alike. A state is what the window shows between two
gestures, not only where a flow ends: the proposal before Apply all was cut
off for as long as the course pressed Apply all on its way past it. In each
the drawer is dragged to 280, 300, 340 and 420 pixels and the window made as
narrow as it goes; nothing pans, nothing is cut off, no chip lies over
another, no part cuts the face of a button or a text field it holds, and no
tool button is left to the platform style to draw. Nothing lies over what a
scroll area scrolls; a chat's transcript with a turn cut at its top draws its
edge there, and one with none cut draws none; nothing stands between the Agent
tab's header row and its transcript; no label, button or menu item says
"Native continuation", "Transcript replay", "Native:" or "Private history and
runs"; and every chat wears the one header row (RFC-BPR-0130): its title on
one line, cut with an ellipsis and whole in its tooltip, every part inside the
row, no New session button in it, and no revision chip, cost line under a
composer or agent glyph left over.
A code block is the one thing wider than its frame: code keeps its lines and
scrolls inside the block until its **Wrap** is pressed. A question the
application refuses before any agent runs is said once, in words that wrap,
and never again as what the agent wrote.

## Overview summary

RFC-BPR-0063 replaces the four-line preview with a resizable description above
Files ([[BPR-1312]], [[BPR-1313]]). A long body starts with half their shared
height; a short body fits its content; an empty body says **No description**
and gives Files the room. Every nonempty body has a visible, focusable
**Resize summary** grip. Drag it, or press Up/Down on it to move one current
text line. Double-click or choose **Reset summary size** from its context menu
to return to content-aware sizing. Font-relative limits retain three summary
lines and three file rows when the available height permits; smaller windows
share their existing room without adding a window minimum.

Description and Files scroll independently. Native Markdown and source fallback
remain selectable and copyable. The reader's top-right icon control offers
**Enter full view** / **Exit full view**, without an action row below the body.
Right-click inside the reader for **View source** or **Rendered**. Ordinary
selection Copy yields Markdown text rather than HTML; source mode preserves
exact selected bytes, while rendered partial selections may normalize source
formatting. The same reader documents and Files selection survive full-view
changes and local Escape. Refresh
and reflow retain the reading place; a changed body or authority clears old
reading state before the replacement appears.

An explicit resize belongs to this window, survives navigation, other PRs and
orderly restart, and is stored only as a fraction of shared height. A temporary
small-window clamp or empty body does not erase it; Reset does. New windows
use content-aware sizing. No description text is stored as a layout preference.
Owner acceptance of the changed native surface remains in RFC0063's ledger.

## The Overview's Status drawer

The Overview's right column is **Status**, a drawer ([[BPR-1588]], RFC-BPR-0085
principle 7). It opens at 340 pixels and its seam drags it from 260 to 560 (or
wider than 260 when a larger font needs it, so no control clips); Hide on its
tab row, its 18-pixel rail and Alt+Shift+6 collapse and expand it. Its width and
collapsed state belong to the window: they survive a restart through the
window's layout record and new windows start expanded at 340. Its header is its
tabs, with Open on GitHub (⇧⌘O) and Hide as icons at the right. Status's content
is the summary column described below until [[BPR-1589]] rebuilds it.

[[BPR-1781]] (owner, 2026-10-27: "comments, notes and agents probably also make
sense on overview"). The drawer has six tabs: **Status**, **Commits**
(RFC-BPR-0089), then the conversation tabs Review's tray has, **Comments**,
**Notes**, **Tour** and **Agent**. Where the names do not fit the row the tabs
go compact as the tray's do ([[BPR-1684]]): the open tab's glyph and name with
the others' glyphs, then glyphs only, each tab's tooltip naming it.

- **Comments** is the pull request's conversation: its comments and reviews in
  time order, a review's inline threads bundled under it, as [[BPR-1779]]
  arranges them, with Reply in place on a pull request comment. Under it a
  composer takes a new comment of its own ("Comment on the pull request…"):
  the first words open a private draft that is saved as a reply's is, and only
  **Comment** posts it, as its words alone, without a quote. Once posted the
  composer starts again empty. It is not offered beside the code or in Discuss.
- **Notes** is the notes on the pull request, whole files and other files, with
  New note; N there writes a note on the pull request. Line notes stay with
  their lines in Review.
- **Agent** is the same Agent tab and conversation as Review's; asked on
  Overview, a question is about the pull request, so no lines go with it and
  the suggested prompts name no file or lines. ⌘I and ⌥⇧A open it here.
- **Tour** presents and routes; writing happens in the tour's tab and
  following in the drawer (RFC-BPR-0133). For the author's own tour it shows
  the stops in order each with its readiness ring and word (Ready, Editing,
  Needs attention, Suggested), whether the tour is a private draft or
  published, and **Open tour**, which opens the tour's tab, in Author, at the
  stop it was on. The author with no tour sees one sentence and **Prepare
  review tour** (⌥T still works; the icon on the tab row is gone). Any reader
  of a published tour sees its stop titles, read-only, and **Start tour**,
  which imports it as Review's Import does and follows it in the drawer from
  its first stop. With no tour and not the author there is no Tour tab, and a
  private draft written on someone else's pull request before RFC-BPR-0133 is
  kept on disk and shown nowhere.
- **Leaving the tour's tab.** The owner, 2026-12-08: "I have no idea how to
  exit prepare tour in author mode". The tab's title row ends with **Close
  tour**, and the Pull Request menu has **Close review tour** right under
  Prepare review tour, offered while the tour's tab is open and, like it,
  shown to the author only. Both close the tour's tab as its cross, its menu's
  Close Tour and ⌘W do: the tab before it comes in front, the window stays in
  Author, and the tour is kept as it is (it is saved as it is written, so
  nothing is asked). Prepare review tour, Edit tour or Open tour opens it
  again. Esc does not close it: inside the tab Esc already cancels a stop's
  edit, keeps a stop being removed and restores an expanded chat, and a
  second Esc would take the author out of the tab.
- **The tour's tab is Author's** ([[BPR-2644]]; the owner, 2026-12-16: "The
  tour tab closes but tour tab stays open in review and discuss when it
  should be author only."). Choosing Overview, Review or Discuss takes it out
  of the strip; Author brings it back if it was open, in front or behind as
  it was left, right after the code tab it stood after. A tour's tab closed
  in Author stays closed. `core::decide_author_tab` decides, as for
  Feedback's report.
- **Publishing from the tour's tab.** The owner, 2026-12-08: "I don't even
  see how to publish a tour anymore". On a pull request's tour, the head's
  action (Publish…, Publish update…, Resume or Details) stands on the
  tab's title row right before Close tour, the primary button there; the
  head card under it keeps Draft Tour and the agent's row. A local draft's
  tour has no Publish (RFC-BPR-0110 X04): an unpublished draft's tour is
  carried onto the pull request Create Draft PR… makes and published there.
  A draft associated with a pull request opened from GitHub into its
  worktree ([[BPR-2460]], [[BPR-2507]]) shows its own tour in Author too; its
  head offers Publish… while the window holds that pull request
  ([[BPR-2591]], owner decision 2026-12-09). The stops whose lines are in the
  pull request's head commit go onto the pull request's tour; the rest stay in
  the local tour. When any would stay, a warning comes first: "1 of 3 stops
  is on code pull request #42 doesn't have yet", each kept stop named with
  why (uncommitted changes, commits not pushed), and Push First (when a push
  would bring some), Publish N Stops and Cancel. After publishing, the window
  shows the pull request's tour with Publish… open and says "Not published,
  kept in your local tour: …".

Comments, Notes and Agent are not copies. The window owns one conversation
panel, one notes panel and one agent page, and moves each between Review's tray
and Overview's drawer as Overview shows or leaves, as Discuss already borrows
the conversation panel and the Agent tab borrows its panels. A draft reply, an
open note or an agent turn is the same object in both places, and each place
keeps its own position: the conversation's open card and scroll on Overview,
the file's open thread and scroll in Review.

## Overview check details

RFC-BPR-0068 adds a native **Check details** disclosure in Overview’s summary
column, after the review entry action. The first accepted failure expands it;
a reviewer’s later collapse and selected result survive the same PR’s refresh.
The failure count stays visible while collapsed. The ordered result list shows
failures/action-required results, waiting results, then settled results. Selecting
a result exposes its kind, producer, actual outcome, supplied explanation and
**Requirement unknown** until separate requirement evidence is accepted.

Check explanations are bounded literal text. **Open check details** is an
explicit host-admitted browser handoff for that exact current result. Missing
output or a missing/refused address leaves the result readable and explains the
unavailable action. Current check runs and newest commit-status contexts are
separate rows even when names match. Totals are partial when either collection
is unavailable. The current implementation labels the accepted head commit and
states that test-merge evaluation is unobserved. RFC-BPR-0069 supplies separately
observed target policy for required/optional classification; an unavailable
policy or unknown required app keeps the classification unknown. Green head
totals do not establish merge readiness. These reads and controls neither
rerun jobs nor execute repository code.

## Overview merge requirements and outstanding requests

RFC-BPR-0069 puts **Merge** at the top of the native summary column.
[[BPR-1405]] keeps it short. GitHub's accepted assessment is one toned phrase
(Blocked, Conflicts, Behind base, Mergeable, Draft, Merge state unknown), and
each unmet condition follows on its own line: review required with its
configured minimum, changes requested, each failed check, and each expected
required result that has not reported. They remain visible together.
**Waiting on** lists outstanding requests as roster rows in Participants'
anatomy, code-owner requests first and marked "code owner", ordinary requests
marked "requested". A team has a square avatar ([People's avatars](#peoples-avatars))
and its organization-qualified slug; its supplied name is in the row's tooltip and accessible name. Names
elide in the middle, so teams of one organization stay distinguishable. A
complete empty roster shows nothing; a partial or last-known one says so. A
prior approval stays in Participants while a re-request stays in the roster.
Accepted removals, dismissals and replacements update both observations
without turning review history or an unpublished review into a request.

**Requirement details** is a native keyboard disclosure, closed by default. It
opens with GitHub's assessment as a sentence and holds the evidence limits the
short section leaves out. It shows the exact active applicable rule source, classic protection, approval restrictions,
conversation-resolution and other returned obligations, plus the observed
auto-merge state. Team review policy retains its separate numeric identity and
minimum; file-pattern applicability is not evaluated locally. A request roster
never asserts that every code-owner team must separately approve. Configured
minimums never produce a remaining count, and positive server assessment grants
no viewer merge authority. No GitHub destination for policy is fabricated from
an API address; check detail handoffs retain their existing exact admission.

Names and explanations wrap as literal text and share the inherited palette,
font and summary scrollbar. Accessibility receives the same waiting names and
one combined announcement for changed description/requirements. Field failures
remain explicit; same-head/base observations retained after a failed refresh
are labelled stale. Required results missing on the accepted head are separate
from the observed totals; test-merge evaluation remains explicitly unknown.
There are no merge, rerun, assignment, reminder or policy-write controls.

## Overview files

Overview groups files under flat folder rows ([[BPR-1213]]). A folder that
holds files takes one row named by its whole path, so a folder with no file of
its own takes no row, and every file label starts at the same left column. Each
folder row draws the native disclosure mark before its path. Clicking the row,
or Left and Right, hides and shows that folder's own files only. Reopening
restores the same file identities and order. These gestures never open a
comparison. If the focused file becomes hidden, focus moves to its folder
without changing the active source selection.

The platform's document start and end go to the top and bottom of the list
([[BPR-1677]], the owner, 2026-10-20): Command-Up and Command-Down on macOS,
Ctrl+Home and Ctrl+End on Windows and Linux. The top row, a folder row, or the
last row shown (the last file of the last open folder, or that folder's row
when it is closed) becomes current and selected, keeping its column, and the
list scrolls to that end. The keyboard stays on the list, accessibility is told
of the new row as for any row change, and nothing opens until Enter. Like Up
and Down, the move is the list's own and is not a review navigation command.

Beside the Files heading, two glyph buttons fold every folder row at once
([[BPR-1269]]). Collapse all shows two chevrons closing upward, and expand all
two chevrons opening downward. Each is named in its tooltip and to
accessibility, and each takes the keyboard. Each folder keeps its files in
order, and a per-folder toggle works as before afterwards. Like a single
folder's, the gestures open no comparison and move a hidden focused file's
focus to its folder. The buttons are shown only while the list has a folder
row.

Folder expansion is local to this page. Incremental same-authority refreshes
retain surviving items, selection and expansion; newly appearing folders start
expanded. Exact authority invalidation clears that local state. The native tree
exposes each folder's path, file count and expansion state to accessibility.
[[BPR-0934]] recorded the earlier nested hierarchy, which the owner's
clarification on [[BPR-1213]] replaced with these flat rows.

The table is wide, so file rows alternate between the ground and a quiet band
to keep the eye on its row across it ([[BPR-1585]]). The band is the theme's
`Base` moved toward its `Text` until the two stand 1.08:1 apart: neutral, one
step in every theme, high contrast included. Each folder header starts its
group on the ground and the files under it take turns, the first on the band,
counted over the rows shown, so closing a folder, a sort or a hidden row moves
no other group's turns. Folder headers and Not on a file stay on the ground.
On a banded row the band is the ground a mark mixes with or cuts its letter
to, and a selected row is the selection's. Not on a file draws its name and
its chips only, never an operation, change or read mark.

## Home

Home is the window's other page, shown whenever no pull request is open and
reachable at any time through Home in the strip (`Ctrl+Shift+H`, which macOS
presents as ⌘⇧H; `Ctrl+0` until the owner moved it on 2026-10-15,
[[BPR-1535]]). The Home button's tooltip includes that shortcut in the
platform's native notation. It is the window ground edge to edge rather than
a narrow column, and RFC-BPR-0032 gives it one job per row.

- **The strip.** Home at the left; at the right, before a divider, the
  account and settings buttons. While Home is shown and an account can fill
  its list, **View** and the refresh glyph stand before them ([[BPR-1580]]:
  View replaced Group, State headers and Filter). Signed out those two act on
  nothing, so they are absent rather than disabled, which is how RFC-BPR-0028's rule that the strip carries only
  Home, account and settings still holds there. They are absent from the
  review strip for the same reason. On Home the refresh glyph is the
  profile's personal discovery (RFC-BPR-0026, [[BPR-0990]], answering
  [[BPR-0801]]): it asks for the authored and directly requested pull
  requests of the saved repositories again, is disabled while that refresh
  runs and says so, and is its own action, so the review strip's refresh
  and its shortcut stay the open pull request's. Arriving at Home, or
  activating a window that shows it, asks discovery to catch up; discovery
  reads only when its list is more than five minutes old. While it runs it is
  presented as [Refresh](#refresh) describes ([[BPR-1575]]).
- **What discovery last did** is one sentence under the bar, where Home
  already reports what the queue refused: "Found at 14:05 in 2 saved
  repositories.", "Finding my pull requests in 1 saved repository…", a
  partial list with why ("…but the list may be missing some: more matched
  than one search returns."), a stale one with its failure, what it still
  shows and how long GitHub asked to wait. It says a clock time, never how
    long ago. Rows found before a failure stay. **Add repository** occupies the
  same row, above the lists, whenever Home has an account and at least one
  saved repository: populated, empty, filtered, refreshing or unavailable. The
  row stacks at narrow widths.
- **First repository** (RFC-BPR-0062; owner verdicts of 2026-10-07 and
  2026-10-08). Once the queue is ready and the exact displayed account/host
  has no saved repository, the row gives way, in the same place under the bar,
  to one default-styled **Add a repository** button and nothing else. It opens
  Settings › Repositories with the new-repository field focused, and disappears
  with the first durable save, handing the keyboard to the ordinary row's Add
  repository. While nothing is saved and the queue is empty, Needs me is not
  shown: without a saved repository only an observer rule or a follow can
  enroll a row, and when either does its lane shows as usual. Recently viewed
  and Review Cycles (local projects, with Open Project…) are unaffected. A
  filtered or empty queue with saved repositories, or a queue still restoring,
  keeps the ordinary row. Signed-out Home keeps its sign-in and public-reading
  entry without either.
- **Add repository** ([[BPR-1308]], [[BPR-1309]], RFC-BPR-0062) everywhere
  opens Settings › Repositories with a New repository card in its edit state
  and its field focused, the way Accounts & hosts adds an enterprise server;
  there is no dialog. The card names the exact destination account and host
  and accepts a repository link or owner/name for that host. Add (or Return)
  reports progress, duplicate and persistence refusal beside the field; a
  refusal keeps input for a fresh retry. A durable success closes the card into
  the page's list with a confirmation, then discovery reports its own empty,
  current, offline, limited or unavailable result on Home without undoing the
  save. A different host requires explicit setup/sign-in while retaining the
  draft; returning requires a new Add after checking the destination. Cancel
  or Escape discards the draft. Long identities wrap; progress and refusal are
  announced politely. The open-PR shortcut saves its known repository directly
  through the same host and durable store. On the page, the account's
  repository card and Add repository come first and Clone folders and Linked
  clones follow ([[BPR-1856]], the owner, 2026-11-04); Tab and the
  accessibility tree reach them in that order.
- **The bar**, alone in the first row: one bordered field labelled Open,
  with the placeholder "Paste a link, or write owner/name#123", its shortcut
  printed at the trailing edge (`Ctrl+L`, ⌘L on macOS), and Return to open.
  It has focus when Home appears — on arrival only, so a later projection
  cannot take focus from wherever the reviewer has since moved it.
- **The filter** ([[BPR-1865]], the owner, 2026-11-04: "I want to be able
  to fuzzy filter the home screen to quickly find a PR"). One quiet line
  under the bar, above everything it filters: a magnifier, the field with
  the placeholder "Filter by number, title, repository or author", and at
  its right its key (`Ctrl+F`, ⌘F on macOS) or, while it filters, how many
  rows it shows ("2 matches", "No matches"), over a hairline in the
  window's mid ink that turns to its text ink, heavier, while the field has
  the keyboard. It is not a second bordered field: the bar names a pull
  request anywhere, the filter finds one among Home's own rows, so it is
  drawn as part of the lists. It stands whenever Home has rows to filter (an
  account, Recently viewed or Review Cycles). Find's key is the filter's
  while Home shows and the file's Find otherwise, moved between them as the
  Refresh key is ([[BPR-1600]]), so a press is never ambiguous; `/`, or any
  character typed in one of Home's lists, takes the keyboard to the field,
  the character included (Space and modified keys stay the list's).
  **What it finds.** The core matches and ranks (`core::rank_home_filter`):
  the query's terms, split at white space, must each match the number, the
  title, the repository (or its name alone), the author, the branch or a
  label, and different terms may match different fields ("app login"). A
  term of digits, with or without `#`, equal to the number ranks first;
  then a prefix or a word's start, then a run inside a word, then scattered
  letters, with a typo only when nothing else matched. `#12` is the number
  only, `name#12` a repository and a number. Case, diacritics and full-width
  forms fold, so "cafe" finds "café". Equal matches keep Home's order, the
  queue before Recently viewed. Nothing reads GitHub: it is a function of
  the rows already shown, run once per keystroke.
  **How it shows.** Every panel keeps only its matching rows, best first,
  and counts them; a panel with none is not shown, and no empty box is
  drawn. While it filters every panel is held open; each panel's own
  collapse comes back when the query is cleared and is never written to the
  remembered view. Over a review the Active review card stands only while
  it matches; Review Cycles keep their matching rows and go when none
  match. Matched characters sit on a faint plate of the row's own ink, so
  they claim no state colour; in the quieter second line they also rise to
  the full ink. When nothing on Home matches, the list holds one sentence:
  "Nothing on Home matches “zebra”. Search by number, title, repository or
  author; Esc clears the filter."
  **Keys in the field.** The best match anywhere is the current result,
  selected in its list while the keyboard stays in the field. Down and Up
  move it through the results in reading order; Return opens it in this
  window (as the row's Return does, a Recently viewed row as Recently viewed
  opens it) and ⌘Return (Ctrl+Return off macOS) in a new window. Escape
  clears the query; on an empty field it hands the keyboard to the current
  row of the list. Opening a pull request clears the filter, so coming back
  finds Home whole.
- **What a link names** ([[BPR-0987]], RFC-BPR-0026 AC-07/AC-08). A link to
  the pull request the window already shows reads it fresh from GitHub, then
  goes to the location, and a Recently viewed row of that pull request reads
  it fresh and lands on Overview ([[BPR-1475]], the owner, 2026-10-13: a read
  per reopen over a stale view; BPR-0987 read nothing again). `/files` and `/commits` are
  views of the whole pull request and say nothing. A file fragment
  (`#diff-<SHA-256 of the path>`) selects exactly that changed file in Review;
  its `R<n>` line is selected when the comparison on screen ends at the pull
  request's head. `#discussion_r<id>` reveals the comment when the read
  identified it by that number (a signed-out read does; an authenticated read
  names comments by node identity only): Review opens on its file with the
  thread open in place at that post ([[BPR-1293]]; it was Discuss before).
  `#pullrequestreview-<id>` reveals that review in Discuss.
  Everything else — a commit page, a base-side `L<n>`
  line (GitHub numbers it against a merge base the comparison does not use),
  an `#issuecomment-` link, a digest naming no changed file, an unread
  fragment — opens the pull request and says, under the bar and in the status
  bar, what was asked for and why it is not shown. Nothing nearby is chosen
  instead, query parameters are ignored, and a link that names no pull
  request (a repository commit, an issue) opens nothing.
- **A refusal under the bar**: one sentence from the existing diagnostic
  with **Copy details** beside it. A first load still in progress is said in
  the same place and carries no Copy details, because it is not a refusal.
  A pull request the current connection cannot read is refused in a card of
  its own there instead ([[BPR-1200]]): the style's warning icon, a heading
  that names the pull request, a sentence that says why in terms of the
  connection, and the steps that could open it, then Copy details. Signed
  out it says to sign in and offers **Sign in** and, where the composition
  can inspect gh, **Use GitHub CLI**; signed in it names the account and
  offers **Use another account** and GitHub CLI unless the account already
  is GitHub CLI's. The core decides the words and the steps from the typed
  reason and the connection; Qt lays them out. The card is announced once,
  politely, from Home in its own words. Home's spare height is a fill below
  its last row, so the card and the loading sentence sit directly under the
  bar.
  A refusal the reviewer has already begun rewriting stays dismissed until
  the next load. The pull-request stack's empty page is not part of Home; it
  stays parented in the hidden pull-request column so what writes to it keeps
  its shape.
- **The list** is in section order — Needs me, My pull requests, Waiting on
  others, Following, then Recently viewed — from the core's row-scoped Home
  decision ([RFC-BPR-0066](../rfcs/RFC-BPR-0066-home-authored-pull-requests.md)).
  Accepted author-role or authored-discovery membership never appears or counts
  in Needs me. Authored rows with the waiting-only bucket remain in Waiting on
  others; every other authored row is in My pull requests, including actionable,
  quiet and unknown. Unread activity still outranks waiting, so it moves an
  authored PR to My pull requests and retains its unread count. Other people's
  unknown rows sit in Following. Unknown detail is labeled and never treated as
  Quiet. A pull request GitHub assigns to me that someone else (a bot, say)
  opened is mine to land and is placed as an authored one, its sentence
  starting "Assigned to me." (owner, 2026-12-08: "There are PRs that were
  uploaded by a bot but assigned to me. They don't show up on home at all.
  Assigned to me should either be its own section or included in my PRs").
  A review asked of me by name on it still puts it in Needs me, and it is one
  row however many reasons bring it in. Group changes the panels around the rows; section order comes first
  and the chosen sort orders rows inside each section. Notifications and the
  repository drawer retain the same attention policy and counts.
- **A row** leads with the PR title, a second line that says why and ends
  in its one-word reason, and at the right the time and my reading progress.
  Recently viewed uses the same anatomy, so a row reads the same way wherever
  it appears. [[BPR-1414]] (owner, 2026-10-12) puts the title in the row weight
  and moves repository/number into the quieter second line. An unknown title
  falls back to the full identity. Under Repository grouping the second line
  needs only #number; under Organization it needs name#number. Each queue row
  names its author beside that identity, including the viewer's own PRs; the
  login uses ordinary text ink. Assistive text keeps the full identity and
  author. Recently viewed stores no author. A queue row I have reviewed begins
  its second line with my verdict ([My review on Home rows](#my-review-on-home-rows)).
  [[BPR-1407]]: a queue row's right holds
  a column of facts, each on the line it is about: "+1,204 / −318" beside
  the first line, "21d" and a comment icon with "14" beside the second in
  its quiet ink. Tabular figures line the column up from row to row; the
  hover action keeps its own place to the column's right. Age is whole days
  to the clock the host supplies ("<1d" under one); comments count the
  conversation and inline comments together; an unread fact draws nothing;
  assistive text says the facts in words. The owner's one exception to the
  colour rule: lines added are green and removed red (the theme's accepted
  and defect inks). Otherwise colour means state and nothing else: the reason word, and
  either a 3-point mark at the row's left or the rail of the panel holding
  it. The rail and header of My pull requests are the one section colour. Row text wraps rather than eliding, and the style paints its own
  hover. A selected row keeps every ink it has at rest ([[BPR-2515]], the
  owner, 2026-12-05: "I dont like that we lose all color when we select a
  PR."): its ground is the theme's selection colour over Base at the most
  strength on which text keeps 4.5:1 and the quiet ink and state colours
  3:1, so a theme's code-selection colour stays nearly whole and a saturated
  system accent becomes a wash, and lighter without the keyboard. The row
  with the keyboard carries a 2-point ring of the selection colour, deepened
  toward the text until it holds 3:1 on the selection.
- **One selection, and the open review** ([[BPR-1365]], the owner,
  2026-10-09: "Separate problem: the color of recent is the same as the
  color of selected."). Home shows one selection, in the list that last took
  its keyboard: the queue (in every arrangement), Recently viewed or Review
  Cycles. Clicking or tabbing into a list moves the selection there. The
  others keep their current row, so they still know which row Return and the
  row menu mean, but select nothing, and a publication of Recently viewed or
  Review Cycles never selects a row in a list that does not have the
  keyboard. The selection is the theme's selection colour, as above. The queue row of the review this window has open is drawn
  quietly, never with the selection's fill. Unselected, its ground
  is the theme's current-line tint (AlternateBase) and it carries a
  **Reviewing** tag in neutral ink in a thin outline beside the time.
  Selected, it takes the selection like any other row, and the tag
  keeps its neutral ink. Its accessible description begins "Reviewing in
  this window". [[BPR-1843]]: a Recently viewed row carries no tag and no
  tint (the owner, 2026-11-03, found it confusing); the Active review card
  above the lists says what is open. With a review cycle
  selected, Home's pull-request actions (Open Review, Open on GitHub) name no
  row.
- **Panels.** With State headers on — the default — each state is a bordered
  card with a rail in its colour and a tinted header carrying the name and
  the count. My pull requests has its own plum header and rail ([[BPR-1528]],
  the owner, 2026-10-15: "Can we add a header and rail color for my reviews on
  the home"), a fourth built-in Home tone per variant that, like the other
  three, is neither stored nor customisable. It marks the section, not a
  state: its rows carry different states, their reason words keep their
  existing state colours and their sentences identify the PR as mine
  alongside the observed activity.
  Its collapsed summary names actionable and unread activity, retaining unknown
  detail distinctly. Its own collapse starts expanded on upgrade and then
  persists per window independently of Waiting on others. A header sticks to the top of the scroll area while its panel is
  in view. Every panel collapses to its header by chevron, Space, Return,
  Left and Right, keeps its count and a one-line summary while collapsed, and
  announces its expanded or collapsed state. An empty state is not shown, and
  when a signed-in window's ready queue is empty Needs me holds one sentence
  — "Nothing needs me. Pull requests from saved repositories and observer
  rules appear here." — whose link, on "saved repositories", opens Settings ›
  Repositories; observer rules are reached from View's Open Home & queue.
  No empty
  box is drawn in any arrangement.
- **Ignored** ([[BPR-1683]], the owner, 2026-10-20). A queue row's menu
  offers Ignore, and Delete (or Backspace) on the row does the same. The row
  moves to Ignored, a neutral panel after Recently viewed in every grouping
  and with State headers on or off. Its rows keep their reason sentence, but
  the panel draws no state colour. Ignored starts collapsed to its count
  ("2 ignored") in every window. Its collapse lasts while the window is open
  and is not part of the remembered view. Expanded, each row carries Unignore
  on hover and focus, in its menu and on the same key, and returns to its own
  section. An ignored pull request that closes or merges leaves Home and is
  forgotten. Nothing changes on GitHub.
- **Mark New Commits Seen** (the owner, 2026-12-08: "Let me mark a pr seen
  from home too"). A queue row's menu offers it just before Ignore, and
  ⇧⌘U (Ctrl+Shift+U) on the row does the same, exactly while the review
  would offer Seen (`core::seen_offered`): my standing review has commits
  since it that I have not said Seen on. It is the review's Seen, sent
  through the same queue dispatch for the head the row shows, and the status
  bar says it as Seen does. On a row with nothing unseen the menu hides it
  and the key says "… has no new commits to mark seen." Rows carry no Seen
  button. Nothing changes on GitHub.
- **Group by** offers None (the default), Organization, Repository and
  Account. A group is a neutral panel headed by its owner's avatar
  ([People's avatars](#peoples-avatars)) — round for an account, a small
  radius for an owner that is not one; a repository's is its owner's — and
  its name, with its count.
  With State headers on, a slim tinted band per non-empty state nests inside
  each group and collapses on its own; with it off, the group's rows sit
  directly in state order carrying their marks.
- **Account chips.** A row carries its account's chip at the right when the
  queue names more than one account. A group whose rows are all one account
  carries the chip in its header instead and its rows drop it; under Account
  grouping no row carries one; with a single account none is drawn anywhere.
  A chip's outline and login use neutral palette roles only, because on Home
  colour means state and a chip in a state's colour would claim a state its
  account does not have; its avatar is the account's own
  ([People's avatars](#peoples-avatars)), which is a person, not a state.
- **View** ([[BPR-1580]], the owner, 2026-10-17: "I wonder if we should
  collapse these 3 into one"; "I don't understand what half these options on
  Filter are even meant to do") is the one strip menu over how Home arranges
  and filters its list. It replaced three controls, Group, State headers and
  Filter, whose four Filter groups were `QMenu::addSection` titles that the
  native macOS menu draws as bare separators. Every group is now a submenu
  whose item names the group and its current value, so the native menu
  draws every label: **Group by: None** ▸, **Sort by: Priority** ▸ (the
  order inside each state), **State headers** (checkable), then **My role:
  Any** ▸, **Added by: Any** ▸ and **Quiet items: Show** ▸, then **Reset to
  defaults**, then the footer "Nothing here changes GitHub." and **Open
  Home & queue** (Reviews & queue until [[BPR-1597]]). Each submenu is one exclusive choice listing every value of its
  vocabulary, so an item cannot be unticked into nothing. A native macOS menu
  shows no tooltip, so each choice explains itself in its own words: My role
  reads Any role, I opened it, I reviewed it, My review is requested, I took
  part in it and None of these (a rule or a follow added it); Added by opens
  with the line "Observer rules are mine, kept in Settings › Home & queue"
  and reads Any way, A rule on a repository, A rule on an author and A rule
  on a path;
  Quiet items opens with the line "Quiet: nothing new for me and nothing
  waiting on anyone" and reads Show, Hide and Only quiet. The parent item
  shows the value's short name (Author, Requested, No role, Path rule, Only
  quiet), and every choice also carries a tooltip and status tip where the
  platform draws them. Added by is
  offered only when the profile has an observer rule, or when this window is
  already filtered by one. Repository and Bucket are not Home filters because
  Group by and the state order do their work. These are the same typed
  controls Settings presents as queue defaults, not a mirror of them.

  The button always reads **View**, with no count or mark (the owner on
  2026-10-17, of a first candidate that counted the changed choices: "I'm
  not sure why View carries a count"). Its tooltip and accessible
  description name each choice that differs from its default ("2 changed:
  Group by Repository; My role Requested."), and the menu's own items show
  every value. **Reset to defaults** is enabled exactly
  then and restores Group by None, Sort by Priority, State headers on, My role
  Any, Added by Any and Quiet items Show in one gesture; the profile hears its
  filter part as it hears a filter choice. When the queue has rows and the
  view's filters hide all of them, the list holds one sentence, "Filters hide
  all 5 pull requests. Clear filters or change them under View.", whose
  **Clear filters** link (Tab, Return or Space) puts My role, Added by and
  Quiet items back to their defaults and leaves the arrangement alone; the
  line under the bar does not repeat it.
- **Recently viewed** is the last panel in every arrangement. Its rows'
  chip, on hover and on focus, is the queue row's **Open on GitHub**, the same
  icon button and action ([[BPR-1843]]); Resume is no chip, since the row
  itself opens the pull request, and stays in the row's menu and on ⇧Return.
  It is governed
  by the entries the composition gave the window rather than by the account,
  so a signed-out window still lists its public reading.
  It retains at most ten destinations per profile, with no time expiry.
  **Remove from Recently Viewed**, in a recent row's menu, or Delete/Backspace
  while the list has focus removes that exact destination from the profile's
  list and persists it. Other windows update too. It does not close an open
  review, remove its saved reading, unfollow it or change GitHub. Opening it
  in another window or navigating away and back can list it again; a refresh
  of the already-open PR leaves it removed ([[BPR-1414]]).
- **Opening a row** ([[BPR-1342]], the owner, 2026-10-08: "I should be able
  to open a review and open a review in a new window from the home, including
  from right click on a pr"). A single click only selects a row: it becomes
  current, takes the keyboard and is highlighted ([[BPR-1364]], the owner,
  2026-10-09: "I don't like a single click on home card opening the pr."). A
  double-click or Return opens the row's pull request in this window, on
  Overview, as the row menu's Open Review does; this holds on every platform,
  including where the style makes a single click an activation. Every Home
  list (the queue in each arrangement, Recently viewed and Review Cycles)
  says so in its accessible description: "Double-click or press Return to
  open". Changing Group or State headers keeps the keyboard on the selected
  row. ⌘Return (Ctrl+Return off macOS), ⌘-click
  (Ctrl-click) and middle-click open it in a new window of the same profile.
  On a Recently viewed row ⇧Return still resumes. A right click on a queue row
  or a Recently viewed row makes it current and opens Home's one row menu:
  **Open Review** (the default, drawn bold), **Open Review in New Window**,
  Resume for a Recently viewed row, then a separator and Open on GitHub. Each
  item shows its key: ↩, ⌘↩, ⇧↩ and ⇧⌘O on macOS. The lists read the keys
  themselves; the menu's shortcuts never act from the window. Open Review in
  New Window is offered exactly when File › New Window is. It is that New
  Window, in the same profile under its one runtime owner, carrying the one
  pull request the window's host admitted: the new window opens Home, as
  every new window does, and then that pull request by its own bar's path, on
  Overview. A refusal is said in the status bar.
  **The same pull request already open.** Open Review in New Window always
  opens another window, even when this or another window shows that pull
  request: an explicit New Window always creates one, and two windows of one
  profile may show the same pull request at different positions
  (RFC-BPR-0024). Open Review in this window reads it fresh even when the
  window already shows it ([[BPR-1475]]; [[BPR-0987]] returned to it without
  reading again).
- **After publishing** ([[BPR-1475]], the owner, 2026-10-13). When this
  window publishes a review, a comment or a reply, it reads the pull request
  again by itself, as Refresh does, so what was posted shows without a manual
  refresh. An unknown outcome is not reread: a review's is settled by Check
  status, which rereads once it finds the review published, and a comment or
  reply's draft stays held for its Retry. A Refresh pressed meanwhile keeps
  that draft held, locked, for the same Retry ([[BPR-1477]]); a reread the
  window started by itself would land while the reviewer presses Retry and
  drop that retry's answer. The reviewer's place stays: the modality, the
  selected file and line, the status line, and a note being written or
  awaiting its retry, which is held again and reopened in the drawer. A read
  already in flight is not doubled: the reread waits for it to settle. A file
  the reviewer picks while this reread or a Refresh is in flight is the one
  shown once the read lands ([[BPR-1478]]): the latest pick wins, and the
  read never takes the window back to the file it showed before.
- **When someone else acts on it** ([[BPR-1867]], the owner, 2026-11-04:
  another user commented on the open pull request and it did not show the
  comment "on its own; I had to manually refresh"). When the profile's
  activity poll ([[BPR-1850]]) finds new activity on the pull request a
  window shows, in front or not and whether or not a notification was posted,
  that window reads it again by itself, as after publishing: the same one
  reread, presented as the application's own update ("Updated just now · 1
  new comment"), the same place kept. It waits while the reviewer is writing
  in one of the window's multi-line editors and runs once the focus leaves
  it; the text written is untouched. A window that comes back in front on a
  pull request last brought up to date five minutes ago or more
  (`core::refresh_return_seconds`, Home's freshness window) reads it again
  the same way, unless a rate limit's wait is still running. That return is
  the only news a native sign-in gets, which GitHub refuses the notification
  list; there is no periodic poll of the open pull request, because a read
  of it is about eighteen requests and none of them is conditional.
- **While a row opens** ([[BPR-1357]], the owner, 2026-10-09: "There's no
  obvious immediate indication you actually tried to open a review if there
  is real network latency on the action."). A first read stays on Home until
  GitHub answers ([[BPR-1200]]), so the row that asked says so in the same
  turn as the double-click or Return ([[BPR-1364]]): its second line gives
  way to a turning mark in the line's own ink and "Opening #42…", and a
  second double-click or Return on it asks for nothing. After the core's wait (`core::home_open_wait_milliseconds`,
  800 ms, measured by the application's clock) the line names the step the
  read is on ("Opening #42: asking GitHub for the pull request…") and the
  row's action place holds **Cancel** (Esc on the row presses it), which
  stops the read on the wire and leaves the row as it was. A failure keeps
  the row's line, in the theme's failure ink behind a ringed exclamation,
  saying why ("Couldn't open #42. The GitHub host could not be reached…"),
  with **Retry** where asking again can help; the line under the bar does not
  repeat it. What is shown follows the read's request identity as the core
  decided it (`core::home_open_state`), so a late answer for another read
  changes nothing. Each change is announced once, politely.
- **Home's status band** ([[BPR-1357]], the owner, 2026-10-09: "I think the
  general status text on the home page is still a bit lacking, it's kind of
  hard to see."). Docked at Home's foot, under the list ([[BPR-1381]], the
  owner, 2026-10-10: it "needs at least a background plate", and "I'm not
  sure that is the best place"), at body size in full ink on a plate of the
  window's own ink over its ground, behind a mark that says its tone: busy
  (the turning mark on the neutral plate), problem (the ringed exclamation on
  a tint of the failure ink) or notice (no mark, the neutral plate). Shown
  or hidden there it moves nothing above it; under the bar it pushed the
  list down under the pointer. What the bar is opening is also said in the
  bar, where its shortcut stood: the turning mark and "Opening…". Only a problem is coloured, because on Home colour
  means state and blue is Waiting on others. It says, in this order: a setup stage's
  notice, a review restoration's, a load's refusal ([[BPR-0771]]); what the
  bar asked to open, with Cancel after the wait and Retry on a failure; a
  problem the window has; a connection under way; then what was just done,
  for as long as the status bar says it. It is hidden while Home is quiet,
  so nothing is added to an idle Home, and each new sentence is announced
  politely.
- **The status bar** on Home carries the session line ("Signed in as
  MikeMarcin on github.com.") and never "No pull request is open in the
  workbench.", because Home is what the window shows when none is. The
  session projection carries one account on one host and no refresh time, so
  the line says that much and no more.

View's choices (Group by, Sort by, State headers and the filters) and the collapse of the panels that carry no
name are remembered per window, in the per-window table of the workbench
layout store (Home view introduced in schema 8; schema 19 adds the
independent My pull requests collapse bit). A group panel's own collapse is not: its key would
name an owner, a repository or an account, which that store has never held
([[BPR-0189]]), so it lasts only while its window is open.

First launch and signed out: the strip with Home, account and settings only;
the bar relabelled "Paste a public pull request link to read it without an
account"; one card, **Sign in to GitHub**, with a sentence, Sign in as the
page's one filled button and Add enterprise server beside it as a bordered
one — the two ways in RFC-BPR-0018 requires, without opening Settings; and
the status bar line "Not signed in. Public pull requests open read-only."
No list, no panels, no filters.

Home over an open review shows the **Active review** card ([[BPR-1843]], the
owner, 2026-11-03): under the bar, as wide as it, and before every list. It
is the one place on Home tinted by the accent: the theme's Highlight washed
into Base, an accent edge and an accent rail down its left. It reads
"Active review" in a small caption, then the identity (owner/name#123)
beside the literal title on one line (ellipsised where it must be, whole in
its tooltip and accessible description), then where the reading was left
("Left off at file 3 of 12", or "Open in this window"). The caption and
position inks keep 4.5:1 on the card's ground in every theme. At its right
stand **Back to the review** (⌘⇧H), the page's one filled button and
Return's default, its description naming what is being reviewed, its key in
its tooltip and description ([[BPR-1573]], the owner, 2026-10-17: "Move this
hotkey into the tooltip"), and the card's ×. Whatever had focus in the
review has it again when the review returns. The card has one height
whichever review is open, and the bar never moves. [[BPR-1381]]: a row
above the bar once came and went with the review and moved the page under
the pointer (the owner, 2026-10-10); so when another pull request is opened
from Home, the card's place is held, empty, until that open is over.

**Close review** is the card's ×, after the way back
([[BPR-1573]], the owner, 2026-10-17: "Home should have a close review next
to back to review"; [[BPR-1843]]). It is named "Close review" for assistive
technology and has no key of its own; Tab reaches it after Back to the
review. Its description names the review and
says that its drafts are kept. Closing lets go of the review in this window
only: the window's read forgets the pull request (a read in flight is
cancelled), and the review is released exactly as opening another pull
request releases it, so a comment being written is saved and is there when
the same pull request is opened again; nothing asks first. The document tabs
start again. Home is left with nothing to return to, the bar takes focus,
the status bar says "Closed the review of owner/name#123.", and Refresh has
nothing to reread. Another window showing the same pull request keeps it.

Home waiting facts under RFC-BPR-0070 use the same row anatomy. [[BPR-1405]]:
an authored row's reason says who is awaited once, replacing the generic
"waits on reviewers" clause. [[BPR-1407]] (the owner, 2026-10-12: "just show
waiting on # reviewers") makes that a count of people and teams, code owners
among them: "Waiting on 3 reviewers; Branch Freshness failed". Overview has
the whole roster. An
aggregate unmet requirement with no request says Required review outstanding.
Someone else's row keeps its failed checks or merge block but not its author's
roster. Unread authored activity still goes to My pull
requests, and clearing it restores Waiting on others when review work remains.
Known check/merge blockers say Blocked and stay visible when Quiet items are hidden;
Only quiet excludes them. Collapsed summaries count blocked rows, and
awaiting-review rows outside Waiting on others. Last-known observations end
"last known", and opening uses the exact row's
Overview without changing enrollment or notification categories.

## GitHub host and pull-request presentation

A server is configured on the Accounts & hosts page of Settings, and its
pull request is read on the review surface. RFC-BPR-0032 separates the two:
the page carries the servers, and naming a pull request is the Home bar's
job.

- The page is a title, the sentence "One account per server. Credentials are
  never shown here.", one card per configured server, and one bordered **Add
  enterprise server** button. There is no host-profile picker. A host is
  chosen by its own card's **Connect**, which selects that host through the
  existing selection intent and then connects.
- A card's header carries the hostname, the server kind and transport beneath
  it as one quiet line, and the connection state at its right as one word:
  Connected, Connecting, Signing in, Signed out, or the short refusal "Could
  not connect". Connected is drawn in the accepted green and is the only
  colour on the page.
- The account row is the account's avatar ([People's avatars](#peoples-avatars)), the login, and one consequence sentence
  built from the existing grant projection; signed out it reads "No account"
  with the terms of signing in instead. **Sign out** stands at its right
  while a session exists, **Sign in** while the card speaks for the chosen
  host, and **Connect** for a host that is not chosen. Where a host offers
  GitHub CLI the offer stands beside them and carries the configured-CLI
  trust warning RFC-BPR-0015 requires, before the opt-in and after it.
- The rows are Access and Rate limit, each a value from an existing
  observation; an enterprise server's **Remember this server** switch and
  flat **Forget server** action; and a **Details** disclosure holding the
  capability lines, the per-resource rate limits, and the last problem with
  **Copy details**. Each row is one line of label, info glyph and control,
  and the consequence sentence is the glyph's popover and its accessible
  description.
- Add enterprise server opens a card in its edit state — hostname, an
  optional account, Add and Cancel — through the existing saved-server
  intents. It creates no credential authority: a hostname and an account name
  are metadata, and the token is still asked for.
- The host-profile picker row and its buttons, the Owner/Repository/PR
  locator with Open and Refresh, the "Active host", transport and login
  lines, the pull-request status banner with Copy message, and the servers
  combo editor are absent from the page and from its accessibility tree.
  Their jobs moved rather than disappearing: a pull request is named in the
  Home bar, a load refusal is said under that bar, Refresh is the strip's,
  and a session failure is the card's own state and its Details.
  A first load stays on Home, said under the bar, until GitHub has answered
  for both the repository and the pull request (or the read has shown its
  overview, the review or a cached overview), so a refused read never passes
  through an empty Overview ([[BPR-1200]]); a long read still shows its
  progress on Overview from those first answers ([[BPR-0795]]).
  If the first load fails or is cancelled before any review is accepted,
  the window returns to Home with its Open bar available. A failed load shows
  the existing diagnostic and Copy details there. Enabled drawer commands
  cannot keep an empty Overview or comparison visible; a failed refresh
  retains the previously accepted review.
- Every gesture on the page emits a semantic application intent. Show Review
  Threads is Qt-local presentation behavior that selects, expands, scrolls
  to, and focuses the first available review thread.
- Command legality, capability tri-state, rate-limit observations, normalized
  metadata, conversations, status, and bounded diagnostic text remain
  distinct accessible fields.
- The pull-request title, author, branch, state, and counts establish the
  primary hierarchy. Exact commit identities remain available behind a
  Technical Details disclosure rather than competing with the review
  content.
- The viewport has explicit `disconnected`, `connecting`, `empty`, `loading`,
  `error`, `cancelled`, `loaded`, `refreshing`, `loaded-error`, and
  `loaded-cancelled` presentation states. The last three nonterminal/failure
  variants retain accepted content. A failed or canceled refresh cannot
  replace the last accepted content with an indeterminate spinner.
- Remote title, body, author, path, and comment values render as literal plain
  text. Provider records, requests, URLs, transports, vaults, credentials, and
  authentication material never enter the Qt adapter.
- Selecting another identity or opening another target immediately clears
  stale identity-sensitive content. Refresh keeps the last accepted content
  visible while a replacement is loading or if that replacement fails,
  cancels, or becomes stale.
- Conversation rows have stable semantic identities and update by insert,
  remove, minimal move, or data change without resetting the complete model.
- Conversation rows use a wrapped, non-eliding delegate that preserves native
  selection and focus painting. The first accepted projection expands the
  initial hierarchy; later refreshes preserve local expansion and restore the
  current selection when its identity remains.
- Each published status/diagnostic update produces at most one combined,
  polite accessible announcement, with repeated identical announcements
  suppressed.

The window remains usable through a minimum-size scroll surface, exposes
keyboard shortcuts and accessible names/descriptions, and is rendered at
1.0x, 1.25x, and 2.0x scale in the Qt harness. It inherits the active native
palette, style, and font without a forced palette, style, or QSS, and responds
to application palette, font, style, and theme changes. Offscreen
forced-style renders verify layout only. The reusable RFC-BPR-0003 comparison
control follows this same native-System inheritance. User-selectable System,
Light, Dark, and high-contrast profiles remain RFC-BPR-0006 work, with a fresh
installation defaulting to System.

## Public preview

Public preview is the credential-free reading mode for public GitHub.com pull
requests. macOS enables it; CLI selections still report unavailable. It is
reached through the Home bar, which relabels itself for it while no account is
signed in, and it is stated on the github.com card's account row while such a
session exists: "Reading public pull requests without an account." There is no
Public preview button beside Connect and no session strip to label the mode —
RFC-BPR-0032 retired both, and the status bar's "Not signed in. Public pull
requests open read-only." says the same thing where the reviewer is looking.
The same file drawer and exact selected-file comparison show public content.
REST inline comments appear as read-only root/reply groups, with no invented
thread resolution. Unobserved and observed-empty conversations have different
wording.

Queue role, private review progress, review-thread resolution, and publishing
remain visible but disabled with explanations. A budget ring sits on the
reading host's card, in its Rate limit row: it has no consumed fraction before
a budget was observed, and after a read it shows the reported limit, remaining
units, and reset. Exhaustion and private-or-missing failures offer Sign in, as
the ring does, and both reach the one sign-in already mounted — the device
sign-in in that card's account row — so a flow can never begin against a host
the reviewer is not looking at. Public preview is available on macOS, Windows
and Linux; GHES refuses it before traffic. Switching mode
clears stale identity-sensitive UI.

## Signing in with a device code

RFC-BPR-0016 adds a second way to enrol a profile beside the token field, and
the token field stays. `qt::device_authorization_panel` is the surface:

- A heading, two read-only fields — the user code and the address to enter it
  at — a remaining-validity label, and a browser-handoff label. The reviewer
  has to read the code aloud or type it elsewhere, so both fields are
  selectable text rather than a status line.
- Four actions: Get a code, Copy code, Open browser, and Cancel. Get a code
  becomes Get a new code once the flow has left `idle`, because offering
  "Get a code" after a denial reads as though nothing happened.
- Get a code and Cancel are enabled from the core's command projection rather
  than from a rule the panel keeps for itself. An absent command is a disabled
  command, so a projection that lost one fails closed. Copy and Open are
  enabled from what is on screen, because neither moves the flow
  ([[BPR-0283]], `qt_device_authorization_scale_100`).
- The handoff label reports what became of the last attempt to open a browser
  and never an authorization outcome. A refused, failed, or unavailable
  handoff leaves the flow exactly as live as an opened one, with the code and
  the address still presented ([[BPR-0280]], [[BPR-0516]]).
- Every terminal, including the successful one, clears the code and the
  address. A user code that outlives its flow is a code the reviewer can still
  be tricked into typing.
- Each published change produces at most one combined polite announcement
  carrying the stage, the code, and the handoff together, under the same rule
  as the rest of this window, and the panel is rendered at 1.0x, 1.25x, and
  2.0x in the Qt harness.

The server's card offers **Sign out** in its account row. Device grants are
remembered across orderly quits; manual tokens remain session-only. Sign out
removes both device-token slots and disables the stored binding. Startup
restores only an exactly validated session and reports unusable retained
material through the existing diagnostic surface. These effects belong to the
application host, not the button or panel ([[BPR-0541]]).

The panel receives a projection and never a token, a refresh token, a device
code, a client identifier, or an endpoint; those fields do not exist on the
type it is handed.

**Where it is mounted.** The panel is laid into a server card's account row on
the Accounts & hosts page, because a profile has two ways in — the token prompt
Connect opens and a code read aloud into a browser — and a reviewer looking for
either looks at the server's card ([[BPR-0526]], [[BPR-0773]]). While a flow
runs, that row *is* the sign-in: the login, the terms and the ways in give it
the whole row, and a renewal that needs a new code sits beneath a signed-in
account instead of replacing it. The panel is bound to the profile the flow was
asked for, and it follows a newly chosen host only once a running flow has
settled, because the core forbids a second flow while one runs; so the token
prompt and the device code can never mean two different hosts. The strip's
account button is what opens the page, and a flow the core begins presents it,
so the code is seen.

The application constructs the device host on every platform and binds its
projection port to a fan-out: every publication reaches the recording sink the
public self-test reads, and then the mounted panel. The panel's own contracts
run at the adapter boundary (`qt_device_authorization_scale_100`, `_125`,
`_200`); its placement, profile binding and gestures are proven in the composed
window (`qt_composed_github_scale_100`, `_125`, `_200`); and that beginning a
flow from the mounted control reaches the device host is proven end to end
(`application_device_authorization_panel_course`, with
`application_device_authorization_panel_absent` as its construction cut).

## Primary actions

Previous/next change and previous/next file are always visible on the review
bar ([[BPR-1129]]), in that semantic order after the comparison's menu, each
pair followed by its position; private progress follows them. Files and
Comments are the title row's toggles, and Hide drawers sits after the
Comments toggle ([[BPR-1295]]). The navigation, drawer and
private-progress presenters are icon-only, but each retains a stable visible
tooltip, accessible name and description, strong-focus stop, and keyboard
shortcut. No text toolbar appears at a narrower width: as the window narrows
the review bar drops the comparison's dates and then the positions' words
("3/40" for "file 3 of 40"), and the title row drops the name's title, its
owner and then the modality's shortcuts, keeping the name's number. Open on
GitHub goes with the name and is counted in its room, so the title elides
around it; it stays beside the number down to the floor ([[BPR-1338]]). No control
folds into an overflow menu at any width down to the platform's floor. The
floor follows the bar ([[BPR-1255]], the owner's choice of 2026-10-06). When the
fully yielded review bar is wider than the platform's 900 pixels (902 on
Windows), the window's minimum width rises to the bar's width. Since the
bar gained its view controls ([[BPR-1815]]) it is the wider at the default
font too: 957 pixels on macOS with the test fixtures' summary, pending the
owner's judgement. A larger font raises it further; it returns to the
default floor at the default font, and it is measured
again on a font, style, theme or scale change. A restored geometry narrower
than the floor opens at the floor.

At an unchanged window width and appearance, readiness, comparison names, file
positions and change positions keep the review bar's hit targets stationary
([[BPR-1385]]). The comparison summary and both counters occupy reserved slots;
the Updates disclosure reserves its warning mark's space even when no mark is
shown. The slots follow the native font and the bar's width mode. Longer summaries
and positions elide within their slot and retain the complete words in their
tooltip and accessible description. Actual resizing still yields dates, then
position words and finally numbers in the existing order.

A local Review Cycle's review bar (RFC-BPR-0061) keeps the same rule at the
default font ([[BPR-1182]]). One button names the view shown and opens the view
chooser, as the comparison does in the pull request's slot. Show newer is the
refresh glyph and Mark reviewed the private-progress tick, each named in its
tooltip and accessible name. Capture revision, Suggest change and Share notes
keep their words. As the window narrows the view's revisions go first ("Full
source" for "Full source · R2"), then the position's words ("File 2/4"), then
its numbers; the tooltips keep the whole text. At 900 pixels the widest bar,
a named comparison with newer material and open notes, needs 875 pixels on
macOS with nothing yielded. The owner's verdict on this bar is pending.

The file and change arrows are a bounded previous and next that are always
enabled ([[BPR-1328]]). The owner rejected greyed-out arrows ("It doesn't feel
good for next change arrows to get greyed out when there's only 1 change") and
then arrows that crossed into the next file: "I want the arrow keys to be there
and selectable, pressable so the ui doesnt change but I want them to just try
to move to the next change and realize there are no more and effectively do
nothing. Just let it be a bounded prev and next that you can always use." So
while a pull request is open the four arrows and their keys stay enabled. At
the first or last change of the open comparison, Previous or Next change does
nothing: no wrap and no move to another file. At the first or last file,
Previous or Next file does nothing. A press with no comparison open, or in a
comparison with no changes, does nothing too. The core decides it: each
navigation command's projection is enabled with a `Bound` (`at_first_change`,
`at_last_change`, `at_first_file`, `at_last_file`, `no_open_comparison`,
`no_changes`, `no_actionable_files`). RFC-BPR-0076 extends all four commands:
from Overview or Discuss, a toolbar, View-menu or admitted shortcut
press enters Review (in Discuss, Previous and Next file stay in Discuss and
step its files instead, RFC-BPR-0146) through its normal remembered-drawer entry, even at a bound.
The command resolves the active tab's exact file, pair and reading before taking
one ordinary step or showing its exact bound; it never steps the other page's
window comparison and then restores a different tab over it. A bounded command
sends no source-navigation gesture and leaves that source position unchanged.
Inside Review, navigation preserves the current drawer arrangement. Only an
inactive workbench disables the arrows. Their size and place stay fixed. A press at a bound shows
its reason in the status bar for three seconds ("Last change in this file.",
"First change in this file.", "Last file in this pull request.", "First file
in this pull request."). Each arrow's tooltip names it and its first key in the
platform's notation ("Next change (⌥↓)", "Previous file (⌥⌘↑)"); a second line
names the bound, and the status tip carries that line. The stop-versus-wrap
wrap policy, used only by a fixture probe, still wraps inside the comparison.

A clicked source line is the origin for Previous/Next change ([[BPR-1518]]).
Inside a change, either direction steps from that change. On an unchanged line,
Next chooses the nearest following change and Previous the nearest preceding
change in the same file and exact comparison. The clicked side is resolved in
the canonical alignment, so insertions, deletions and unequal line counts cannot
borrow the other side's numeric line. Before the first change Previous keeps the
clicked line; after the last change Next keeps it. Those bounds preserve both
panes' visible positions and show the ordinary bound message. A later click
replaces an earlier change-navigation origin. With no source selection, Next
still enters at the first change and Previous at the last; the fixture-only
wrap policy remains explicit.

An exact tab view that must load retains at most the latest navigation press,
bound to that PR, active tab and exact pair. Review shows immediately. The step
runs once after that view returns; a later file, tab, comparison, modality, Home
or composer gesture cancels it. Unavailable material retains its normal reason
without borrowing a newer pair. Sibling tabs, discussion reading/filter state
and unsent work survive entry. With no tab, navigation uses its ordinary file
order/bounds and entry alone opens nothing. Keyboard entry focuses the visible
comparison when present or the originating arrow when empty/unavailable;
editable multi-line input keeps its native shortcut handling.

Once Review is on the active tab's exact comparison and selected file,
Previous/Next file use its accepted file order even when that file's source is
unavailable. A preceding tree choice becomes the starting file for an arrow
pressed before its load settles. Source failure cannot strand ordinary file
navigation; change navigation still needs the file's comparison material
([[BPR-1517]]).

A press refused because the active tab's exact view is unavailable shows
"This tab's file is unavailable. Choose another file or comparison." for the
same three seconds as a bound, so an arrow never silently does nothing. The
document tabs belong to the pull request they were opened in: opening another
pull request, from Home or a link, starts its tabs again even though the open
first retires the shown pull request ([[BPR-1539]]).

Every tooltip in the application shows directly below the control it names,
left edges aligned and four pixels apart, or directly above it where below
would leave the screen, moved left only to stay on the screen
([[BPR-1354]]). A line longer than about eighty characters wraps. The owner
rejected Qt's placement, at the pointer plus the cursor's height, three times:
"The tooltip feels strangely far away." ([[BPR-1083]] v004), "Whys this
tooltip so far from the button?" ([[BPR-1328]], the title row and review bar)
and "bug: Why is this damned tooltip far away again. This is a consistent
problem." (BPR-1354, the diff's "+"). The control's rectangle is the anchor:

- a widget's own tooltip anchors to the widget, and a child without one shows
  its parent's, anchored to the parent;
- an item of a list or tree anchors to the item, a tab to the tab, a header
  section to the section, and a menu action, in a menu that shows its
  actions' tooltips, to the action's row;
- a control painted inside another widget anchors to its painted rectangle:
  the diff's "+" button, a thread's tinted number, a scroll-bar tick, a mark
  and its rail, an avatar, an Overview chip, a node on the updates line (and
  the line's history statement to the whole line).

A tooltip the pointer asked for goes when the pointer leaves its control, on a
press, a key other than a modifier, or the wheel. One a keyboard reviewer asked
for (an info glyph focused from the keyboard, an Overview chip reached with
Tab, a link reached with Tab, "Nothing new in this file.") stays while the
control keeps focus and goes on the next key or press. Both go after ten
seconds. The system tray icon's tooltip is the operating system's and is not
placed by the application.

The owner settled the keys on 2026-10-08: "Okay final choice: option cmd down
next file. Option down next change", after "let cmd+down scroll to the bottom
and cmd+up to the top". Option-Down and Option-Up (Alt+Down and Alt+Up) are
Next and Previous change, with Option-Page Down and Option-Page Up kept;
Option-Command-Down and Option-Command-Up (Ctrl+Alt+Down and Ctrl+Alt+Up) are
Next and Previous file. They work everywhere in the window except an
editable multi-line editor, which keeps Option-Up/Down (its paragraph moves on
macOS) and Command-Up/Down (its document start and end). The Updates control's
Load earlier epochs and Return to newest epochs, which held Ctrl+Alt+Down and
Ctrl+Alt+Up inside the control, are `Ctrl+Alt+PgDown` and `Ctrl+Alt+PgUp`
(⌥⌘PgDn, ⌥⌘PgUp), so no key is offered twice in the window. In the code
panes the platform's document end and start scroll the comparison to its
bottom and top: Command-Down and Command-Up on macOS, Ctrl+End and Ctrl+Home on
Windows and Linux (`QKeySequence::MoveToEndOfDocument` and
`MoveToStartOfDocument`).

**First and Last change** ([[BPR-1532]], the owner, 2026-10-15).
Option-Shift-Up and Option-Shift-Down (Alt+Shift+Up and Alt+Shift+Down) go to
the first and the last change in the current file. A change is what
Option-Up and Option-Down step through: one change group of the file's exact
comparison, in its order; the comparison shows the whole file and folds or
hides no change, in two panes and in one. The core decides the end through the
change-navigation transition with an outermost reach, from a change, an
unchanged line or no selection; pressed on that end it keeps the selection and
brings the change back into view, with no bound message. The commands are
**View > First change** and **Last change** (mnemonics R and H) after Next
change, in the window and on the empty desktop's bar, and have no review-bar
button. Unlike the four
arrows they are disabled in Review where nothing can be reached (no open
comparison, or one with no changes), the tooltip naming why. From Overview
or Discuss they enter Review first, as the arrows do
(RFC-BPR-0076), and a Review file without changes shows the three-second
message. The keys are unbound while the focused widget takes typed text (an
editable line or multi-line editor, an editable combo box, a spin box, the
suggestion editor), where they extend the selection on macOS; the suggestion
editor claims them as its box gesture, read-only too. They are unbound as well
while the focus is in a widget that binds the same key itself: the tour
outline reorders stops on them.

The four navigation arrows use the native style's silhouettes with foreground
pixels derived from the row's live active and disabled `ButtonText` roles.
Palette, font, style, and theme changes rebuild those modes. This presentation
refresh changes neither command identity nor projected enablement: disabled
arrows (only with no pull request open, [[BPR-1328]]) remain readable and
visually distinct, while the Files, Comments,
Review details, and private-progress symbols retain their separate native
icons.

`Next actionable` remains available as a secondary command and uses the local actionability projection.

RFC-BPR-0005 implements this shell. The four primary actions are `QAction`s
owned by the window itself, not by the toolbar, which is what keeps their
shortcuts alive when the toolbar reorganises. Their enablement, bounds and disabled
reasons come from the core's command projections; a widget never decides
navigation legality locally, and a bounded or disabled action carries its exact
reason in both tooltip and status tip.

File navigation resolves through the retained accepted Files order and the
existing workbench host selection path. The application supplies the core only
the bounded cursor facts of the exact accepted diff and semantic selection;
the core projects change-command legality. A toolbar change gesture then calls
the comparison surface's narrow `navigate_change(direction, policy)` bridge,
which uses its existing semantic index and the exact projected stop-versus-wrap
policy. The comparison surface has no second Previous/Next presenter, and Qt
never invents enabled state.

| Command | Shortcut |
|---|---|
| Previous file ([[BPR-1328]]); in Discuss, the previous file it lists (RFC-BPR-0146) | `Ctrl+Alt+Up` (⌥⌘↑) |
| Next file ([[BPR-1328]]); in Discuss, the next file it lists (RFC-BPR-0146) | `Ctrl+Alt+Down` (⌥⌘↓) |
| View > Go to header/source ([[BPR-1416]]) | `Alt+O` (⌥O) |
| View > Go to line… ([[BPR-1948]]) | Physical Control-G on macOS; Ctrl+G on Windows/Linux |
| View > Find > Find ([[BPR-1422]]); on Home, Filter Home ([[BPR-1865]]); in Discuss, Find a thread on its bar, in either layout (RFC-BPR-0146); on Feedback's report, Find in the report's page ([[BPR-2643]]); in Author's Edit view, Find in the file ([[BPR-2672]]). One action holds the key at a time (`core::decide_find_key`) | `Ctrl+F` (⌘F) |
| Filter Home from one of its lists ([[BPR-1865]]) | `/`, or start typing |
| View > Find > Next / Previous Match ([[BPR-1422]]); on Feedback's report, the report's matches ([[BPR-2643]]); in Author's Edit view, the file's ([[BPR-2672]]) | `F3` / `Shift+F3`; macOS also ⌘G / ⌘⇧G |
| View > Find > Find and Replace, in Author's Edit view ([[BPR-2672]]); disabled anywhere else | ⌥⌘F on macOS; `Ctrl+H` on Windows/Linux |
| In the Edit view's Find ([[BPR-2672]]) | `Enter` / `Shift+Enter` navigate from the query; `Enter` in the replacement replaces the match in front; `Tab` goes from the query to the replacement; `Escape` closes, from the bar or the file |
| Next undecided item, on Feedback's report ([[BPR-2643]]); left to a field being typed in | `Alt+D` (⌥D) |
| In the pane Find query ([[BPR-1422]], [[BPR-1503]]) | `Enter` / `Shift+Enter` navigate; `Ctrl+Enter` inserts a newline; `Escape` closes; `Alt+W` (⌥W) toggles Whole Word and `Alt+L` (⌥L) Find in Selection, claimed only while the query has focus; `Alt+C` and `Alt+R` stay Comment and Compose review (owner, 2026-10-14) |
| Previous review change ([[BPR-1328]]) | `Alt+Up` (⌥↑), or `Alt+PgUp` |
| Next review change ([[BPR-1328]]) | `Alt+Down` (⌥↓), or `Alt+PgDown` |
| View > First change in the file ([[BPR-1532]]) | `Alt+Shift+Up` (⌥⇧↑) |
| View > Last change in the file ([[BPR-1532]]) | `Alt+Shift+Down` (⌥⇧↓) |
| Scroll the comparison to its top or bottom, in the code ([[BPR-1328]]) | `Ctrl+Home` / `Ctrl+End` (⌘↑ / ⌘↓) |
| Top or bottom row of the files, in Overview's files ([[BPR-1677]]) | `Ctrl+Home` / `Ctrl+End` (⌘↑ / ⌘↓) |
| Load earlier epochs / Return to newest epochs, in the Updates control ([[BPR-1328]]) | `Ctrl+Alt+PgDown` / `Ctrl+Alt+PgUp` (⌥⌘PgDn / ⌥⌘PgUp) |
| Toggle files drawer; the second key acts while typing, for automation ([[BPR-1678]]) | `Alt+Shift+1` (⌥⇧1), or `Ctrl+Shift+1`; macOS ⌃⌘1 (`Ctrl+Meta+1`) |
| Toggle repositories drawer; the second key acts while typing, for automation ([[BPR-1678]]) | `Alt+Shift+R` (⌥⇧R), or `Ctrl+Shift+R`; macOS ⌃⌘R (`Ctrl+Meta+R`) |
| Toggle comments drawer | `Alt+Shift+2` |
| Toggle review details | `Alt+Shift+3` |
| Open private review progress | `Alt+Shift+4` |
| Toggle source line numbers | `Alt+Shift+5` |
| One pane or two panes; the review bar's layout toggle ([[BPR-1815]]) | `Alt+Shift+P` (⌥⇧P) |
| Compose review | `Alt+R` (Option-R) |
| Comment, or Reply to the selected thread | `Alt+C` (Option-C) |
| Move the selected line; with Shift, extend the selection ([[BPR-1212]]) | `Up`, `Down`; `Shift+Up`, `Shift+Down`, in a code pane |
| Add comment on the selected lines, in the code ([[BPR-1212]]) | `Return` (keypad `Enter` too) |
| Suggest change on the selected lines, in the code ([[BPR-1212]]) | `Shift+Return` |
| The drawer draft's main action: Start a review, Add review comment while a review is in progress, or keep a pending draft pending ([[BPR-1345]] v002) | `Ctrl+Return` (⌘↩) |
| The drawer draft's Add single comment: post this one comment now ([[BPR-1345]] v002) | `Ctrl+Shift+Return` (⌘⇧↩) |
| Finish review: open the review's summary in Discuss ([[BPR-1345]] v002) | `Ctrl+Alt+Return` (⌘⌥↩) |
| Open the drawer's draft in Discuss, and back to the code ([[BPR-1345]] v002; ⌘⇧↩ before) | `Ctrl+Shift+M` (⌘⇧M) |
| Back from Discuss's composer; leave a drawer draft (kept when written, dropped when empty) | `Esc` |
| Hide or show every drawer ([[BPR-1295]]) | `Ctrl+B` (⌘B) |
| Overview, Review, Discuss ([[BPR-1295]]); Discuss opens in the layout this window used last and ⌘3 does not switch it (RFC-BPR-0146) | `Ctrl+1`, `Ctrl+2`, `Ctrl+3` (⌘1-⌘3) |
| Author, where it is offered (RFC-BPR-0112; ⌘5 until RFC-BPR-0146, and ⌘5 is unbound) | `Ctrl+4` (⌘4) |
| In Discuss, switch between Tree and Cards and remember it; from Overview or Review, open Discuss's Tree with Find a thread focused, Esc on an empty search returning (RFC-BPR-0146) | `Ctrl+J` (⌘J) |
| In Discuss, move post by post through every open thread; go to the post answered, or close the thread on its first post; open a closed thread, or go to its first reply (RFC-BPR-0146) | `Up` / `Down`; `Left`; `Right` |
| In Discuss's Tree, open or close the post under its line; in Cards, open or close the current card (RFC-BPR-0146) | `Space`; in Tree also `Shift+Return` (⇧↩) |
| In Discuss's Tree, open the post in Review; a double click ([[BPR-1582]]) | `Return` |
| Show the selected thread in Discuss, from Review, in the remembered layout ([[BPR-1581]]) | `Ctrl+Alt+3` (⌥⌘3) |
| Show the selected thread in Review, from Discuss ([[BPR-1581]]) | `Ctrl+Alt+2` (⌥⌘2) |
| In Discuss's Tree, the cursor's line menu ([[BPR-1356]]) | `Menu`, `Shift+F10` |
| In Finish your review's pending comments: select more; select every comment; copy the selected with their files and lines; the row menu ([[BPR-1719]]) | Shift-click, Cmd-click (Ctrl-click), `Shift+Up` / `Shift+Down`; `Ctrl+A` (⌘A); `Ctrl+C` (⌘C); `Menu`, `Shift+F10` |
| Zoom In on the comparison's code ([[BPR-1336]]), or on conversations and reports when one has the keyboard or is the page in front (Text zoom) | `Ctrl+=` or `Ctrl++` (⌘= or ⌘+); Ctrl+wheel (⌘-scroll) or pinch out over the code or the text |
| Zoom Out, as Zoom In ([[BPR-1336]]) | `Ctrl+-` (⌘−); Ctrl+wheel (⌘-scroll) or pinch in over the code or the text |
| Actual Size: the comparison's code at Code size, or the text at the interface's size ([[BPR-1336]], [[BPR-1535]]) | `Ctrl+0` (⌘0) |
| Home: show Home, or leave it for the review ([[BPR-0650]], [[BPR-1535]]) | `Ctrl+Shift+H` (⌘⇧H) |
| Help > Keyboard Shortcuts ([[BPR-1567]]) | `Ctrl+/` (⌘/) |

Every key in this table, and every other key a window, widget or the
resident desktop menu bar binds, is written once, in the shortcut catalogue
(`src/adapters/qt/src/keyboard_shortcuts.cpp`, [[BPR-1567]]). The bindings
take their keys from it, and Help > Keyboard Shortcuts is generated from it;
see [Keyboard Shortcuts](#keyboard-shortcuts). A new or changed key is a
catalogue entry first.

Actual Size is ⌘0 (`Ctrl+0`), as in browsers and editors. Until the owner
moved Home to ⌘⇧H on 2026-10-15 ([[BPR-1535]]), ⌘0 was Home and Actual Size
had ⌘⌥0 (`Ctrl+Alt+0`); ⌘0 replaced it rather than adding to it, so `Ctrl+Alt+0`
is bound to nothing. ⌘⇧H is Home in Safari and Finder, and no text widget or
macOS system command takes it; ⌘-backtick was considered and rejected because macOS
cycles an application's windows with it. Inside the open label menu ⌘0 was
Plain ([[BPR-1080]]) until the owner removed that key on 2026-10-16
([[BPR-1569]]): it is now Actual Size there too. The menu is a popup that holds
the keyboard, so it closes and triggers the window's enabled action bound to
⌘0; it never changes the label. On Windows, AltGr arrives as `Ctrl+Alt`, and AltGr+0
types `}` on German and Nordic layouts. An editable text field that receives
`Ctrl+Alt` with a typed character claims it in `ShortcutOverride`, so the
character is typed and no window shortcut on that key fires. The read-only
code panes leave such a key to the window.
The three zoom commands sit in View after Updates Line, between separators,
and the resident desktop menu bar offers them disabled with the same keys
([[BPR-0796]]). They step Diff zoom or Text zoom by where the keyboard is
([Text zoom](appearance-and-accessibility.md#text-zoom)), and their tooltips
say which.

View > Go to header/source uses one window action, available in PR Review with
an accepted catalogue and a supported selected file. Its `Alt+O` (Option+O)
shortcut works from read-only source, Files and the tab strip. Editable fields
and composers disable the native menu equivalent while they have focus, keeping
their ordinary Option/Alt input. Home, local Review Cycles, Overview, Discuss
cannot navigate a hidden retained source. The resident desktop menu
mirrors the item disabled when no window is open.

View > Go to line… opens a compact window-modal dialog for the active tab's
loaded text comparison in PR Review, including historical and public-preview
comparisons. It names the file, Base or Head and that side's one-based source
range. Split focus or the last focused side selects the default; unified uses
the selected source line's side, otherwise Head or the sole navigable side.
The number starts selected. Side changes retain it, and malformed, overflowing
or out-of-range input disables Go without previewing a jump. Cancel restores
the invoking focus and leaves reading state intact. Go replaces a source range
with the exact single line, reveals it through the shared geometry and focuses
its source pane, including an already selected offscreen line. A changed tab,
file or immutable comparison retires the request. Empty, binary, loading and
unavailable material, Home and other modalities offer no command. Editable
fields keep the hotkey while the explicit menu remains available in Review;
macOS Command-G and Command-Shift-G retain Find navigation. The resident menu
shows the same item and binding disabled without a window. Review Cycles is
outside this command's scope.

View > Find searches the complete accepted source in PR Review. Focused split
source chooses Earlier or Later; Review chrome recalls the most recently focused
available source, initially Later or the sole available side. Unified Find
uses actual versions in the displayed order. Find focuses a native multiline
query in a floating panel modelled on VS Code's find widget ([[BPR-1503]]): a
rounded panel with a hairline border, anchored to the focused pane's top-right
corner over the code and in no layout, so opening it moves no line. Its query
field carries the Aa (Match case), underlined ab (Whole word) and .\* (Regular
expression) toggles at its right end; then the count ("2 of 14", "No results"),
previous, next, a Find in Selection toggle and close. An active toggle is an
accent tint with an accent outline. An invalid or unsupported pattern or an
oversized query is an error state on the field, its words in the tooltip and
the accessible status. Where a pane is too narrow, the panel extends left over
its neighbour, then tightens its spacing, then lets Find in Selection give way
to ⌥L, keeping every other control at the supported minimum window width.
Native UI font and inherited palette roles supply the panel. ⌥C and ⌥R stay
Comment and Compose review (owner, 2026-10-14); Match case and Regular
expression take no key. Inside the query, as in every text field, ⌥C and ⌥R
type `ç` and `®` ([[BPR-1536]]); ⌥W and ⌥L stay the query's own toggles.

Selected source text seeds the query, then a word at a real text caret, then
the retained query. As in VS Code, the seeded occurrence is the current match
("1 of N" at a selected first occurrence), not the next one after it. A semantic line cursor supplies only the reading origin.
Regex seeding escapes literal punctuation; an oversized selection retains the
query and reports the 4 KiB input limit. The captured original selection remains
fixed when Find in Selection is enabled. Unified ranges crossing versions are
unavailable with an explanation. Counts, scope, invalid/unsupported patterns,
incomplete coverage and wrapping have accessible wording.

Quiet visible occurrence washes, a current outline and marks on the existing
scroll tracks accompany exact source selection through the shared reveal
controller. The washes are the theme's `find_match_background` and, stronger,
`find_current_match_background`, composited at the selection's opacity and held
to the same contrast floors; the outline is the current-match hue carried to the
indicator ratio, and the text selection is not stacked on the current match. Match traversal uses the accepted immutable record collection.
Escape clears decorations and restores target source focus; Next can reopen
and advance the retained query without another scan. Unrelated editors, modal
dialogs, Home and other modalities retain their keys. The resident desktop menu
mirrors all six Find commands disabled.

View > Find in Files (`Cmd+Shift+F` on macOS, `Ctrl+Shift+F` elsewhere) enters
PR Review from Overview or Discuss, expands Files and selects its
Search tab. It seeds from selected source text, then the current pane query,
then its own retained query. Pane and PR options stay independent. The native
query and status stay visible; Search Details discloses include/exclude globs,
full comparison OIDs and skipped-side reasons. Search uses all full changed
sources under the active tab's exact pair, independently of Files filters and
private excluded receipts. It never autoopens a typed result.

Click/Return activates an occurrence through ordinary active-tab source opening.
F4 and Shift+F4 navigate the accepted ordered prefix, with exact source-side
focus and explicit wrap. Unrelated editable fields and modal dialogs retain
their keys. Sibling tabs, review drafts, receipts and pinned comparisons remain.
Unavailable material offers Retry under the original exact authority; partial,
cancelled and capped results qualify coverage, and the cap asks for a narrower
query or file filter. Escape returns source focus while retaining PR results;
Close cancels pending query/filter work and restores the prior drawer tab and
collapse state. Counts, scope, invalid input and coverage share accessible
wording. See the [source search contract](../architecture/source-search.md).

The results take an extended selection ([[BPR-1712]]). Shift or Cmd (Ctrl
elsewhere) with a click, and Shift with an arrow, select more results and open
none; Cmd+A (Ctrl+A) selects every row. Unlike Files, Cmd-click here selects
rather than opening a tab. A plain click, an arrow, Return and F4 still act on
the one current result. Cmd+C (Ctrl+C) copies the selected results as plain
text, one line each in the list's order: `path:line: text`, with the path and
one-based line of the side the row shows (Right when both carry the match) and
the snippet as the row draws it. A selected file row stands for all of its
shown results, once each. A right-click, the menu key or Shift+F10 opens a
result's menu: **Open**, **Open in New Tab**, **Copy** and **Copy Path**
(**Copy Paths** across several files). A right-click inside the selection keeps
it; outside, it selects that row. Open in New Tab puts the result's file in a
tab of its own after the active one, makes that tab active and selects the
result's span once the file has loaded, as every result's reveal does. The tab
it came from keeps its file, and the results stay without another search. On a
file row, Open and Open in New Tab go to the file's first shown result. The
list reads Cmd+C and Cmd+A itself, ahead of any window shortcut, and its
accessible description names these keys.

The command opens the unique closest same-basename opposite-family file through
ordinary exact file selection, replacing the active tab's file and retaining its
comparison. Siblings, filters, private receipts and actionable order stay as they
were. Exact-directory candidates win; otherwise the greatest number of matching
trailing directory components wins uniquely. A tie or absent match changes no
reading state and announces a brief nonmodal reason. Missing target versions
report the ordinary selected-comparison failure. See the
[navigation contract](../architecture/header-source-navigation.md).

The code-pane keys act only while a code pane itself has keyboard focus
([[BPR-1212]]; owner Q1, 2026-10-06). They are not window shortcuts: the pane
claims them in `ShortcutOverride`, so a text field, the drawer, a menu, Home
and the link map keep their own Return, and Alt+C keeps its reply-first
behaviour. No modifier but Shift is taken; keypad Enter is Return. Each pane's
accessible description names the keys, as Review Cycles' source view does.
The local project's Return and Shift+Return are unchanged ([[BPR-1157]]).

The drawer toggles use `Alt+Shift` rather than plain `Alt+1`/`Alt+2` because
the composed epoch control already holds `Alt+1` through `Alt+3` with
widget-with-children context. Both bindings match whenever that control has
focus, and Qt resolves an ambiguous shortcut by triggering neither, so the
plain-`Alt` form produced two silently dead toggles. No key sequence may be
duplicated anywhere in the assembled window, with one exception: the tour
outline's widget-scoped reorder keys are First and Last change's, and the
window unbinds those two while the outline has focus ([[BPR-1532]]), so the
two never match at once.

`Ctrl+B` is Qt's standard Bold key, which no Qt text widget acts on, so a
window shortcut would fire inside a composer. An editable multi-line editor
(a comment, reply, review or note composer, the suggestion editor, the tour
editor) therefore claims `Ctrl+B` in `ShortcutOverride` and does nothing with
it, as the label body claims ⌘L. Hiding the drawers never takes a composer away
mid-sentence, and the key stays free for Markdown Bold. Single-line fields do
not claim it; when hiding removes the focused field, focus moves to the
comparison ([[BPR-1295]]). On macOS the View menu's item carries ⌘B as a
native key equivalent, and the same claim keeps it from firing there, because
Qt asks the focus object before AppKit's menu takes the key.

The bar contains one presenter for each semantic action at every supported
width. Review details is an item of the comparison's menu. Seen, Reviewed, Accepted, and
Excluded remain the same receipt `QAction` instances and appear in one
keyboard-operable private-progress popup; the popup adds no duplicate policy,
shortcut, or persistent text width. Closing the popup leaves the actions owned
by the window, so their projected state and receipt semantics remain intact.

## Epoch selection

Each upper pane has its own selector. The default semantic comparison is
`Whole PR`: the latest live epoch's exact `Branch base` anchor on the left and
exact head (`Latest`) anchor on the right. Full OIDs remain non-elided and
copyable.

Named comparisons resolve as one operation:

- `Whole PR` selects the latest live epoch's exact base and head;
- `Previous upload -> latest` selects the nearest earlier live epoch with a
  different head and the latest live head;
- `My last reviewed -> latest` selects the exact newest chronologically
  ordered, non-pending current-viewer review commit and the latest live head.

Alias resolution chooses that semantic candidate before checking object
availability. If the exact previous upload or newest review is pruned,
cache-deleted, corrupt, or never observed, the alias remains visibly
unavailable with its reason; it never falls back to an older resident
candidate. A named selection re-resolves only when accepted review facts or
the catalog revision changes.

An explicit pair remains on its exact anchor IDs and OIDs. Any two resident
anchors in the same PR authority and catalog incarnation are legal, including
reverse and identical pairs; identical OIDs represent an empty comparison.
Changing one side of a resolved alias converts the selection to an exact pair.
Cross-authority, cross-incarnation, mixed-object-format, or unavailable pairs
are rejected with a visible reason rather than remapped.

Epoch rows show ordinal, availability, and both the primary label and
independent base/head transition facts. A simultaneous base/head change keeps
both facts, and unknown lineage is shown as `Head change; lineage unavailable`
rather than guessed as an upload or force-push. Append, availability, and
selection changes update stable rows incrementally without a routine model
reset.

The selectors retain one bounded page at a time: at most 100 epochs and 200
base/head anchor rows, independent of the durable catalog size. `Load earlier
epochs` follows only the exact continuation authorized by the core, while
`Return to newest epochs` requests the newest page without a cursor. Replacing
a page uses stable-ID row signals, not a model reset. If the exact selected pair
leaves the resident page, both selector indices become nonresident while the
complete selected OIDs, availability, comparison identity, and accessible
explanation remain visible. No pinned or synthetic epoch row is created.

A live catalog revision does not mix a newly accepted epoch into an older
resident page. The visible page is retained as read-only and identified as
stale; earlier navigation and selector gestures are disabled until the
core-authorized newest request succeeds against the new revision.

The interim loaded pull-request surface now hosts this reusable control. Each
selector lists the exact base and head anchor supplied for a stable epoch, and
read-only text fields expose the complete selected SHA-1 or SHA-256 OIDs for
keyboard or pointer copying. A distinct review anchor selected by `My last
reviewed` remains visible through its exact OID without being presented as a
fabricated epoch. Loading, retained refresh, empty, failed, canceled, pruned,
cache-deleted, corrupt, unavailable, and never-observed states use text as well
as enabled state; color is not their only distinction.

A single secondary `Local history maintenance` menu contains prune selected
epochs, delete repository cache, and cancel maintenance. The core controls
enablement, and prune stays disabled unless the accepted pair holds an epoch
anchor that can actually enter a prune operation, so an already pruned,
cache-deleted, or never-observed selection is never offered a destructive
confirmation it would only fail. A disabled command carries its exact core
reason in the tooltip and status tip rather than only losing its enabled
state. Destructive commands open keyboard-accessible, window-modal
warnings with Cancel as the default and Escape action; the exact stable target
is captured before the dialog opens and revalidated after confirmation. The
dialogs state the retained-history or repository-cache consequence and that
neither GitHub nor a developer worktree is modified.

This RFC-BPR-0003 control is the reusable semantic and accessibility surface,
not final visual acceptance. RFC-BPR-0005 still owns the integrated workbench
presentation-polish and native visual-acceptance slice. RFC-BPR-0006 owns
selectable themes, fonts, syntax presentation, and high-contrast profiles.

## Comparison surface

- Upper panes show both source documents in natural layout with no synthetic
  alignment blanks or invented source rows.
- Each pane numbers its own lines in a gutter at its left edge, on by default.
  The numbers are one-based on screen while every internal coordinate stays
  zero-based, and a pane is never renumbered to agree with the other side — so
  past a one-sided block the same screen row legitimately carries different
  numbers in each pane. The gutter is sized to the document's digit count
  rather than to what is on screen, because a column that grew while scrolling
  would shift the code sideways under the reader. It is the longest number's
  digits times the font's widest digit, with 4 pixels either side and nothing
  else: no column for threads ([[BPR-1335]]). Its colours are the
  `code_gutter_background` and `code_line_number_text` roles, which the
  appearance contrast rules already validate in every profile. The conversation
  anchor marker stays at the text viewport's inner edge, so it sits beside the
  code rather than behind the numbers.
- The numbering is a durable reader preference, reached from **View > Line
  numbers**. Turning it off returns the gutter's whole width to the code rather
  than leaving an empty margin, and turning it back on restores the exact
  geometry it had. The setting survives a restart. Its state belongs to the
  core and its action's checked mark comes from the published projection, so
  the menu entry cannot disagree with what the panes are drawing.
- One retained comparison-space position drives both pane origins and one
  shared vertical scrollbar. Wheel/trackpad input over either pane or the
  center divider, Page/Home/End, scrollbar drag, and programmatic reveal all
  route through that controller; horizontal scrolling remains pane-local.
  Source horizontal bars retain the native style's overlap policy: an overlay
  draws over the full source viewport, so showing or hiding it does not reserve
  a band or move the diff's rows. A non-overlapping bar keeps its native band
  ([[BPR-1666]]).
- The center `DiffLinkMap` paints filled monotonic interval ribbons and
  insertion/deletion wedges attached to actual pane boundaries. Moved-code
  metadata uses markers or a temporary overlay, never permanent crossing
  ordinary ribbons. Its live-palette ordinary fill remains readable against
  the gutter in every built-in profile, while the selected highlight plus
  contrasting edge stays distinct. The composed capture verifies these as
  actual selected and unselected path pixels without changing endpoints.
- A one-sided block pins the empty side at the synchronization rail while the
  populated side advances. Unequal replacements advance proportionally and
  meet at one segment endpoint; reverse input retraces without accumulated
  drift or an input-receiver handoff jump.
- Selecting a line, hunk, ribbon, comment, or defect synchronizes all relevant
  surfaces through the one semantic alignment model.
- A keyboard line cursor ([[BPR-1212]]). With a code pane focused, Up and
  Down move the selected line on that pane's side, and Shift+Up and
  Shift+Down extend the selection from where it began; the cursor is the
  selection's moving end and the semantic selection follows it. With no line
  on that pane, the first press selects the first line in view. The cursor
  keeps itself in view through the shared comparison scroll, never by
  scrolling one pane alone. The mouse and the keyboard share one selection: a
  click selects a line, a drag or Shift-click selects lines in the pane's own
  text selection, and Shift+Up and Shift+Down extend either. A drag whose
  pointer ends on an empty line takes that line; a selection that only
  reaches the start of a line with text stops above it ([[BPR-1724]]).
  The line numbers select as GitHub's do: a click on a number selects its
  line, a Shift-click extends the selection to it, and a drag over the
  numbers selects the lines it crosses, whole, and gives the code the
  keyboard. A click on a thread's tinted number still opens the thread, and
  Shift on it extends the selection. The "+" keeps its column at the number
  and code boundary: a press there, even in the number's padding before the
  "+" is drawn, adds a comment and never selects ([[BPR-1724]]). The selected
  line wears the current-line band and extended lines the pane's text
  selection. A text selection is the top layer: it is filled solid in the
  theme's selection colour over the line's band, the selected line's wash and
  the intraline emphasis, as Line details fills one, and each selected glyph
  keeps its syntax colour, moved only as far
  as it must to read on the fill at the variant's text floor ([[BPR-1212]]
  v002; the owner, on v001: "are we meant to lose all syntax highlighting when
  we select something?"; [[BPR-1533]], replacing v002's translucent wash, which
  the owner found "quite hard to see", and which the emphasis hid inside a
  change). In the light variant the colour is mixed three parts to one with
  the code background, because at full strength the owner found it "slightly
  overdone on the light" ([[BPR-1533]] v002); Dark and both high-contrast
  variants use it at full strength. A move is announced once, politely ("Line
  12 of the later version selected", "Lines 9 to 13 selected"). In one pane
  the same keys move by rows, and each end keeps its row's side.
- Return comments on the selected lines and Shift+Return suggests a change to
  them, as a draft in the drawer ([[BPR-1212]]; see "Writing a new comment").
  Return, Shift+Return, the code's right-click Add comment and Suggest change,
  and the "+" button take one path. The core decides the selection first
  (`core::decide_comment_range`): several lines must be on one side and inside
  one hunk of the pull request's diff (the change groups with three lines of
  context, as GitHub's diff draws them). A base (left) line takes a new
  comment, GitHub's `side: LEFT`, only once the epoch host has answered that
  the comparison's base document is the merge base's version of the file,
  which GitHub numbers `LEFT` lines in, and only inside a hunk; Suggest change
  stays on the head side ([[BPR-1212]] v002), and takes one line only inside a
  hunk and no range on a commit-filtered diff whose right side is not the head
  (`core::decide_suggestion_range`, [[RFC-BPR-0090]]). A refusal opens nothing and says
  why in the status line: a base line whose numbering is not known to be
  GitHub's, a base line outside every hunk, a suggestion on a base line or on
  a line outside every hunk, lines
  on two sides, lines outside one hunk, or, with no line selected, "Select a
  line first: click it, or move to it with Up and Down while the code has
  focus." Otherwise the range's last line is selected, its draft takes the
  range's first line in one edit through the draft editor, and the draft opens
  in the drawer; when the line was selected just now its draft may arrive a
  moment later, and the status line says "Opening a draft on line N…" until it
  does, or why none came. Return always starts on the selection, so Return on
  one line narrows a range draft ending there; Alt+C on one line keeps
  reopening the line's draft as it is. On several selected lines Alt+C takes
  Return's path and starts one draft on all of them, and Comment says "Comment
  on lines a–b…" ([[BPR-1724]]); a thread the reviewer picked is still
  answered.
- The code's right-click ([[BPR-1212]] v002). A right-click on any line
  selects it first, without a left click before it, unless it is inside the
  selection, which it keeps, with its selected line. The menu is headed "Line
  N", "Lines a–b" or "Base line N" and offers Add comment (Return) and Suggest
  change (Shift+Return). On several lines the items name them, "Add comment
  on lines a–b" or "on base lines a–b" ([[BPR-1721]]). A right-click on
  a line number opens the same menu for that line. The one-pane comparison
  has the same menu, on its code and its numbers, for the line each row
  shows: an unchanged or added row is its head line, and a removed row its
  base line, which takes Add comment only with GitHub's numbering and never
  Suggest change. Rows dragged across a removed and an added line are on two
  sides, so the menu is headed "Base line a to line b" and says "Select lines
  on one side" ([[BPR-1724]]). A line selected by the
  right-click is not refused for a draft still on its way. An item that cannot apply is unavailable, and a
  row under the items says why in a few words ("This file's base is not
  GitHub's", "Base lines need a changed region", "Suggest change: head side
  only", "Suggestions need a changed region", "Lines must be in one changed
  region"), with the full reason as its tooltip.
- The lower pane is **Line details** ([[BPR-1334]]), RFC-BPR-0005's Beyond
  Compare–inspired line-over-line pane. It shows the current line twice, full
  width: the base version above the head version, each with its line number
  and a −/+ mark in a gutter, and the changed characters highlighted in the
  intraline colours. Rows do not wrap: each is one line, and a row too long
  for the strip scrolls sideways under the strip's one horizontal bar, so the
  base and head rows move together and their columns stay aligned. The gutter
  does not scroll. The bar never covers a row or the gutter: a legacy bar
  takes its own height, and for an overlay bar (macOS's default, which floats
  over the content while it scrolls) the strip keeps the same band free under
  its rows ([[BPR-1334]] v003). A newly shown line opens scrolled to its first changed
  character, with a little of the text before it ([[BPR-1334]] v002; the owner
  rejected v001's wrapping). Each row is coloured as its side's pane colours
  that line ([[BPR-1334]] v004; the owner rejected v003: "there's no syntax
  highlighting"): the base row from the base blob's classification and the
  head row from the head blob's, the spans the panes already hold, painted
  through the same format ranges. The change highlight is a background under
  them, so a changed token keeps its own colour, moved only as far as it must
  to stay readable on the fill, as in the panes. A cut row is coloured only as
  far as it is shown. A text selection in Line details is drawn as the panes
  draw theirs, solid in the selection colour with each glyph keeping its
  syntax colour ([[BPR-1534]]). A text
  selection across lines that holds the current line shows each selected
  line's pair, up to sixteen, then how many more were selected. An unchanged
  line shows both versions plainly. A removed or added line shows its own row
  and says the other side has none ("Not in head"). An unpaired line that
  replaces exactly one line shows that line as its other row, without
  emphasis, because no character pairing was made; one that replaces several
  names them. A line longer than 4,096 bytes is
  cut at a character boundary and says how many bytes follow. The core decides
  the rows, the cut and the highlight spans from the comparison's existing
  mapping and intraline edits; Qt draws them. It is on by default. **View >
  Line Details** and the Line details row on Settings › Review › Layout hide or show it
  for the profile. Its top edge is a resize seam with the shared cursor hold:
  drag it, or press Up/Down on it to move one text line; double-click it or use
  its context menu to reset the height. The height a reader chose is kept per
  window and survives a restart; a clamp in a small window does not erase it.
  Review details no longer shows or hides it. At its default height it takes
  about eight text lines from the panes; the UIforETW focused-review capture
  hides it through View > Line Details beside the drawers and Review details,
  so that capture's height floors still measure the panes alone.
- Comments are shown beside code in the right drawer, not inserted into the source layout.

Conversation synchronization is exact rather than proximity-based. Selecting a
current root thread, or any reply below it, resolves the root's path, current
line, and GitHub diff side. When the selected comparison proves that endpoint's
revision identity, Qt converts the provider's one-based line to the
comparison's zero-based source index and uses the same semantic line-selection
transition as a source-pane gesture. The shared comparison controller reveals
that line in the correct natural-layout pane. A narrow four-pixel mark at the
pane's inner margin distinguishes the conversation anchor from the ordinary
selected-line wash; the comment body remains in the drawer and creates no
source row.

The reverse path uses the same identity. A reviewer-selected source line filters
the conversation drawer to roots on the exact current file, side, and line;
replies remain attached to their root. A group, connector, or file-level
selection clears the line filter and selected conversation with its marker
while retaining the current-file scope.
Automatic selection created while a diff is first published does not pretend
the reviewer selected that line.

Only a current anchor whose endpoint identity matches the selected comparison
is placeable. The composed GitHub path proves the right endpoint by matching
the selected right commit to the accepted `headRefOid`. It leaves `LEFT`
unplaced because GitHub's pull-request diff uses a merge-base coordinate and the
current provider snapshot does not carry that merge-base identity. Outdated,
file-level, endpoint-mismatched, and selected-comparison-out-of-bounds roots stay
visible at file scope with an explicit reason.
`OriginalLine` is retained as history but is never treated as a current
comparison coordinate, and Qt never guesses a side or revision. Missing or null
provider side and a line thread with neither current nor original line are
malformed provider responses rejected before this presentation boundary;
defensive Qt fixtures still prove their unplaced rendering.

The live GitHub window now composes this selected-file comparison surface with
the production natural-layout panes, link map, shared controller/scrollbar,
semantic previous/next selection reached through the single top-row presenter,
source-line highlight, and lower detail.
Loading, failure, file/epoch/options replacement, authority invalidation, and
whole-cache deletion clear stale geometry by exact request context. Font,
style, palette, screen, DPI, viewport, and divider changes remeasure Qt-local
geometry while retaining valid semantic selection.

A metadata-only accepted pull-request refresh preserves an exact selected diff
and semantic selection when every authority and anchor-driving revision fact
is unchanged. A changed head, base, branch, origin, identity generation,
current-review candidate, file, options, or comparison clears it before late
geometry can appear. Loading, ready, failure, invalidation, and semantic
selection changes expose one combined polite accessible announcement per
presentation change; consecutive identical statuses are suppressed.

This defines functional and rendered-composition acceptance for
RFC-BPR-0004, not the final visual hierarchy. BPR-0083 retains the final-source
public-composition replay and target-native System-theme transition.
RFC-BPR-0005 retains the planned integrated presentation-polish and native
visual-acceptance pass. Target-native System-theme evidence must use the real
platform style and a full selected composition; forced offscreen palettes
remain layout evidence only.

The complete normative interaction is in
[Diff Link Map and Alignment-Space Scrolling](diff-link-map-and-alignment-space-scrolling.md).

## File drawer

Filters include All, Unread, Changed Since Review, Changed Since Accepted, Defects, Needs Verification, and Excluded. Status is represented by label/icon as well as color.

The files drawer and the repositories drawer each carry a text filter above
their tree ([[BPR-0981]], RFC-BPR-0025). Both are resident: they narrow the
rows the drawer already holds and never send a search to a provider. A filter
matches when its letters appear in order, case-folded, in the file's path or
in the repository's name or host, the pull request's title or its number;
each space-separated term must match. A matching file keeps its folders and
a matching pull request keeps its repository row, so parent context is never
lost, and a matching repository keeps every row beneath it. When nothing
matches the drawer says so, names the filter, and offers Clear filter; the
open pull request and the selected file stay exactly where they were, and
clearing makes the selected file and the open pull request's row current again
by their identity without a second open or select. The repositories tree's
current row is the window's open pull request however it was opened, from the
tree, Home or a URL, so an earlier row is never left current to swallow the
gesture that would open it. The filters, the files order selector and Clear
filter are declared focus stops ahead of their trees.

In the files tree a folder's name is DemiBold in the muted ink Overview's
folder rows draw their paths in, the palette's placeholder text, so folders
read apart from files on both surfaces ([[BPR-1529]]); file names keep the
ordinary text ink. A folder draws its file count at the row's right edge only
while it is collapsed: an open folder shows its files instead, and the count
returns when it closes by mouse, keyboard or collapse-all ([[BPR-1530]]). The
folder's accessible text names its count either way. Overview's folder rows
keep their count slot ([[BPR-1363]]).

Both drawers are independently collapsible and resizable. Collapsing hides the
panel rather than resizing it to zero, because a splitter distributes a hidden
child's space among its remaining children; that is what actually returns the
width to the centre. Reopening restores the persisted width, and a drawer
refuses to be dragged below the width floor the host is willing to persist.

Ownership is split by meaning. Collapsed and expanded state is semantic, so the
core owns it and a toggle emits a core intent. Pixel widths carry no semantics,
so the host owns them and a drag emits the host's persistence path. Neither
meaning has a second carrier. Source-pane line-number visibility is split the
same way and for the same reason: the core owns it, the View menu emits an
intent, and the panes draw what the projection says. Drawer contents update
through incremental model signals; a bounded row or state change never resets
the model.

## Menu bar

The window carries a menu bar. **Pull Request** ([[BPR-0990]]) holds the
open pull request's two local gestures: **Follow**, checked while the queue
keeps it because it is followed, and **Save Repository**, offered while its
repository is not saved for the account. Neither reaches GitHub; a pull
request opened by link is only Recently viewed until one of them is used,
and one read signed out offers neither. After a separator it holds **Mark
All Comments as Read** ([[BPR-1699]]), offered while anything on the
pull request is new; it too changes only my private read state. **View** holds the line-number toggle, the
one-pane toggle, Line Details ([[BPR-1334]]), Hide Drawers ([[BPR-1295]]) and, after a separator, Settings…. The bar was added by
BPR-0457 because the owner asked for a "view menu option" and, offered the
choice between a real menu bar and a checkable entry in the existing toolbar
popup, chose the menu bar. On macOS it merges into the system menu bar and
costs the window no height; on Windows and Linux it takes a row, which is the
price of the same answer being true on every platform. The existing toolbar
popup keeps the private progress actions it already had. **File** opens with
**New Window** (`Ctrl+N`, ⌘N on macOS), which opens another window of this
window's profile at Home, then Quit and Close Tab
([[BPR-1863]]: the owner asked for New Window in File, where every desktop
application keeps it, and it left Profiles). **Profiles** lists the profiles
by name with the current one checked, then Manage Profiles…. Home's Open Review in New Window
([[BPR-1342]]) is the same New Window, carrying one pull request. On Windows the strip's application menu
lists the same menus, Pull Request among them. There the bar is hidden, so
its Alt mnemonics are gone; instead `Alt` pressed and released alone, or
`F10`, opens the application menu with File highlighted, as a menu bar
entered from the keyboard would be ([[BPR-1022]]). `Alt` used as a modifier
(any chord above, `Alt+Space`, `Alt+F4`, AltGr text entry or an Alt-click)
opens nothing.

**Option keys and typing** ([[BPR-1536]]). On macOS Option with a character
key types (`®`, `ç`, `†`, `¡`) or starts a dead key (`˜` before `n`). While
the keyboard is in a widget that takes typed text (a field, a comment, reply,
note or composer editor, an editable list, the Review Cycle suggestion editor,
the find query), every Option+character window, button and menu key is that
widget's: ⌥R types `®` instead of composing, ⌥⇧1 types `⁄` instead of hiding
Files. Files and Repositories also have ⌃⌘1 and ⌃⌘R, which no text field
takes, so a script can toggle them wherever the keyboard is ([[BPR-1678]]).
The widget claims the key when it arrives, and the menu bar lifts its
Option+character keys until the keyboard leaves, because AppKit fires a
native menu item's key before Qt sees it ([[BPR-1295]]); tooltips keep naming
the key. Elsewhere, including read-only code, the keys work as listed. Option
with an arrow, Page Up or Down or Return, and Command-Option keys, are not
text and are unchanged. On Windows and Linux Alt is a command key and keeps
these commands in editors; text input there is AltGr ([[BPR-1336]]).

### Keyboard Shortcuts

**Help > Keyboard Shortcuts** ([[BPR-1567]]; owner, 2026-10-16: "Can we add
a help page to list keyboard shortcuts") is Help's first item, before
Diagnostics…, on `Ctrl+/` (⌘/), the key Slack and Google's editors list
their shortcuts with. ⌘? is macOS's own Help-menu search and is not taken;
no Qt standard key, text widget or other binding in the window uses `Ctrl+/`.
It opens one non-modal Keyboard Shortcuts window per workbench window; the
same key or item again raises it, and Esc or Close hides it. The resident
desktop menu bar offers the item disabled, like Diagnostics….

The window lists every shortcut, grouped by area: Navigation, Review and
files, Comments and labels, Find, Views and drawers, Comparison and history,
Zoom, Review tours, Home and Application. Each row is the
command in words and its keys as key caps, in the platform's notation
(`QKeySequence::NativeText`: ⌘⌥⇧ glyphs on macOS, `Ctrl+Alt+…` elsewhere),
with "or" between alternatives; a keypad Enter that only repeats Return is
bound but not listed twice. A key that acts in one place says where under
its command ("In the tour outline", "In a code pane", "On Overview"), and a
key that a text field takes while you type says "Not while typing": on every
platform Accept file, the change arrows, First and Last change and Hide
Drawers, and on macOS each window-wide command whose every key is
Option+character ([Option keys and typing](#menu-bar)); Files and
Repositories, whose second key is not, say nothing ([[BPR-1678]]). A footer states that rule. A key with
no binding on the platform (Quit on Windows) is not listed.

The search field has the keyboard when the window opens. Every word typed
must appear in a row's command, place, group or keys (as written natively,
spoken, or in portable text such as `Ctrl+0`); a group with no matching row
is hidden, and when nothing matches, "No shortcut matches “…”." stands in
place of the list. Down Arrow or Return moves from the search to the first
row shown; Tab reaches the list and Close. The list, the search and each row
carry accessible names, and a row's keys read as words ("Option-Command-Up
Arrow" on macOS). The window is resizable, sized from the font, and draws
only from the inherited palette and font: a key cap is a light tint of the
list's text over its base, so it reads as raised in Light, Dark and both
High Contrast themes.

The rows come from the catalogue the bindings are made from, so the page
cannot list a key the application does not bind. `qt_keyboard_shortcuts_scale_{100,125,200}`
enumerates every `QAction`, `QShortcut` and explicit button key in the
assembled window and the resident menu bar, and fails on
a key the catalogue lacks, a key that differs, a binding that lost its key or
a catalogue entry with nothing bound. Keys a widget reads in its own key
handling (Return in the code, ⌘L in a comment editor, the Find query's ⌥W
and ⌥L) are catalogue entries too, and the menu items that only show them
(the code's Add comment, Discuss's Tree and Home's row menus) take their keys from
it. No binding object carries those keys, so the enumeration cannot see the
handlers themselves: a change to such a handler changes its entry by hand.

The line-number entry is disabled until a pull request is open, because
line-number visibility is workbench-surface state and an inactive workbench
disables every workbench command. A reader who opens **View** on a freshly
launched window sees the entry greyed.

### About BetterPullReview

**Help > About BetterPullReview** ([[BPR-1720]]; owner, 2026-10-21:
"We need an about page. We can take inspiration fom the AllTheThings about
page and copy it's GCT logo") is Help's last item. Its About role puts it first
in the macOS application menu, above Check for Updates…; on Windows and Linux
it ends Help under a rule. Every workbench window's bar and the resident
desktop bar carry it, and it works on both: a window's page is that window's
child and takes its theme, following a change to it, and the empty desktop
shows one page of its own in the system's colours. Like Keyboard Shortcuts it
is non-modal, the item again raises the same page, and Esc or Close hides it.

The page follows AllTheThings' About window: one centred column under the
maker's mark. From the top:

- **The Game Core Tech logo** on its own dark plate, 176 logical pixels square
  with rounded corners and a hairline edge in the text colour, which shows in a
  dark theme where the plate would otherwise sink into the window. The mark is
  the owner's own and is this project's asset
  ([`src/adapters/qt/assets/about`](../../src/adapters/qt/assets/about/README.md)).
  Its only source is a 1254-pixel PNG, so the page carries a 640-pixel master
  and scales it once, with area averaging, to the exact device size: one image
  pixel to each device pixel at 1x, 2x and between.
- **BetterPullReview**, at 1.75 times the window font, demibold; **Version
  0.14.0** under it; and the build line, "Commit 0123456789 from 2026-10-21":
  the first ten hex digits of the commit the build was made from and that
  commit's date, with ", with local changes" when tracked files differed. Its
  tooltip is the whole commit. A tree that is not its own checkout says "No
  commit is recorded for this build". The commit's date is used rather than
  the build's, so two builds of one commit say the same.
  `cmake/BprBuildIdentity.cmake` records the three facts on every build and
  rewrites its header only when one changes.
- **Copy version info** puts a bug report's facts on the clipboard, one a
  line: `BetterPullReview 0.14.0`, `Commit: <whole commit> (<date>)`,
  `Configuration:`, `Qt:` (the runtime's) and `System:` (product and
  architecture). The button reads "Copied" for two seconds without changing
  width, and assistive technology hears "Version info copied".
- The application's own two links side by side: **betterpullreview.com**,
  the product's site, first, then **Source code**
  (github.com/MikeMarcin/BetterPullReview). Under them **Made by Game Core
  Tech**, with **gamecoretech.com** under the credit (owner amendment,
  2026-10-21, once betterpullreview.com was live). The three are the core's
  named reference pages `product_site`, `source_repository` and
  `game_core_tech`, opened through the system browser opener as every
  reference page is; the page holds no address.
- After a rule, the terms: "© 2026 BetterPullReview contributors. Released
  under the MIT License." and "Qt 6.12.0 is used under the GNU LGPL version 3;
  you may replace it.", with the running Qt's version. Then
  **Third-party notices** and **Corresponding source**, which open the
  installed `THIRD-PARTY-NOTICES.txt` and `SOURCE-OFFERS.txt` in the system's
  viewer; the offer names this release's source asset and how to rebuild and
  replace Qt and xdiff. The composition looks for both where a release
  installs them (`Contents/Resources/ThirdParty` in a macOS bundle,
  `ThirdParty` beside the executable elsewhere) and opens one only while it is
  a regular file there. A build made from source has neither, so the two links
  give way to "Built from source, so no notices or source offer are
  installed."
- **Close**, the default button.

A link or document that does not open says so on the page, under the terms:
"The browser could not open github.com/MikeMarcin/BetterPullReview. Open that
address yourself.", "There is no browser to open gamecoretech.com with.", or
"The third-party notices did not open. They are in <folder>.". The line goes
when a link next opens.

Close has the keyboard when the page opens, and Return closes. Tab goes to
betterpullreview.com, Source code, gamecoretech.com, Copy version info,
Third-party notices, Corresponding source and back to Close, each with the
window's focus ring; Space activates the focused one. Every control has an accessible name and the
logo is named "Game Core Tech logo". Secondary lines use the theme's
placeholder text, and links its link colour, lightened where needed to read at
4.5:1. The column's width comes from the font, so the page is alike at every
scale. `qt_about_window_scale_{100,200}` covers the content, the copy, the
links and documents through fake host actions, the menu item, the keyboard,
the logo's device size, a theme change while open, and contrast in Light, Dark
and both High Contrast themes.

### The empty desktop

Closing a window closes a window. No chooser, and no other window, is
presented because a window closed (RFC-BPR-0033, amending the last-window
presentation [[BPR-0696]] added). What a desktop with no window does is a
named policy the composition injects, not a platform test the desktop makes
for itself, so both answers are drivable on one host:

- **macOS** stays resident, as macOS applications do, and the Dock icon
  remains. Activating the application, `Ctrl+N` (⌘N), or choosing a profile
  from the Profiles menu opens the most recently used profile's window at Home
  through the existing open intent.

  **The menu bar the close leaves behind.** The application's own menu bar
  carries the same menus a window's bar carries, so the close subtracts nothing
  a reviewer can see: a File menu holding New Window, Quit and Close Tab, a
  Profiles menu listing the profiles and then Manage Profiles…, and the window's own
  **View** — Line numbers, One pane, Hide Drawers ([[BPR-1295]]) and Settings… — offered and disabled,
  because no window's presentation is theirs to change. That is what macOS
  applications offer with no document open, and Settings keeping the
  preferences role is what keeps the merged item in the application menu with
  Command-comma. That item reads **Settings…** there as in every other menu
  (the owner, 2026-11-15: "Also can we renamed Preferences to settings in the
  menu too. it's confusing to have it named differently"): the application
  installs a translator that answers Qt's Cocoa integration, which asks for
  `MAC_APPLICATION_MENU` "Preferences...", with "Settings…"
  (`qt_application_menu_wording`). Measured from `[NSApp mainMenu]` by
  `application_profile_empty_desktop_native_menu_bar`, which snapshots the bar
  while a window is open and requires the windowless bar to equal it: both read
  `Apple | ~File | Profiles | View`. AppKit merges Quit into the application
  menu and hides the emptied File title — with a window and without, so nothing
  changes at the close. [[BPR-0796]], after the owner rejected the previous
  behaviour on 2026-09-16 with "Closing last window closes menu bar."; until
  then View and Preferences… went with the window.

  **The desktop's bar exists only while the desktop has no window.** Qt hands a
  parentless menu bar to any focused window that carries none of its own, so a
  desktop bar left alive after a window reopened would take the menu bar from
  the workbench the moment a reviewer focused Settings. It is built when the
  desktop empties and retired when a profile window becomes active — that
  moment rather than when the window opens, because that is when the window's
  own bar takes the macOS menu bar, and the course measures a 0 ms gap in both
  directions rather than assuming one.

  "Most recently used" is the last profile whose window was opened or
  focused in this process; nothing new is persisted for it, because an empty
  desktop exists only after a window has been open.
- **Windows and Linux** quit, through the existing desktop Quit path, so
  profile records are saved exactly as an explicit Quit saves them. The
  platform expectation is that a program with no window is gone. The request
  is refused while the registry is still saving the close that emptied the
  desktop, so it is retried until it lands; only a persistently refused
  request forces the shutdown, because a process with no window and no way to
  reach one is the defect [[BPR-0696]] fixed by presenting the chooser.

The restore records already tell the two apart: an explicit close retires that
window from automatic restoration, while Quit retains every live window in
focus order. A profile operation that fails while a window exists is reported
in that window — the Profiles menu grows a status item under a separator,
shown only after a refusal — rather than by presenting the chooser, which is
presented for a failure only when no window exists to carry it.

A refused agent workspace recovery is reported the same way ([[BPR-0817]],
RFC-BPR-0033's owner-delegated amendment). One cause is a folder around the
data root that other users can write; BetterPullReview neither uses nor
repairs such a folder. Whatever the cause, every window of the profile adds
"Disposable agent workspaces are unavailable: their folder needs repair or has
reached its limit." to its status bar. The sentence stays on Home and on every
other surface for as long as the profile runs, and a window opened later
carries it too. The agent panel still says "Not started". The refusal is not a
failure of the quit, so closing the last window on Windows or Linux still
exits 0.

### Settings › Profiles and the chooser

[[BPR-2198]] (owner, 2026-11-15: "I think the manage profiles window is
probably kinda booty, maybe it just goes away"). Profiles are managed on
**Settings › Profiles**, the page right after General, and Profiles › Manage
Profiles… opens it. The page keeps the retired sheet's model and gestures:
one row per profile with a letter avatar, the name, and its state at the
right ("Open in 2 windows", "Opening", "Closing", "Closed") from the existing
projection, which is also the row's accessible description. The Settings
window's own profile is selected when the page opens and its name is set in
the heavier weight. Return or a double-click opens the selected profile, and
the filled button says **Open** for a closed profile and **New window** for an
open one. The list is as tall as its rows, two to eight, inside the page's
rounded surface.

**Rename** and **New profile** turn the row into an editor in place, with
Save and Cancel in the buttons' place, so a name is edited where it is read;
the field exists only while an edit is open. Escape cancels and keeps the
text, and a refused edit stays open on exactly what was typed. A failure is
one notice above the rows with a single **Try again**, and is absent
otherwise. Nothing announces "Profile saved.": the renamed row is the
confirmation.

Under the list, **Share profile settings** has **Import Profile Settings…**
and **Export Profile Settings…** with one line: "A file with this profile's
agents, prompts and workflows, to move to another computer or share."

A file dropped onto a workbench window opens the same import over that
window ([[BPR-2282]]). While one local file hovers, the window draws a 2 px
rounded edge in the palette's highlight inset 5 px from its border over a
7% highlight wash, with a highlight pill at the foot reading "Drop to
preview the import". Two or more files get the not-accepted cursor and
"Drop one file at a time." in the status bar; while a modal dialog is open a
file drag is refused and draws nothing.

Both dialogs are drawn as the accepted import design B
([workflow-import-v1](../design/workflow-import-v1/README.md), [[BPR-2204]]):
a semibold title close over a secondary sentence that wraps short of the
sheet, then the Prompt library's ticked list at the left in one rounded
well on the panel colour, the detail at the right on the sheet's own ground
with no frame, and a footer sentence beside Cancel and the default button.
A list row is a tick (or the refused mark, or the tick's room left empty so
every name lines up), the agent sparkle for an agent, the name with its tag
as a small tinted pill (New blue, Updated and Edited teal, Not saved amber,
the rest grey), and a secondary line; section headings are semibold body
text with even room above; a selected row is a quiet grey. In Import a
workflow's tick is its choice: its detail has no Update or Leave out of its
own. An update is a table of yours beside the file's, with a header band,
hairlines between rows and sides, each action's lines level on both sides, a
new action's cell washed teal with New action at its top right, and an
added effect in the caution colour. Each item opens at the top of its
detail. Export's sections collapse (owner, look
profile-settings-dialogs-v001): each section row has a disclosure triangle
before its tick, all start open, Left and Right close and open the one with
the cursor, and a closed section's tick still shows all, some (a dash) or
none of its items. Import's sections are headings without ticks and stay
open. Export's right side is the file's label, then the file's exact text in
its own well. Every colour is a palette role or a theme role.

RFC-BPR-0033's chooser, shown when no window exists (Manage Profiles… on the
resident macOS menu bar, or a failure no window can carry), is the desktop's
own Settings window with Profiles alone: the sidebar is not shown, and Share
profile settings is left out because no profile runtime is open to import
into or export from.

## Conversation drawer

### The drawer's tabs follow the document tab in front

[[BPR-2458]] (the owner, 2026-12-01, of the report's chats in the drawer: "I
think the drawer's tabs need to get swapped out depending on which document
tab is active."; and of the tour's: "the right drawer tabs should be context
sensitive to the document tab open, meaning there should be only tour when the
tour document is active."). The right drawer has the tabs of the document tab
in front, and the core decides them (`core::decide_drawer_tabs`):

| In front, in Review or Author | The drawer's tabs | What they hold |
|---|---|---|
| A file's tab, or no tab | The mode's own: Comments, Tour and Agent in Review; Workflow and Agent in Author. Review's Tour only while there is a tour to follow or an author to invite. | As described below. |
| A report's tab | **Chats**, alone | The report's chats: none yet, the list, or one chat ([[BPR-2443]]). |
| The tour's tab | **Tour**, alone | The tour's chats: none yet, the list, or one chat (RFC-BPR-0133). |

- **One tab is still a tab.** A document's drawer keeps the tab row with its
  one tab, named for what it holds, so the drawer's header stays where it is
  and the page under it does not jump when the document tab changes. Beside a
  report the row holds no file comments' tools and no count of new comments:
  both are the Comments tab's. Beside the tour's tab the Tour tab keeps its
  count of parts with a chat. In Author the document's one tab stands in the
  same row; Author's own Workflow and Agent are the code's.
- **Author has no Tour and no Feedback tab** ([[BPR-2653]]; the owner,
  2026-12-16: "I'm not sure that the tour drawer tab or feedback drawer tab
  justify their existence anymore. Both could just be opened from a button
  in workflow I think.", and "in author that is, in review tour tab is still
  fine."). Two rows of the Workflow checklist open the documents and say
  where each stands. **Review tour**, under Prepare, says "Not started",
  "Draft, 2 stops, 1 to accept" or "Published" and has **Prepare tour** or
  **Open tour**. **Feedback**, at the head of On GitHub for a draft
  associated with a pull request, says the stage and what is left ("The
  proposal, 4 to answer, 3 undecided"), keeps the read's counts in its
  tooltip, writes a branch that must be recovered under itself in the
  danger ink, and has **Open Feedback Report**. Each button's tooltip is
  one short sentence, as every Workflow control's is. The tour's chats and
  the report's chats stay the drawer's one tab beside their document. A
  tour is followed in Review, where the Tour tab is: Start tour, a tour's
  link or Open in tour asked for in Author puts the window there
  (`core::tour_follow_mode`). A stop's place pressed in the tour's own tab
  opens that file's tab in Author as before, with Workflow and Agent beside
  it and no follower; the tour's tab is one press back in the strip, and
  Accept is on each stop's card there. The Tour tab asked for while
  Author's row shows is remembered for Review and turns nothing
  (`core::route_drawer_tab`).
- **Overview and Discuss** (either layout) show no document tab: their drawers and
  pages are their own, whatever tab is active behind them.
- **Each context comes back as it was left.** The tab in front beside the
  code (Review's, and Author's own), the report's chat or its list, the tour
  part whose chat was open, a question or a reply half typed, and each page's
  scroll are kept while another document is in front: every page is the
  widget it was, hidden. No chat, draft or session is closed by a swap.
- **The drawer's width never changes** with its tabs. Expand and Restore work
  in each context as before ([[BPR-2455]]).
- **A tab the document's drawer does not hold is the code's.** Something that
  turns the drawer on its own account (an answer that arrived, a window
  coming back from Overview on its Agent tab) leaves the document in front:
  the tab is remembered and is the one in front when a file's tab is. A
  person's gesture for it (Open Agent and its key, Ask Agent, the Agent
  command, a failed request's notice, following a tour) brings the nearest
  file's tab in front, the one before the document in the strip or else the
  one after, with that tab beside it (`core::route_drawer_tab`,
  `core::file_tab_to_return_to`). With no file's tab in the strip the status
  line says the tab is beside the code. A local draft's tour's tab closes for
  its code, as it does for a file chosen.
- **Following a tour is beside the code.** A stop's place pressed in the
  tour's tab, Start tour and Open in tour show the file with the drawer on
  Tour, the follower, whatever tab the code's context was on before.

The drawer is RFC-BPR-0052's right tray, and its header is its tabs:
**Comments**, then **Notes** ([[BPR-1204]]). It opens on Comments. The
Comments tab holds this file's threads exactly as described below. It has no
pull request mode ([[BPR-1781]]): one quiet link at its top, **Pull request
conversation**, with the count of new comments when there are any, opens
Overview's Comments tab, and a pull request comment reached from Review (Next
new comment, a link) opens there too. Its filters
and Next new comment sit at the right of the tab row; the tab carries the count
of threads with new comments in the current file as an accent pill and says it
to accessibility ("Comments, 2 threads with new comments in this file"). Both
this pill and the title-row badge are absent without a selected file or when
that file has no unread threads, even if another file does ([[BPR-1511]]). The
count follows the accepted unread policy regardless of the drawer's filters.
Next new comment continues through unread threads across the pull request.
**Previous comment** and **Next comment** (Option-[ and Option-] on macOS) on
the Comments tools row step through the comments Comments lists on the file
shown, after its filters, in line order, my drafts and Local comments included.
They stop at the file's first and last comment: there that step is
unavailable, with no wrap and no move to another file (owner, 2026-11-24:
"They should just go through comments in the current file and stop when it
reaches either end"). With none of the file's comments open, Next opens its
first and Previous its last; with none listed, neither is offered.
RFC-BPR-0127 ([[BPR-2158]]). There is no Notes tab: the tray's tabs are
Comments, Tour and Agent, and Overview's drawer has no Notes either. My **Local
comments** (once private notes) are cards in Comments at their lines, after the
published threads and before my draft, marked with the computer ("Only on this
computer"); a Local reply sits inside its thread's card. Local comments on this
whole file and on other files wait in two quiet chips beside the pull request
link (**This file**, **Other files**), and those on the pull request are counted
on the link and drawn in Overview's Comments. In a drawer too narrow for their
words the link and both chips keep only their glyphs and counts (one page for
This file, two for Other files), their words staying their names and tooltips.
N opens the composer on Local; its foot holds the Local/Draft state control,
and Local is disabled, saying why, on a draft a submitted review holds or one
being published. A line has one gutter mark naming everything on it. A Local
comment's card offers Make draft (or Make draft on line N), Copy text, Delete
(which asks first), edit in place, and, in its menu, Ask agent. Local comments
need no agent configured. [[BPR-1594]] (RFC-BPR-0085 D5). The **Agent** tab
follows Tour, its spark beside its name. Its header (owner look v003, after the
agent drawers' convention) is the session's title, the pull request's number
and title, ending in an ellipsis where the row is narrow, and one icon,
History (RFC-BPR-0130, header A). It is the one header row every chat with an
agent wears (`qt::chat_header_view`, drawn from `core::plan_chat_header`):
what the chat is about on one line, its place under it where it has one, then
Show, History where the chat keeps sessions or Copy conversation where it
keeps none, and Close where the column closes. The tour's side chat shows the
part and its place, Show in code, History and close; the side chat about one
review item shows the kind of item ("Suggested comment") and its file and
lines, Show, Copy conversation and close, with the finding's claim in the
subject's tooltip; a local draft's discussion, which keeps no sessions, shows
Copy conversation where History would be. No row holds a New session button,
a revision chip or the agent's glyph. The revision a session reads is
History's last line and, when the head has moved, the card on the question
field. What a session has cost is said by its row of History (its **i**), and
the window's footer keeps the pull request's total; no cost line stands under
a composer, and a chat without sessions says its cost in its Copy
conversation tooltip. Before Close (at the row's end in the Agent tab) each
of the three chats wears **Expand**, the arrows out to the corners that Expand
to a page wears, and expanded it is **Restore**,
the arrows in. Expanded, the chat covers the code (or the report, or the
tour's tab) and stops
at the drawers on the left, which keep their widths: the Agent tab and the
Tour tab's chat widen the right drawer over the centre (the tour's chat is
the page of the drawer's Tour tab beside the tour's tab, RFC-BPR-0133, and
opening it widens nothing; only Expand does), and the item's chat covers the
document column under the document tabs. The header row keeps the chat's whole width, so
Restore stands where Expand was pressed; the transcript and the question field
under it keep a readable measure (about a hundred average characters),
centred. Command-Shift-M in the chat (the drafts' Maximize key) expands it and
restores it; Escape in an expanded chat restores it; View → Expand Chat (or
Restore Chat) acts on the chat the keyboard is in, else the one that shows.
One chat is expanded at a time. Restore puts the window's splitter back
exactly as it was; a chat that leaves view (another tab, its drawer or column
closed, Discuss) is restored, and so is any chat when something goes to the
code (Show, a reference in a reply, a file chosen). Expansion is the window's
for as long as it is open and is never saved, and a drag while a chat is
expanded never becomes the drawer's width (`core::chat_expansion`). History's first item is
New session, which keeps the conversation and opens an empty one; when that
would change nothing (the open session is new, a turn runs, no agent is set
up) it is greyed and says why under its name. Then the sessions, one row each
(open, rename, delete, about; the open one ticked; lit under the pointer and
the arrow keys as the menu's items are), Carry this conversation over to
*agent* (the agent the tab asks, by its name), Delete all sessions…, Copy
conversation (the whole thread as text), Show every run…, Reset agents… and,
last, the revision the open session reads. The tour's
side chat opens the same menu, and tells core the same thing of a session that
read an earlier head: it is never the new session, so New session is offered
there even in a chat nothing was asked in, where it had stayed greyed under a
notice that said to choose it.
The header is that one row, and nothing stands between it and the transcript.
The "Native continuation" heading that stood there is gone (RFC-BPR-0130's
accepted words; the owner, 2026-11-25: "I thought we were getting rid of
'Native continuation' altogether"). A session that was carried over from a
saved transcript, or one the agent cannot pick up, says so in one quiet line
on the question field, under the transcript and over the card and the field,
as the tour's chat does: "Carried over from a saved transcript. *agent* has
the questions and answers, not what the earlier agent read." or "*agent* can't
pick up this conversation where it stopped. Choose New session, or carry the
transcript over." Its tooltip says that long conversations are shortened and,
when turns were left out, how many; kibibytes stay in the diagnostic log.
Every other session says nothing of how it goes on. A line that says a
session's shared checkout moved while another session asked stands there too.
A chat's transcript keeps itself at its end, so one taller than its viewport
cuts a turn at the viewport's top, wherever that falls. While a turn is cut there, and only
then, the transcript draws a hairline on its first row (`transcript_edge`, in
the Agent tab, the tour's side chat and an item's side chat): the turn is seen
to go on above and never reads as covered by the header (the owner,
2026-11-25, of a refused question whose first line was cut directly under
that heading: "partly hidden under the Native continuation line"). The blank
room a transcript keeps over its first turn is not a turn, and a transcript at
its start draws no line.
Every chat ends a settled turn with one line in the same words (RFC-BPR-0130
stage 3, `core::chat_ending_words`): who answered, how long it took and what
it cost, "Claude answered in 0:42 · $0.14", or "Codex answered in 1:03." when
no cost was reported; a run that ended without an answer says "Stopped after
0:12". The agent is named short ("Claude Code" is "Claude"). An item's side
chat draws its conversation in the one transcript (`qt::chat_transcript_view`),
which changes only the turns that changed: a new question, an answer and a
proposal never draw the earlier rounds again, and its replies' code is
coloured as the other chats' is.
Below it the conversation is a thread ([[BPR-1753]], owner looks v002
and v003): each turn is what was asked, in an outlined bubble with its time
right-aligned above it, then the agent's reply in its own card: the answer
as it writes it (its Markdown rendered, fenced code coloured by the shared
Markdown code host as comments' code is, and its inline code too, in the
language most of the pull request's files are in (owner look v004); images do
nothing, and of its links only those to the pull request's files open
anything), the
turn's finding cards, one quiet line while the agent works ("● Claude Code is
thinking, 0:05.") and how the turn ended (who answered, in how long, the
model it reported, the cost when the harness said, and the findings that turn
brought; in italics when it stopped), and a footer of Copy (the whole reply
as Markdown), its one keep action (RFC-BPR-0127: **Draft comment** where its
thread or selected lines take a draft, **Keep local** otherwise) and the
reply's time (near words, the whole time on hover). Once kept, the action is
**Go to draft** or **Go to comment**, which opens what it made in Comments
(owner look v004). A turn that ended
without an answer (unreadable, exited, did not start, no workspace, stopped,
out of time, set aside) is an error ([[BPR-1847]], owner 2026-11-03): its
card is drawn in the danger look the stopped banner uses, it keeps Copy (the
error's words and what the agent wrote to its error stream) and never offers
the keep action. The thread's latest error, while nothing runs,
offers one way back: **Agent settings…** for an answer this app cannot read,
and **Resend** for any other ending, a start or workspace failure among
them ([[BPR-1876]]; owner look v001 named it Resend, since a message is not
always a question): it sends the same message again as a new run, which
starts the agent and makes its workspace and so checks both as it goes.
Every error also offers **Delete**, on any turn while nothing runs
([[BPR-1876]] for a message that never reached the agent; [[BPR-1880]],
owner 2026-11-06, for every other failed message): the turn leaves the
thread and the kept thread, and, if it was the stopped run's, the stopped
banner goes with it. A message the agent received is forgotten once deleted:
an Agent tab run resumes no session of the agent's own, and what the agent
knows of earlier turns is the kept thread the next message carries, so its
tooltip says the agent won't be sent it again and won't remember it; a
message that never reached the agent says so instead. An answer offers no
Delete. Once
the setup's check of what a start or workspace failure names has run again
and passed, that error says so: its card leaves the danger look for the plain
one and opens with a green check and "Fixed since: <agent> passed its check."
(or "the workspace check passed."), with "Resend to try it now." on the
latest, and the stopped banner stands down; while the check has
not passed since, it shows its cause as before. The setup's own check keeps
its Check and Check again in the setup. How each turn ended is kept with the thread, so a thread opened
again presents its errors the same way. A file and line a
question or an answer names (`path:34`, `path line 34`, `path lines 34–36`,
"before the change" for the base, and in an answer a bare "line 34" when the
question named one file) is a link when the path is one of the pull
request's files, and a click on it, with Command held or not, opens it in
Review and scrolls the code to that line, selected, once the file's
comparison is measured (owner look v005); fenced code is left as
written, and Copy keeps the answer as the agent wrote it. The header names
the pull request (#17 and its title). With nothing asked, the conversation shows an icon and "Ask about
this pull request" with one line under it. The question field clears once a
question is sent. The thread is
one conversation per pull request and agent (owner decisions, 2026-10-23):
it is kept for the pull request and shown again when it is opened again, as
the chosen agent's own thread (opening a pull request never switches the
agent, [[BPR-1823]]); switching agents shows that agent's own
thread and switching back resumes it; each question carries its agent's
earlier turns; and Clear session empties only the current agent's, asking
first when turns would leave it. Notes and drafts made from the thread are
the review's, outside any session, and stay in the notes and drafts views. Suggested prompts
are the thread's last item, after its last turn, and scroll with it (owner
look v005), under "Ask about this pull request, or try:" while the thread is
empty (owner decision (a)): Review this pull request, Review *the open file's
path* when a file is open, What could this change break?, and, with lines
selected, Explain *path* line N for one line or Explain the selected block
(*path* lines a–b) for more; each is sent as written, as a question. They
stay once the thread has turns, and the field's Suggestions toggle shows or
hides them, kept for the profile (owner look v004); while the agent works
they are hidden, and they return when its turn has finished (the owner's
accept of look v007). They wait for the setup too ([[BPR-1847]]): none while
an agent or repository is still to be chosen, a check failed or runs, or the
setup is on screen; in their place "Suggested prompts appear once the agent is
set up." with **Finish setup**, which opens the setup at its first unfinished
step, so an unfinished setup never leaves the prompt area blank. The setup's
Ready line is a passed check and does not hold them back: they show, and can
be pressed, while it is open ([[BPR-1877]]). A setup finished before, whose checks
have not run since the application started, counts as finished. A turn's findings are cards under its answer (owner decision,
2026-10-23): severity, likelihood and category, its `file:lines`, the claim,
the evidence and the suggested comment; choosing a card shows its lines.
**Draft comment** makes a private draft at its lines from the
suggested comment, opening with the Conventional Comments label the agent
wrote already chosen in the label control ([[BPR-1861]]; an answer's
**Draft comment** does the same, and no label is invented); a card whose
line no draft can take (past its file's end, or a file the pull request does
not change) offers **Keep local** in its place, a Local comment on the file
or the pull request (RFC-BPR-0127), and **Dismiss** rules it out; the card
then says Drafted, Kept local (with **Go to comment**), or Dismissed with
**Undo**, and a refusal says why (for another file: open it, then try
again). A reply's keep action takes the whole of it, or the part selected. The reply is shown without its `bpr-findings` block; one it cannot read is
shown whole as a code block after the reply, never as loose text
([[BPR-1861]]). Findings
delivered with no turn come after the thread, as cards of their own. The question field
closes the tab (owner look v003, after the Claude Code and Codex
composers): one rounded field holding any added context, the words, a thin
rule, and one row: Context (+) and the Suggestions toggle as icons and what
the agent may read on the left; on the right the agent pill (owner decision
(c) and amendment, 2026-10-23: "Work Codex · gpt-5 · high effort", or
"Claude Code · Sonnet 5.5"; a model by its name and version, and the agent's
own default by the model it last reported, owner look v004), an icon alone when the field is
narrower than 300 points; its tooltip names the program that runs and the
model the last answer reported, and its menu lists every agent added in
Settings › Agents, one press to switch, then the agent's own models
and effort levels or Other…, kept with that agent, and last Agent settings…;
owner look v006: the models and levels are the harness's own, Codex's from its
App Server's `model/list` and Claude Code's levels from its `--help`, asked
when the tab shows the agent or its menu opens) and Send (⌘↩), which is
Stop while the agent works. `/model NAME`
and `/effort LEVEL` (or `default`) in the question field do what the chip
does without asking anything; `/model` or `/effort` alone opens the chip's
menu, and a level the agent does not take is refused with the ones it does.
The tab says
which of its states it is in: not set up ("Ask an agent about this pull
request. Nothing it says is published unless you make it a comment." and Set
up an agent), setting up, working (whether its workspace is being made or the
agent is running, the time it has taken, its latest line, and Stop), finished
(how many findings, or that its answer is below, or that it found nothing),
head moved (which head the session read, then Continue at it or New session)
and stopped (that the message is kept, Resend and Show the log, whatever
the cause; hidden once the latest turn says its cause is fixed since, or once
that turn is deleted).
A report of a run working or finished heads the thread. The card that asks
which revision to go on with does not, and neither does the report of a run
that stopped: each stands on the question field, under the thread and outside
it, so it is in view wherever the thread is scrolled (the owner, 2026-11-25:
"it being at the top of the transcript is weird since we auto scroll to the
bottom"). The revision card is the same before a question and after a refused
one: "This session read *rev*", one sentence, and Continue at *rev* and New
session on one line at every drawer width, in that order. After a refused
question the turn above it says why and the card says only that the message is
kept and is sent on the choice; work in the way of the move adds Rebase onto
*rev*, Keep my changes on a branch and move and Ask *agent* to reconcile above
the two.

Continue at *rev* sends the kept message at once, under the transcript it
belongs to. New session after a refused question is History's New session and
then the message: the tab shows an empty unnamed session at the head under
review, ticked in History, and the kept message is sent there as its first
turn; the session left behind stays in History with its transcript. The card
goes at the press. If the new session cannot be opened the card comes back
with the message still kept. Before this the press sent the message again
under the old transcript, title and History tick, while the agent answered it
in a session nothing showed.

While the revision card waits, nothing else is sent, before a question and
after a refused one alike (`core::decide_agent_suggestion_use`,
`decide_agent_send`). Each suggested prompt is greyed and says what to choose
first as its tooltip and to a screen reader ("Choose Continue at *rev* or New
session first."; "Choose New session first." where only that is offered;
"Choose how to go on, on the card over the question field, first." where the
ways to carry work are), and a typed question stays in the field under "Not
sent. The pull request has moved on. Choose Continue or New session, then
send." The tour's side chat holds its prompts the same way while it asks
which revision to go on with ("Choose New session in History or Continue old
revision first.").

The report of a run that stopped is "*agent* stopped before answering", that
the message is kept, Resend and Show the log, with its close button. The
stopped turn directly above says why, so the card says the reason only when no
turn does. Show the log puts what the run wrote on the card under the two
buttons, which stay where they were: as tall as its lines up to nine, scrolled
inside the card past that, wrapped at the card's width (a line with no space
in it wraps where it must), read-only and selectable. A run that stopped for a
reason of its own leaves the suggested prompts to press.
A send asks the agent the pill shows, whatever agent the conversation used
before; choosing another agent starts that agent's conversation
([[BPR-1817]]). The pill keeps the reviewer's choice ([[BPR-1823]], owner
ruling 2026-10-29: "The picker should keep your choice. It should never
automatically switch agents for you, outside of course of the wizard where you
set it up."): offering the agents again, a setup update, opening a pull
request and a thread's Ask agent never move it. The saved agent is only the
first pick (else the first agent listed), and an agent chosen or added in the
setup wizard is the one change made for the reviewer. A chosen agent that goes
(removed in Settings, or not allowed for the review's server) is never
replaced: the pill reads "Unavailable: *Agent*" (the state first, so a
narrow pill keeps it), its menu opens with "*Agent* isn't available. Choose
an agent:" and the agents, and a send says "Not sent. *Agent* isn't
available. Choose an agent in the agent menu, then send." A send that
produces no turn is never silent: a danger strip directly above the field says "Not sent." and why, in words (nothing typed,
the agent still answering, the server not allowing that agent, no lines
selected for a question about them, the agent not starting, and the rest of
the core's `agent_send_refusal` reasons), until the next send or its Dismiss,
and keeps the question in the field. A Send that cannot be pressed says why in
its tooltip. A run that ends without an answer is the turn's answer in words
(it did not start, exited with an error, ran out of time) followed by the last
lines it wrote to its error stream; the stopped banner says the same words,
never an outcome's stable name.
[RFC-BPR-0092](../rfcs/RFC-BPR-0092-agent-first-run-setup.md): setting up replaces the conversation the first time it is
needed: once the agents have been looked for and the repository's link has
been checked, and a step is missing. Its four numbered steps are Agent
(each found agent as a card the whole of which chooses it, by click or Space
or Return, with its path and how it was found, a refused one disabled with
why; Change keeps the agent already chosen a choice and offers Continue with
it, and Custom agent… for a program of the reviewer's own; none found
offers Install Claude Code, Install Codex and Custom agent…), Repository (the
clones of the repository in the clone folders, Use this clone, Choose a
folder…, or a private copy; with no clone folder, Where do your clones live?
with one folder line, typed or Browse…, then Add (owner look v003; the full
folder list is Settings › Repositories'), the line already holding the usual
folder that exists, so Add takes it at once (owner look v004)), Check it works (the agent's status command and the workspace,
each with its result and what to do, Check, Stop and Check again) and Ready.
A finished step folds to one line with Change, and a step already reached
opens from its header. Look again and Agent settings
sit at the foot. When both checks pass, the conversation shows "AGENT is
ready" and focuses the question field; its version and workspace and what the
agent gets (the pull request, base and head, the changes and the named diff,
the threads, the workspace, the review skill and what it may not do) wait
under one collapsed disclosure. History
adds Reset agents… (owner look v006): it asks first, then clears every agent
setting, the clone folders and links and an edited review skill, forgets
which agent each pull request was last asked with (its turns stay), and the
setup starts again at Agent; there is no other way back into the setup.
[[BPR-1859]]. Settings › Agents has Check agent under the agent
list: the setup's own check of the chosen agent, through the same host, with
the workspace made and removed once while a pull request is open and left
unchecked otherwise. Beside it one line says what runs, or why it cannot
(no agent added, several found and none chosen, the open pull request's host
forbids it, or a check already running, which shows progress and Stop). Its
rows, a failure's words and remedy (the sign-in command with Copy) and Show
details appear on the page; it becomes Check again, and a pass after a fix
moves the setup on exactly as Check it works does. At
full width the tray's tabs are their names alone, the Agent tab's as well;
its glyph shows only in the narrow row (the owner's accept of look v007). A new window with a saved
agent and a serving link opens on the conversation. ⌥⇧A opens the drawer on the Agent tab; ⌘I
and the code's context menu "Ask about these lines" open it with the selected
lines attached and the question field focused. The agent's authority, its
intents and the finding queue's actions are unchanged: nothing is published
until the existing explicit Publish.
[[BPR-1684]]. Each of the tray's tabs is as wide as what it shows: the
style's own tab for its name, plus the Agent's spark, plus the Comments count
while there is one (no room is kept for a hidden count). The four names stay
for as long as the row has room for them, and the tab row's tools move to a
row of their own before any name goes (about 300 pixels of drawer without a
count and 320 with one, at the standard font). Narrower, the row names only the
open tab, its glyph beside its name, and shows the others' glyphs: a speech
bubble for Comments with its count as a pill beside it, a page for Notes, the
route for Tour and the spark for Agent. Choosing a tab names it instead. At the
narrowest the open tab's name goes too. A tab without its name gives it first
in its tooltip, then what the tab holds, and its accessible name is unchanged.
Finding conversions retain RFC-BPR-0012's existing actions. [[BPR-1208]] puts thread
defects on their own cards: right-click, the context-menu key or Shift+F10
opens the thread's actions. A classified thread also has a text badge with its
state, severity and category; its tooltip and accessible description explain
the state and retained context. Reclassify opens the existing severity and
category controls. Previous defect, Next defect and Defects N/M sit beside
Next new comment under Comments; a defect's thread the drawer does not hold
opens in Review on its file, in place, when it is on a file, and in Discuss
when it is not ([[BPR-1293]]). The private tabs contain none of them. Choosing Agent is RFC-BPR-0031's explicit
move into the AI tools: when its content is shown, it permits the existing
compare_glance cue, dispatches no agent or review action, and never opens a
collapsed drawer. Under [[BPR-1209]], the single Dif rests at 28 logical pixels in the
status bar's leading corner on every ordinary surface, stepping aside for a
transient message. The first-launch Home and [[BPR-0966]]'s exact offered
Compose workshop remain prime spots. In the workshop Dif opens the header's
row at the corner's 28 pixels, before "Comment workshop" and its Accept and
Reject, and the row is as tall with him as without him, so the composition
starts right under the review bar ([[BPR-1347]]; the 64-pixel slot left "way
too much deadspace around him"). No Dif slot belongs to the private tab. Each tab scrolls on its own, so switching tabs keeps each one's scroll
position and the selected conversation. The tabs are one focus stop and the
arrow keys move between them. RFC-BPR-0039's Tour joins them when it exists.

The Comments tab is inline only (owner verdict on [[BPR-1290]]'s prototype,
2026-10-06: "I like it"). It shows this file's threads as notes in a margin
beside the code, each hanging from its line. A vertical trackpad gesture or
wheel over the Comments tab scrolls the code, including over the empty
drawer body ([[BPR-2359]]) or a collapsed draft ([[BPR-2362]]). A long
draft editor that takes the first movement keeps the gesture through
momentum. A new gesture at its limit can scroll the code. Once the code
reaches its end, the drawer takes the overflow so the foot of a tall open
thread can still be read. A thread
follows its line however far the line scrolls above the code, so every wheel
notch or scroll bar move brings more of a thread taller than the drawer into
view, as Discuss shows it ([[BPR-1542]]). A closed note shows its first
post's author, avatar, label mark and rail ([[BPR-1083]]), two lines of the
body as written (one when resolved), the reply count with the people who
replied, the count of new posts and ✓ when resolved; a resolved note is faded.
My unpublished draft is a dashed note at its line.

**Writing a new comment** ([[BPR-1212]], owner, 2026-10-06: "I want add
comment to show up in the drawer instead of the full screen add comment
window"). Return on a selected line of the code, Add comment on the code's
right-click menu, Comment (Option-C) on a line no thread is on, and the "+"
button each open the line's draft as a draft thread in the drawer, pinned at
its line, writing. That holds on a pull request no one has commented on yet:
the drawer leaves its empty page for the draft and goes back to it when an
empty draft is dropped ([[BPR-1682]]). The "+" is GitHub's ([[BPR-1335]], owner, 2026-10-08: "I
don't like the + replacing the line number, i think github actual does it
better"): a small blue button with a white cross on a head line no thread is
on, at the start of the line's code, across the boundary with the number and
never over a digit. It is drawn only while the pointer is over its own
column, the strip across that boundary where it sits; elsewhere on the line's
code or on its digits nothing is drawn ([[BPR-1335]] v002, owner, 2026-10-09:
"i find it somewhat distracting always being drawn. Maybe we only draw it
when the cursor is over the column where it would go?"). Its tooltip is "Add
comment (↩)", directly below the button ([[BPR-1354]]). It takes no keyboard focus; Return
and the context menu are the keyboard's way to the same comment. Pressing it
never reaches the code, so it neither starts nor changes a text selection, and
a press anywhere else in the code is the text's. Dragging it across lines
washes them blue and, on release, comments on all of them, through the same
core decision as Shift and the arrows. Its edge and
notch are blue and a blue bracket marks its line in the gutter: amber is where
you read, blue is where you write. The header holds the line, Draft (or
Suggested change), Maximize and Close; under it the field with the label chip
and its codes as the reply has them; the foot holds a lock with "Private until
you publish", shown whole or not at all (the lock alone where the drawer is too
narrow, with "Only you see this draft until you publish it." as its tooltip;
[[BPR-1212]] v002, the owner: "this 'only you see it unti...' doesnt fit"),
then Delete and the two ways out, all on one row ([[BPR-1345]], the owner's
Accept of `start-a-review-v001`; v002, the owner: "stacked buttons is too much
space"): **Add single comment**, today's Publish, which posts this one comment
now, outlined beside **Start a review**, which keeps it pending, unpublished,
in a review finished later. While a review is in progress **Add review
comment** is the main action and the foot says "Pending until you finish the
review"; a draft already pending offers **Update review comment**, which
closes it still pending, its edits kept as typed. Command+Return is always the
main action (owner, v001: "Start a review, add to review should be the default
for cmd+enter"); Command+Shift+Return is Add single comment; each button's
anchored tooltip names its key. Where the drawer is too narrow for both pills,
the main action keeps the row with a split arrow joined to its right edge, and
the arrow's menu carries Add single comment with its key; nothing stacks or is
cut off. Delete asks first when the draft has words ("Delete this comment?",
or "… from your review?" for a pending one), and deletes the draft from this
computer. Every deletion in the compose flow asks in one shared destructive
question ([[BPR-1345]] v003, after the owner's v002 notes on Delete and
Discard review): a rounded panel in the asking window's own theme with the
question in bold and a close ×; under it, for a comment, its file and lines on
their own line and then the comment in a recessed box as the drawer reads it
(its label's mark in the left gutter, the header in semibold, the Markdown
rendered); then only "This cannot be undone." (owner, v003: "please say cannot
instead of can't"); then a neutral Cancel, the default and focused, beside the
deleting button, named for what it does and drawn in red words on a red tint.
Esc, Cancel and × keep everything; only the red button deletes. Each pending
draft is its dashed note at its line, named "Pending in your review", whichever
line is selected.

Finish review opens the summary in Discuss as "Finish your review", one column
no wider than a comfortable line (v002, the owner: "Make this page beautiful,
and remove some of this duplicate text and reduce the wall of text feel"): the
title; "N pending comments" with the blocking-feedback chip at its end; the
comments in one hairline box, a row each with its file (faint when it repeats
the row above), its lines in the code font and the highlight's ink, and its
first line of words, each row a button that goes to the comment at its line
in Review and each with a Delete that asks first, naming the comment; the
summary in the same box, optional while the review carries line comments; the
three verdicts **Comment**, **Approve** and **Request changes**, which submit
the review at once, each as its own verdict, and are each enabled only when
the core says the review can be submitted so (Request changes waits for a
summary, Comment for a summary or a line comment; a disabled one says why in
its tooltip). On a pull request the signed-in account opened, Approve and
Request changes stay in place but are off, each saying "You can't approve
your own pull request" or "You can't request changes on your own pull
request", then "GitHub lets its author leave only a comment"; the core decides
it from the account's login and the author's, compared without ASCII case as
GitHub compares them, and an unknown author changes nothing. Compose review
then reads "Comment…". If GitHub refuses an author's verdict anyway, the page
says "Not published: GitHub doesn't let you approve your own pull request"
(or request changes on it) and keeps the summary and comments for a Comment
([[BPR-1853]]). "Nothing is published until you submit." said once, with
**Discard review** quiet at the end of the same line, in red words with the
red tint only under the pointer; and "Pull request and account", a disclosure
closed by default, over the host, head and account. The status line shows only
an outcome; Check status shows only when it can act. No separate Submit review step remains: the verdict
pressed is the one submitted, and a verdict's own tooltip already says what it
does before it is pressed. Submit sends one GitHub review whose comments are
exactly the pending drafts (lines, ranges and both sides). Every carried draft
is held for that submission before anything is sent, and is marked published
only when GitHub's review list and comment collection show the review with
exactly those comments; a refusal returns each to pending with its text, and
an unknown answer keeps each held, with its text, until Check status settles
it. When GitHub confirms the review, on Submit or later through Check
status, the page closes and returns to the view Finish review was pressed in
(Review or Discuss), and the status bar says "Review submitted with N
comments" (v002, the owner: "once the review is submitted I just want it to
close and return to the PR"); a refusal or an unknown answer keeps the page
with its words. Discard review asks first in the shared question, naming how
many pending comments it deletes ("Discard your review and its N pending
comments?"); confirmed, it deletes every pending comment of the review and its
summary, and the page closes.

The pending comments take an extended selection ([[BPR-1719]], the
owner: "multi select comments and copy to clipboard to get the file line and
full comment for all selected"). A plain click selects one row and opens
nothing, as before; Shift with a click selects from the last row picked to
that one; Cmd-click (Ctrl-click elsewhere) adds a row or takes it out; Up and
Down go row to row and select the row they reach, and with Shift they select
more; Cmd+A (Ctrl+A) selects every row. A selected row has a firmer wash than
the pointer's and a bar in the highlight colour at its leading edge, apart from
the focus ring. Cmd+C (Ctrl+C), and **Copy** after a separator in the row menu
(right-click, the menu key or Shift+F10), copy the selected comments as plain
text in the page's order, or the focused row's comment when none is selected.
Each comment is a header line, then the whole comment as written, with its
trailing line breaks dropped, and a blank line between comments:

```text
src/engine/renderer.cpp:431
question: Where does 0.01 come from?
It looks arbitrary.

src/engine/renderer.cpp:434-435 (LEFT)
nit: scale could be constexpr.
```

The header is the full path and the one-based line, or `start-end` for a
range, with " (LEFT)" for a comment on the base side. A review carries line
comments and ([[BPR-2457]]) file comments the reviewer posted on the file
while it was in progress, never a reply; a file comment's header names the
line it links. The summary is not part
of the list and is copied from its own field. A right-click inside the
selection keeps it; outside, it selects that row alone. Return, a double click
and the menu's openings still act on the one row they are on, and Tab, the
rows' names and Delete are unchanged. The rows read Cmd+C and Cmd+A ahead of
any window shortcut, and a row's accessible description says whether it is
selected and names the keys. Selecting and copying send no command and change
no draft. They work while GitHub's answer is unknown and the rows offer no
Delete, so the held comments of a review that cannot be confirmed can be kept
elsewhere. A refreshed list keeps each comment's selection. A finished review, submitted or discarded, is
never the next one: the next review starts at once with its own comments.
Return in the field is a new line. Esc keeps a
written draft as its dashed note and drops an empty one, and focus returns to
the code on the same line; opening the note writes it again. A draft on
several lines (selected with Shift and the arrows, a drag or a Shift-click)
says "Lines a–b" in its header and the bracket spans all of them; one on the
base side says "Base line N". A right-click outside the selection selects its
line first, and the menu, headed "Line N", "Lines a–b" or "Base line N",
offers Add comment (↩) and Suggest change (⇧↩) above Copy and, for the pull
request's author only (RFC-BPR-0133), Add tour stop, which adds the stop at
the end of the tour and brings the tour's tab in front at it, and, while a
stop is being written, Use these lines for stop N. They are
named for the lines when there are several ("Add comment on lines a–b").
A published thread on several lines, GitHub's `start_line` to `line`, says
"a–b" in its header and "Lines a–b" in its mark's description, and its open
wash and bar span all of them, its edge mark on the last
([[BPR-1721]]). Suggest change writes the change in the code
([[RFC-BPR-0090]]; the owner's Q1 and Q5, 2026-10-21): the head pane becomes
the Review Cycles editor over the whole head file, at the pane's geometry, and
only the selected lines are editable, washed blue with a blue edge down the
gutter beside them; the caret is at the end of the last one. The editor
follows the comparison's scroll, and a wheel over it scrolls the comparison.
An edit that would change any other byte is refused whole, the edge flashes
once and the status line says "Only lines a–b are in this suggestion. Esc
ends the edit." Enter and pasted lines grow the range, the rows below moving
down and a new row unnumbered, and emptying it leaves one row that says
"Deletes lines a–b". Ribbons that touch or follow the range are dimmed while
it is edited. In one pane the edit shows the head file alone, over the
interleaved rows, until it ends. The drawer field holds the reviewer's words
only, never a block, and "What it changes" shows the code's change under them;
the draft's body is the core's composition of the words and the block. Esc
in the code ends the edit and keeps the change, and the field keeps holding
the words; opening the kept draft again (Suggest change, its card, Return or
Comment) opens its change in the code. Typed back to the original, the draft
is a plain comment of its words. On a commit-filtered diff a suggestion whose
line changed after the diff's commit, or that GitHub resolves on no commit,
is held (owner's Q3): the range turns the reading amber, the card says why,
and Add single comment and Start a review give way to "Convert to a comment
on `<commit>`" or "Convert to file comment", which writes the words and the
change, as a ```` ```diff ```` block, as text on the same lines. Finish your
review lists a held suggestion with its reason and the same Convert, and
waits to be submitted until none is held. Outside Review,
where no code shows, the full composer still starts as a
```` ```suggestion ```` block holding the selected lines exactly. Neither key nor item acts on lines the core
refuses together, Suggest change does not act on the base side, and the menu
says why in a row under the items. Maximize (Command+Shift+M) opens the
same draft in Discuss, where the full composer lives: the conversations narrow
to a list at the left, and at the right the draft's lines with three either
side under the same bracket, and the full editor. Back to the code sits at the
top right, its arrows at the far right where the drawer's Maximize was
([[BPR-1212]] v002, the owner: "the restore (back to code) should still be in
the top right"). The same key, Esc or Back to the code
returns it to the drawer with its text and caret. The full-page comment
window is no longer a destination of its own (AC5, amended). Local projects
keep their own flow ([[BPR-1212]] Q2: B).

A thread opens in place: one at a time, pinned exactly at its line, with the
line washed amber in the code, its line number barred amber and the open card's
amber edge and notch pointing at it. The other notes make room above and
below. The open thread shows every post in posting order with its avatar,
mark, rail, unread dot and complete body, and a reply that answers anything
but the thread's first post names whom it answers. Each body reads through the
shared Markdown reader in place (RFC-BPR-0036; [[BPR-1290]] v005, after
[[BPR-1299]] found posts shown as written): headings, lists, tasks, quotes,
code, tables and links rendered, the post as tall as its content with no
scrolling of its own, wide code and tables scrolling sideways. A recognized
label header and its decorations stay as written at the front, in semibold
([[BPR-1083]]). Hovering a post or moving focus into it shows View source and
Copy source in its name row; links open through the application's admission.
Tab from the notes enters the open thread's first post, Tab walks its links
and then the next post, and in a post's text the arrows move the reading
caret, which the drawer keeps in view. The link Tab is on wears the window's
focus ring and none of its words are selected; Return follows it, and one
click follows any link whatever the post has selected. What is new is
said in the header: beside the line number a blue "N new", the closed note's
count kept while the thread is open. A New rule is never a thread's first
element: it stands only where a read post is followed by the first new one, in
place of the hairline between them and inset inside the card, whose edge runs
through it ([[BPR-1290]], the owner's v002 note: a rule under the header "kind
of looks like it belongs to the thread above it"). When the first post is
already new, the header's count and the posts' unread dots say so and no rule
is drawn. Its header row has Show line, Resolve or Unresolve, Mark read, More
(the thread menu) and Close; my draft, opened, is its composer (above). Reply (the field, or R) opens an editor in place at
the foot of the thread; the reply is the same draft the composition entry
writes, and nothing is published until Publish (Command+Return). The reply
has the composer's own label controls ([[BPR-1083]]): the label chip and its
menu (Command+L). The decoration toggles stay in the chip's menu, since the
drawer is too narrow for them beside the chip ([[BPR-1290]]). A typed `:xx:`
code stays the text typed: the owner removed the codes on 2026-10-16
([[BPR-1565]]). Comment
(Option-C) on a thread's line writes its reply in place the same way. A file-level compatibility
comment states in the open thread why it is placed at its line (RFC-BPR-0022).

Threads above or below what the drawer shows are chips on its top and bottom
edges, nearest first, three at most and then a count; choosing one opens it at
its line. The code's scroll bar carries a tick per thread, amber for the open
one, blue for one with new posts, outlined for my draft. A plain press on the
bar pages or drags as any scroll bar does; Shift-click on a tick scrolls the
code to its line and opens its thread, as pressing its note does
([[BPR-1290]], the owner's v001 note). Where ticks crowd, the tick whose centre
is nearest the pointer, within a few pixels of its edge, is the one chosen; its
tooltip says "Shift-click to go to line N: …", and with Shift held over it the
pointer is a hand, the tick is ringed and the tooltip shows at once, without
the hover delay a tooltip otherwise has (the owner's v002 note). A modifier key
alone does not take a tooltip away. In the code's gutter a thread's line
number keeps its place and its cell is tinted ([[BPR-1335]], owner's option
1): amber, blue when the thread has new posts, lighter when resolved, and
outlined, dashed, for my unpublished draft. Pressing anywhere on the tinted
cell opens or closes the thread, and its tooltip describes it. A selected line
with a thread says so in its accessible description, and the code's context
menu offers **Open thread** for it. Keys in the drawer: Up and Down move between threads, Return opens,
Esc closes, R replies, N opens the next thread with new posts (Shift+N the
previous), and Shift+F10 or the context-menu key opens the thread's actions.
The drawer is 375 pixels wide by default and drags from 280 to 760.

The filters are **Only new** and **Hide resolved**; the open thread is never
filtered out. Finding a conversation anywhere in the pull request is
[[BPR-1293]]'s, and pull request comments that are not on a file are
[[BPR-1294]]'s. The current comparison filters roots to the exact file. A
reviewer-selected source line narrows the selection authority's forest to the
exact diff side and line; selecting a thread drives the reciprocal code reveal
described above. The first thread the drawer makes current by itself is not a
selection: it moves no code and opens nothing, and a comparison published
again reveals only a thread the reviewer chose ([[BPR-0985]]). Otherwise every
file's first thread would take the reader's line, and a resumed reading would
lose its saved line to it. Unplaceable threads remain readable at file scope,
after the placed ones, and state why no code marker is drawn. Retained
historical navigation requires a revision identity and remains separate work;
an outdated thread is never placed against the current panes by reusing its
original line.

Discuss's Cards borrow the same notes for the centre: every thread of the
pull request (or of one chosen file) in file order under its file's heading,
with Discuss's bar's filters, each note opening in place as it does beside the
code.

**Discuss's bar** (RFC-BPR-0146; [[BPR-2577]], [[BPR-2598]]; it grew from
[[BPR-1337]]'s band, owner note 2026-10-08: "The top section of discuss could
use some beautification"). Discuss has one bar, one widget that the window
moves to the top of the layout shown: in Tree and in Cards it has the same
controls in the same order and places, the same styling and states, so ⌘J
changes nothing on it (the owner, 2026-12-09: "the top bar im talking about is
the one for cards and tree under discuss"). Overview's, Review's and Author's
bars are not it. Left to right (`core::discuss_bar_items`):

1. **Find a thread**: words, a person, a file or a line, with its key's hint
   (⌘F). Clear (Esc) empties it.
2. **The quick filters** the reviewer chose, in their order, each with its
   words and, where it has one, its count: Only new (the ring-and-dot glyph
   and the count of threads with new posts in blue), Replies to you (the
   reply arrow and the count of replies to me that still wait), Threads
   you're in (a person's head and shoulders), Hide resolved (the struck
   ring), Hide bots, and Label, Show (All, Published, Draft or Local, with
   their counts) and File as menus. File is **Pull request** and **Only this
   file**, with the file chosen in a menu right after it, whose last choice is
   **Not on a file** when something is on no file.
3. **Filters**: one menu holding every filter, grouped as Waiting on me (Only
   new, Replies to you, Threads you're in), Leave out (resolved threads, bots),
   Label, Show and File. Choosing in it keeps it open. Each row has a pin at
   its end that makes the filter quick or not, and a count where its face has
   one. It ends with Clear filters and **Edit Quick Filters…**, which opens
   Settings at the list.
4. **A pill for each filter that is on and not quick**, with its own × ("Turn
   off Hide bots"), and an Overview count's drill-down ([[BPR-1089]]) as a
   pill with the count's mark, its caption and a × ("Show every thread").
   Filters shows how many of these there are. Nothing that is filtering is out
   of sight.
5. **Clear filters** as a funnel icon while anything is chosen; it clears
   Find, Label and Show too. Then, trailing, the counts in semibold numbers
   with quieter words ("39 threads  27 unresolved"), **Collapse all** and
   **Expand all** (Overview's two double-chevron icons), and the **Tree |
   Cards** switch at the right end.

The bar is one row when it fits with Find at its least width and two rows
when it does not, decided from the row's measured width
(`core::discuss_bar_rows`), never by letting a chip shrink or lose its words:
above, Find, the counts, Collapse all, Expand all and the switch; below, the
quick filters, Filters, the pills, a drill-down and Clear filters, which row
wraps again only when it must. On one row Find gives a new pill its room, so
Filters may move left and never moves right. Chips keep [[BPR-1337]]'s faces:
30-pixel chips with a 7-pixel corner, a hairline edge, the glyph dimmed when
off and the signal's soft fill when on; Only new and Hide resolved keep their
words here, while beside the code they stay two icons. Each chip's tooltip and
accessible name say whether it is on.

Every control filters both layouts, with one meaning (`core::discuss_lists`
decides what is listed): Find, Label and Show narrow Cards to the threads Tree
finds, and Replies to you, Threads you're in and File narrow Tree as they
narrow Cards. Under any combination both layouts list the same conversations,
save the runs of bot comments Cards folds under Hide bots. Hide resolved
leaves resolved threads out of both; with it off Cards still folds a file's
resolved threads into its heading. In Cards my drafts and Local comments are
one-line notes in their file's place, after its last thread and under a
heading of their own when the file has no thread (one on no file comes last),
labelled as their Tree line is (the dashed tag, Not in review in amber, its
line, its first words); pressing one goes where Return on its line goes, and
Cards' arrow keys pass over them. Under Only this file Cards keeps its
one-file list (the file's threads beside the code, its drafts as cards for
the shown comparison), and Cards keeps the thread that is current listed while
filters change, as it always has; Tree does neither. A Local comment on the
pull request itself is not listed in either layout.

Only new, Hide resolved, Hide bots, Replies to you and Threads you're in open
the next pull request as the reviewer last pressed them, as one choice for
Discuss with its layout ([[BPR-1844]], [[BPR-2492]], [[BPR-2494]]; owner,
2026-12-03: "same as all other filter options"); Find, Label, Show, File and a
drill-down are not remembered. A profile from a build with a Threads page
keeps Discuss's remembered filters, takes Threads' where only Threads had a
choice, and turns Hide bots on when the choice it took had its own bot filter
on. Every control keeps its accessible name ("Find a thread: words, a person,
a file or a line", "Whole pull request", "Thread file scope", "Only new",
"Hide resolved", "Hide bots", "Threads you're in", "Replies to you", "Clear
filters", "Show every thread", "Threads summary") and has a tooltip. The
counts' accessible text is the whole sentence, with the pathless-content note
in File scope. A focus ring shows on keyboard focus only.

**Quick filters in Settings** (RFC-BPR-0146, the owner, 2026-12-07: "Could we
do something like filters menu but let you select quick filters which also
show up in the one row bar, maybe as a settings option"). Settings › Comments
has a Discuss group with **Quick filters**: one list, ticked rows first in the
bar's order with a grip, a rule, then the rest; drag, or ⌥↑ and ⌥↓, to
reorder, as the Overview chips list is built. (The RFC named Settings ›
Reviews & queue, renamed before it was built.) It is a setting of the
profile: ticking, unticking or reordering changes the bar of every open window
at once, and it is kept across a relaunch (workbench settings schema 43,
`quick_filters`, stable filter IDs separated by commas; an unknown or repeated
ID is dropped and the rest kept, `core::read_discuss_quick_filters`). Which
filters are on stays each window's own. A fresh profile has Only new, Replies
to you, Threads you're in and Hide resolved; with none ticked the bar is Find,
Filters and the pills. The quick filters are not in the portable settings
export. The availability line's ordinary count
("34 review threads available.") moves into the counts' tooltip. Any other
availability line (threads unavailable, public preview) stays shown above the
bar. Beside the code the filters are the tab row's two icon toggles, drawn as
Discuss's chips at the size of the row's icon tools (owner, 2026-11-24: "it's
not obvious when its on or off still, there is a dimmed version for off from
discuss look to that for inspiration"). Off is an empty hairline box around the
glyph dimmed to 4:1 on the drawer. On fills the box toward the accent inside an
accent edge held to 3:1, with the glyph in the whole ink; the same glyph on and
off differs by at least 3:1 in each built-in theme. Under the pointer an off
toggle shows a quiet grey face and the whole ink, never the accent. Keyboard
focus draws the two-pixel ring on either state and a click draws none. A
disabled filter is a bare glyph, as a disabled arrow is. Each tooltip ends with
": on" or ": off", and accessibility reports the checked state. The boxes stand
four pixels apart and clear of the Previous and Next comment arrows, which stay
bare.

### The thread map

The drawer no longer draws a thread map (owner verdict on [[BPR-1290]]'s
inline drawer prototype, 2026-10-06: "I like it"). A deep thread is read in
place, every post in posting order, and a reply that answers anything but the
first post names whom it answers. Finding a conversation across the pull
request, which is what the owner wanted the map for ("Not to move around a
single conversation, I mean to find the right conversation"), moves to a view
of its own, [[BPR-1293]].

The Treeverse-style map the owner chose on 2026-08-21 ([[BPR-0418]]) was kept
as a widget, `github_thread_map`, for BPR-1293 to reuse. Threads (now
Discuss's Tree) drew a thread's branches as rows instead, as prototype v2 does, so the map was
not reused and is removed with its tests ([[BPR-1293]]). What it held is kept
where it applies: the finder lays rows out in pre-order with an explicit stack,
traces the path from the first comment to the picked post in amber, and an
unexpected shape (a parent that is absent, later or itself) costs nesting,
never a post.

Selection still has one owner: the drawer's conversation model and its
current index, which the code reveal, the anchor marker, the reply target and
the defect surface read. The notes hold no selection authority of their own;
opening one sets that current index.

## Profile storage and privacy

The profile Settings shell mounts **Storage & privacy** independently of GitHub
sign-in. **Preview diagnostics** renders the exact frozen metadata document;
**Export preview…** chooses a new local file. Existing files are refused and
there is no upload action. Seven actions follow core command projections; status
updates preserve an unchanged preview's selection/scroll and never reset the
review models.

**Prepare diagnostic cleanup…** and **Prepare profile purge…** warn that all
work in that profile stops and unsaved work must be finished first. Preparation
deletes nothing. A second confirmation binds the displayed profile and complete
prepared inventory; Cancel is default/Escape at both stages. An authority or
selection change dismisses a stale dialog. Cancellation after preparation does
not restart the profile, and an irreversible failure can require recovery.

**Troubleshooting** ([[BPR-1602]]) closes the page: Clear caches, Reset
settings, Reset review data, Reset connections and Reset everything, each a name, one short line and
a button. Its confirmation lists Removes and Keeps side by side, gates the two
destructive resets on an acknowledgement, and offers a copy of the removed data
first. A confirmed reset closes and reopens the profile's windows; the reopened
status bar says what was reset. Reset connections, above Reset everything,
signs the profile out and stops it using GitHub CLI while keeping its other
data; Reset everything signs out too ([[BPR-1858]]). Each names the app's
sign-ins with their saved tokens and "This profile’s GitHub CLI connection" in
Removes and GitHub CLI's own sign-in in Keeps, asks no acknowledgement for
Reset connections, and reopens at Sign in to GitHub. A profile that cannot open offers the same
resets in a start-up dialog.

The terminal distinguishes local export, cleared diagnostics, purged/stopped
profile, cancellation, refusal and recovery-required cleanup. Residuals include
shared registry/updater data, exports and sibling profiles. Follow the
[operator steps](../development/storage-and-diagnostics.md) and
[typed maintenance contract](../architecture/release-maintenance.md). Component
rendering/public-path evidence does not supply the still-pending complete native
accessibility, vault, purge or uninstall qualification.

## People's avatars

[[BPR-1583]] (owner, 2026-10-17: "It's weird that people have coloured icons
in Threads but they're not coloured in Overview."). A person, a team or a
GitHub owner is drawn by one avatar everywhere: Discuss's Tree and the Comments
drawer's notes and reply faces, the open thread's posts, the reply
composer's own face, Discuss and the thread finder, Overview's participants
and review requests, Home's account chips and group headers, and the
Settings account card with its GitHub CLI accounts.

- **Colour.** An identity keeps one of ten tones on every surface. Its slot is
  FNV-1a over the login with ASCII letters folded to lower case (logins are
  case-insensitive), then MurmurHash3's 32-bit finalizer, modulo ten; a team
  is keyed on `organization/slug`, a repository group on its owner. The tones
  are ten hues round the wheel with the muddy yellow band left out. On a light
  ground each is a deep fill with white initials; on a dark ground a light
  fill with initials in the hue's own near-black. Every fill stands out from
  the window and base of all four built-in themes at 3:1 or more, and its
  initials read at 7:1 or more, which is the high-contrast text minimum as
  well as the standard one. A custom theme whose grounds a tone does not clear
  moves the fill a sixteenth at a time towards black on a light ground or
  white on a dark one until it does. No identity (a signed-out account, a
  hidden reviewer) is a neutral grey face with `?`.
- **Initials.** The name is split at every ASCII character that is not a
  letter or digit, after a trailing `[bot]` is dropped; the first character of
  the first word, and of the second when there is one, upper-cased:
  `tbutler` is T, `reviewer-four` is RF, `dependabot[bot]` is D. A team is
  initialled from its slug, a repository group from its owner.
- **Shape and size.** A person or an account is a disc; a team, or an owner
  that is not one of the queue's accounts, a square with a corner radius of 0.22
  of its side. Each surface keeps its own size (18 px on notes, posts and
  Overview's rows, 14 px for reply faces, Home's line height, 32 px on the
  account card); the initials are bold at 0.53 of the side for one letter
  and 0.44 for two. Mine carries a one-pixel ring two pixels outside the
  disc in the placeholder ink, on Discuss's Tree and Overview alike.
- Settings › Profiles keeps its neutral letter tile: a profile is not a
  person. On Home a person's colour is the person's own; rows, bands and tags
  keep colour for state.
- **Pictures** ([[BPR-1807]]; owner, 2026-10-28: "Is it possible to show users
  real avatars from GitHub/GHES instead of our made up color ones? Maybe offer
  a setting to go back to the current ones?"). With **Appearance > People >
  Avatars** on GitHub pictures, the default, a person in a pull request's
  window shows their own picture from that pull request's server, masked to
  the same disc, with mine keeping its ring. The coloured initials show while
  it loads, when it cannot be fetched, offline, signed out, and for a name
  that is not a GitHub login; a team keeps its square. Coloured initials
  never fetches a picture. Home's account chips and group headers and the
  Settings account card keep their initials: they may name an account on a
  server other than the pull request's.
- **How a picture is fetched.** Each face asks its window for its login at
  the device pixels it covers; the window asks once per login and size at
  the end of the event-loop turn. The core admits the login (1 to 39 ASCII
  letters, digits and hyphens, not starting with a hyphen, optionally
  `[bot]`) and builds the address: GitHub.com's
  `https://avatars.githubusercontent.com/<login>?s=<n>`, never with the
  credential. On GHES with the profile's credential the window first asks
  the server's avatars API, `https://<host>/api/v3/enterprise/avatars/<login>?s=<n>`,
  which takes the API token and so answers under private mode, and asks
  `https://<host>/<login>.png?size=<n>` once if that gives no picture
  ([[BPR-1845]]). A GHES profile signed in through the GitHub CLI asks the
  same two addresses in the same order, the first through the shipped avatar
  helper, which takes `gh`'s token for the host in its own process, so the
  application never holds it ([[BPR-1846]]); gh missing or signed out sends
  it straight to the second. Any other GHES profile without the credential
  asks only the latter. The credential goes only to the host itself. Every hop, redirects included, is
  held to the host's avatar origins (`avatars.githubusercontent.com`; the
  GHES host or `avatars.<host>`). The size is the smallest of 32, 48, 64, 96,
  128 and 192 that covers the face. The fetch runs on the profile's image
  lane, shares its four-fetch concurrency, decoder and caches, and is bounded
  at 1 MiB and ten seconds; at most 64 pictures wait per window. A picture
  is kept in memory and on disk under the host, account, login and size, so a
  restart shows it without asking; changing account or host forgets the
  window's pictures.

## Command placement

Review submission actions remain visible in a persistent action region but do not displace file/change navigation. RFC-BPR-0052 makes that region the review bar. Private receipt progress stays available through the compact keyboard-operable popup beside Review details. Destructive or shared mutations require clear target and state presentation.

## Empty, loading, and failure states

Every pane has explicit loading, canceled, permission-denied,
unsupported-capability, unavailable-revision, binary, oversized,
authorization-required cache, and retry states. Cached private content never
opens for an unauthenticated or different account. No spinner may conceal a
permanent error.

**No file open** ([[BPR-1287]]). With a pull request open and no file
comparison chosen, the comparison area shows no empty panes and no line
numbers. It says "No file open", how many files there are to choose from in
Files, and that ⌥⌘↓ (Next file) opens the next one, with two buttons: Open first
file, which is Next file's own gesture, and Show files, which opens the Files
drawer and focuses it. A pull request with no actionable file says "No files to
read" and offers no Open first file. The comparison tab and the status line say
the same; a reason the host gives (a refusal, an invalidated comparison) is
still shown as before. The review details still open below on request.

Owner hand-back 49 amends the review bar's last width yield: when compact
positions still cannot fit, their numbers yield into the tooltips. File and
Changes remain before their arrows, joined by a separate accent rail.

### The loading-state pattern

[[BPR-1576]] (the owner, 2026-10-17: "We need a clearer visual signal in panes
when data is not yet ready. Be that dimming what's there or showing loading
spinners or whatever you think the base visual UX design is", and "This is
especially true of the overview page when opening a PR"). This is the
application's one way for a pane to say it waits on data. New panes and the
redesigns that follow reuse it rather than inventing a spinner of their own.

The core decides the look (`core::decide_pending_look`) from a pane's real
facts only: whether its own read, preparation or decode is loading or failed,
whether accepted content is already on screen, whether that content is only
part of what is coming, and how long the wait has lasted by the presenter's
monotonic clock. Nothing is shown from a timer that fakes progress. Qt draws
the look with `qt::pending_veil`, laid over the pane rather than placed in its
layout, so nothing under it moves.

| Look | When | What the pane shows |
|---|---|---|
| Placeholder | A first load, before 400 ms | Faint bars in the content's own shape (rows, prose, code beside a gutter, name and value pairs, thread cards, people), with the words line held empty above them. A load faster than this never flashes a spinner. |
| Loading | A first load, from 400 ms | The turning mark and one line naming what loads ("Loading the file list: 2 files reported…") above the placeholders. |
| Slow | Any wait, from 6 s | A second line saying what the read still waits on, from its own progress ("Still waiting for GitHub: the changed files, 3 pages so far."). |
| Quiet | Content on screen and more coming, before 400 ms | The content exactly as it is. A refresh's own control has already answered the gesture ([[BPR-1575]]). |
| Refreshing | Retained content being replaced, from 400 ms | The content kept readable under a light wash of the pane's own ground, and a two-pixel rule along the pane's top edge in the accent that sweeps; slow, a plate at the top right says what it waits on. Nothing is blocked. |
| Partial | Part of the content shown, the rest coming | The arrived part at full strength, never dimmed, and a plate at the pane's foot with the turning mark: "Counting comments by file…", "Colouring syntax…". |
| Failed | Nothing to show and the read failed | One sentence in place of the content, with the theme's failure ink on its ringed exclamation, and Retry under it. |
| Failed, retained | A refresh failed over retained content | The content at full strength under a strip in the failure ink with the sentence and Retry; only the strip takes the pointer. |

Placeholders, the plate and the wash are mixed from the pane's palette and
ground; the failure mark is the theme's failure ink, so the pattern follows
Light, Dark and both high-contrast themes. High contrast draws no wash and
stronger placeholders. When the system asks for reduced motion the turning
mark stands still and the rule is dashed rather than swept; a platform with no
such setting turns. A waiting pane is busy to assistive technology from its
first moment, before anything is drawn, and names what it waits on; its
revealed start, its slow wait, its end and any failure are each announced
once, politely, by the pane that the reader is on. A wait that never showed is
not announced. A line that already says its wait in words, such as the
Updates line's readiness, carries the turning mark alone
(`qt::pending_mark`) in a place its words always keep.

[[BPR-2180]] (the owner, 2026-11-14: "Hey can we do more graphics like the main
pane loading for other parts that are loading in?") added two shapes and one
option, and adds no shimmer or other motion:

- **Thread cards** (`cards`): a faint outlined card per thread, as the
  Comments drawer draws one, with the feedback rail at its left, the author's
  face, a name and an age on its first line, and two lines of what was said
  under the name.
- **People** (`people`): where the place is one line high, three faces in a
  row and the line beside them; where it is taller, a roster with a face, a
  name and the person's standing on each row.
- **Words beside**: a pane whose heading already says its wait ("Loading
  pending comments…") draws its placeholders in the words' place and no words
  of its own. Assistive technology still hears them, and a failure is still
  said in place.

Where it applies:

- **Overview**, section by section. Opening a pull request (and opening
  another in the same window), the title and its summary line, the
  description, the file table and the side column (merge, waiting on,
  participants, since my last review, checks) each wait on their own. The
  title and description show as soon as GitHub names them; the file table
  shows one placeholder row per file GitHub reported and says how many; the
  side column waits for the accepted review; the comment counts by file are
  the last part and are said as partial. The files say once, politely, when
  the Overview is ready. [[BPR-2180]] (the owner, rejecting People alone on
  2026-11-14: "It feels like there should be more that one section on the
  status drawer with separate loading."): the side column is never covered
  whole. Each section stands in its place under its heading from the first
  answer and waits over its own body in its own shape: Needs attention as
  pairs until the merge state arrives, My review as pairs until the accepted
  review, Checks as rows until the check results, and People as faces (its
  roster as faces and names) until the reviewers. The column's plate at its
  foot names what is still coming.
- **The comparison panes**: code placeholders while a file comparison loads,
  then "Colouring syntax…" as partial until its classification is adopted or
  fails. The status above the panes still says the outcome.
- **The Files drawer**: rows while the first read runs. [[BPR-2180]]: once
  the Overview lists the files GitHub reported, the drawer lists the same
  files by path, readable, and its plate says "Files open once the review has
  loaded…"; the accepted review's rows replace them. A file clicked among them
  is remembered ("Opening a.cpp once the review has loaded…"), the comparison
  pane waits for it at once in the shape of code, and it opens when the
  review lists it. [[BPR-2191]]: the workbench host holds that pending open,
  tied to the review that reported the file, and opens it as the reviewer's
  selection once that review's own rows are accepted; a newer review, another
  selection or a read that ends with no review cancels it. The window shows
  only the pending open the host publishes. A read that ends with no review
  takes its reported files back. A file activated on the Overview while the review loads goes to
  Review at once, where the comparison waits for it in the shape of code
  until it opens; no drawer opens by itself when the load ends (a layout
  restored only once the workbench is active opens none over a Review the
  reviewer has already entered). Which parts a first read has shown is the read lane's decision
  (`core::github_loading_readiness`), published by the read host; each pane
  maps its own part. **The Comments drawer
  (and Discuss's Cards, which shows the same panel) and Discuss's Tree**: thread cards while
  the first read runs ([[BPR-2180]]).
- **The private tour**: stop cards under its head while it loads
  ([[BPR-2180]]).
- **Finish review**: while its pending comments are read, their place is held
  under the "Loading pending comments…" heading with three comment rows, words
  beside ([[BPR-2180]]).
- **The repositories drawer and Home's list**: rows while the queue restores;
  on Home, "Finding my pull requests in 2 saved repositories…" while personal
  discovery runs with nothing listed yet, refreshing over the rows already
  listed, and a failure with Retry when it failed with nothing listed.
- **The review under a refresh**: one veil and one rule across the drawers and
  the centre, under the review bar. [[BPR-1851]]: once a refresh at the same
  head has brought the review threads (the file on screen and its
  conversation are then up to date), the veil and rule give way to the partial
  plate at the review's foot, "Refreshing comments and checks…", until the
  refresh ends. A refresh whose head moved keeps the veil to the end.
- **The Updates line**: the turning mark before its loading and preparation
  words. **The status bar's line** carries the same mark while it says the
  pull request's read or its comparisons being prepared; its words keep the
  mark's place whether it turns or not ([[BPR-2180]]).
- **Markdown images**: the reserved plate holds the still turning mark before
  the alternative text while the image loads.

## Comments on several lines

[[BPR-1212]]. A pull-request draft anchors to a first line, a last line and a
side. The anchor stays the last line, which is GitHub's `line`; the first is
`review_comment_draft::StartLine`, GitHub's `start_line`, absent for one line.
A range is a new comment on the right side whose first line precedes its
last; a reply has none, and answering a thread drops a draft's first line.
The host refuses any other range before publication, and the GitHub adapter
refuses it before the wire.

Publication sends `start_line` and `start_side` after the single-line fields,
in the same sorted key order; a single line sends exactly the bytes it always
did, and its idempotency key is unchanged. A range's key and wire fingerprint
differ from its last line's. GitHub's answer is the range's receipt only with
the exact first line and side, and a single line's only without them. A range
never falls back to a file comment with one line's link: GitHub's refusal of
it is `incompatible_body`, with the text kept. A stored draft on several lines
is version 2 of the private draft record, with its first line after the
version 1 fields; single-line drafts keep their version 1 bytes, and every
earlier row reads as one line.

## Source-line comments outside a hunk

Use the same line gesture, draft editor, Publish control and pending announcement
on changed and unchanged current/right lines of a changed text file. Publication
selects the canonical returned conversation at its exact semantic source line
after refresh. The reviewer does not select a representation. A required file
fallback for line-only suggestion syntax reports typed incompatibility before
any file POST; it does not silently remove suggestion semantics.
Before Publish, a small mark beside it says whether a body's suggested change
goes to GitHub as its own suggestion on this line or is text only there, and
after such a refusal it marks that exact line text only (BPR-1084; the
Conventional Comments delivery contract, "Suggested changes").

A compatibility conversation normally shows reviewer prose. Its collapsed
**Support details** explains that GitHub stores a file review comment and the
visible code link supplies placement. The disclosure is keyboard operable and
accessible; expanded text can require scrolling in a narrow drawer. Native and
file subjects use the same focus and selection behavior. Three-scale, three-theme
rendered evidence is in the [RFC-0022 ledger](../verification/RFC-BPR-0022.md).
The owner admitted measured placement in place of an exact unsupported response
contract on 2026-10-22 ([[BPR-1735]]: "Accept option P (hold off-hunk comments
before Submit and publish them as file comments; single Publish goes straight
to a file comment), plus marking a refused single comment rejected. Build it.").
On the Whole PR diff, and on a filtered diff's sides that are GitHub's own, the
core places a line as a line comment only within three lines of a change of the
merge base to the head on its side, the rule measured on BPR-Test #116 to #119
and #124. A line more than three lines from a change is commented natively only
when GitHub has accepted such a comment for this profile, repository, server
version and operation. Without that, a single comment is posted as a file
comment that links to the line, after at most one native attempt for an unknown
server, and a review holds it. Support is learned only from GitHub's own answer
to a comment, never from the host's name, product or version; a new server
version forgets it ([[BPR-1736]], owner decisions of 2026-10-22). On a
commit-filtered diff such a line is the file comment as before. On the Whole PR
diff, before Publish, the editor says "GitHub can't place a comment on this
line. It will be posted as a file comment that links to the line." once GitHub
refused such a comment there, and "GitHub may not place a comment on this line.
If it refuses, the comment is posted as a file comment that links to the line."
while nothing is learned; a line GitHub accepted carries no mark. A published
native thread at a line the core places outside the diff says in its Support
details "GitHub accepted a comment outside the diff on this server." When the
placement arrives, the open card updates that note and keeps the reader's text
selection, context menu and position. The server
card's Details say, for the profile the card speaks for, the newest entry on its
host that the core finds current, in any repository: "Comments outside the
diff: accepted (learned 22 Oct from owner/repo, GitHub Enterprise Server
3.23.1)", "not accepted (learned …)" or "not known yet". The server named is the
one whose answer taught the fact, never the card's host, and the line never says
what a version supports ([[BPR-1739]]). GitHub.com's
refusal posts the file comment at once; a refusal BetterPullReview could not
classify says "GitHub refused a line comment here. Publish as file comment?",
keeps the draft, and the next Publish posts the file comment. Start a review
refuses such a line unless GitHub accepted one. A comment already pending in a
review that the core places outside GitHub's diff is held, unless GitHub
accepted such a comment, as a suggestion GitHub cannot apply is held
(RFC-BPR-0090): its row on Finish your review and the comment
itself say why in the reading amber and offer **Post on file**, and Comment,
Approve, Request changes and Submit wait until none is held. The warning's
actions are worded to fit one row at the drawer's default width: **Move to
line N**, **Place nearby** (the agent's, in its accent) and **Post on file**
(the owner, 2026-12-01). [[BPR-2457]] (the owner, 2026-12-01: "File comments
should be allowed to be added to the pending review instead of posted
immediately"): while a review is in progress (drafts held for Start a review
or Finish your review), Post on file makes the comment a file comment of that
review, linking its line, posted when the review is submitted; with no review
in progress it posts the comment at once, on its own, as before. GitHub's REST
review takes no file comment, so a review carrying one is sent as GitHub's
pending review: created with its summary and line comments, each file comment
added as a file thread (GraphQL `addPullRequestReviewThread`, `subjectType:
FILE`), then submitted with its verdict. Only the submit publishes; an attempt
that cannot finish deletes its pending review, and a recovery never submits
one. A server that refuses a file thread (an older GitHub Enterprise Server)
has the review reported not published with nothing posted; for the rest of
the session its file comments in a review are held with Post on file, which
then posts on its own. [[BPR-2323]]: a suggested change needs a line GitHub
attaches it to, so on the file it can only be code. Where Post on file is
offered for a comment holding one, the warning adds "On the file, its suggested
change becomes a code block, without Commit suggestion.", and Post on file
first rewrites each suggestion fence to the file's language (one edit of the
field) and then posts or adds it; the refusal advice after an unclassified
refusal or an `incompatible_body` names Post on file instead of plain Publish,
which cannot succeed for a suggestion. A range outside a
hunk is held with no action: it is deleted or written on one line. A review
that carried such a line because GitHub had accepted one, and that GitHub then
refuses for a line it can't place, is reported not published; the learned fact
drops to not accepted and the comment is held. A native
single comment GitHub refuses with a fully received 4xx is reported not
published with GitHub's reason, and can be published again. With the merge
base unknown or the file's lines unread nothing is inferred, and Publish is as
it always was. The UI does not infer support from host name or version.

## Draft status on Home

[RFC-BPR-0067](../rfcs/RFC-BPR-0067-home-draft-pull-requests.md) adds a neutral outlined **Draft** chip immediately before a draft PR’s identity/title in every queue section and Recently viewed. It uses the row’s native font and ink, selected or not, remains complete while the identity/title wrap, and adds no action or keyboard stop. Accessible row text says draft pull request before its identity. Only last accepted exact-authority metadata establishes it: ready removes it, unknown (including older stored entries) has no chip, and cached rows retain it under existing freshness reporting. Account chips, Reviewing, attention, actions, opening and authored section placement retain their behavior.

## My review on Home rows

[[BPR-1718]] (the owner, 2026-10-21: "On the home page I would like to
know if I have approved a PR. Right now they go to following and I don't
really know that I took action."). A queue row whose pull request I have
reviewed leads its second line with a **verdict chip**: my latest review's
verdict, in the second line's font, in a thin neutral outline with the Draft
chip's small radius. Its mark and word are:

| My latest review | Chip |
|---|---|
| Approved, on the current head | a check in the theme's accepted ink, "Approved" |
| Changes requested, on the current head | a plus over a minus in the theme's defect ink, "Changes requested" |
| Comments only | a speech bubble in quiet ink, "Commented" |
| Any of these, with commits pushed after it | the mark in quiet ink, and " · new commits" after the word ("Approved · new commits") |
| Dismissed, with nothing after it | no mark, "Review dismissed" in quiet ink |

The word says the verdict without colour. The mark's colour is a second,
narrow exception to colour meaning state on Home, in the same accepted and
defect inks as lines added and removed. A selected row keeps the mark's
colour ([[BPR-2515]]). The chip is complete and never elided. The second line's text
begins beside it and wraps back under it to the row's left edge, so a narrow
row keeps its whole width for the text. A row with room for fewer than twelve
characters beside the chip gives the chip a line of its own, with the text
below it. It adds no action and no keyboard stop. Hovering it shows "You
approved this on 14 Oct 2026." ("You requested changes on…", "You commented on
this on…"). With new commits the tooltip adds "New commits were pushed after
it." A dismissed review says "Your review from 14 Oct 2026 was dismissed." The
row's accessible name ends with the same sentences. With no submission time
read, the date is left out ("You approved this.").

The core decides the verdict (`core::my_review_for`) from my submitted reviews
in the order GitHub returns them. A comment-only review never replaces an
approval or a change request: GitHub keeps the earlier verdict standing. The
latest of Approved, Changes requested and Dismissed wins. A dismissed review
leaves no verdict, so it never shows as approved, and a comment after the
dismissal shows as Commented. Pending reviews are not mine to count until
they are submitted. "New commits" means the verdict's own review names a
commit other than the current head. An unknown commit says nothing. The
retained read that already supplies Home's submitted-review evidence
(`ListHomePullRequests`, or the REST reviews) supplies the verdict too. It
adds `submittedAt` to the batched query and no request. The verdict is stored
with the row's other facts (queue facts version 3) and survives a restart.
Opening the pull request keeps it, and the next retained read replaces it.
Sections are unchanged. An approved pull request with nothing new stays in
Following, and one with new commits is still "Changed" in Needs me, carrying
"Approved · new commits".
