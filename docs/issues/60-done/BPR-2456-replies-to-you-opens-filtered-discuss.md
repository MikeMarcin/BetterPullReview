---
schema: "implement-rfc.card.v1"
id: "BPR-2456"
title: "The Overview's replies to me are the ones still waiting, and open Discuss on them"
status: "Done"
rfcs: []
depends_on: ["BPR-0656", "BPR-1089", "BPR-1337", "BPR-1356", "BPR-1589", "BPR-1601", "BPR-2171", "BPR-2314", "BPR-2383"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"ff2c3c5ca","reservation":"docs/issues/_reservations/BPR-2456--BPR-2456--512fb6d7e1d0.json","origin":"owner, 2026-12-01: \"I should be able to click on '1 reply to you' in the overview to see the replies to me in discuss? Although more useful would be unread, unresolved, and unresponded to (by me) replies to me.\"","related":["BPR-1589","BPR-1337","BPR-1844","BPR-2314"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
---

# BPR-2456: The Overview's replies to me are the ones still waiting, and open Discuss on them

## The owner's words

"I should be able to click on '1 reply to you' in the overview to see the
replies to me in discuss? Although more useful would be unread, unresolved,
and unresponded to (by me) replies to me."

## Before

Needs attention's last row read "1 reply to you" and was words: no press, no
way to the replies. Its count came from the accepted read alone
(`project_pull_request_overview`): every comment by someone else whose
GitHub `replyTo` was a comment of mine, over the whole pull request, read or
not, answered or not, resolved or not. On conversations-v1 it said 1 where
nine replies were waiting in five threads, and it never went down.

## The rule

A reply to me **waits** while all three hold:

- I have not read it (the ledger's read state, as Only new uses it);
- its thread is not resolved (the resolution shown, my own unanswered
  resolve included);
- I have not answered it: no post of mine follows it in the thread.

It is **to me** when I wrote in the thread before it, or when it mentions me
as GitHub links a mention (`core::mentions_login`: not in code, not an
address). A pull request comment or a review summary is a conversation of one
post, so it waits when it mentions me and I have not read it. My own posts
never wait, read or not, so an answer posted on github.com counts. An
outdated thread counts as any other: its line moved, its question did not.
With no viewer, or before the ledger says what is unread, nothing waits.

`core::decide_replies_to_me` (`src/core/include/bpr/core/replies_to_me.hpp`)
decides one conversation from the viewer, the resolution and its posts
(author, body, unread), oldest first. `tally_replies_to_me` adds them up:
replies, the conversations that hold them, who wrote them. The Overview's row
and Discuss's chip both show that one decision, made over the same
conversation, so the count is what the list shows.

## Design

Loaded `frontend-design:frontend-design`. The app's palette, type and chip
language are inherited; what was designed is the words, where the control
stands and what a press does.

- **Overview, Needs attention.** The row reads **N new replies to you**
  ("new" is the app's word for unread: Only new, new replies, next new
  comment; "replies to you" are the owner's and the old row's words). Under
  it, in the faint ink the other rows use, who wrote them: "From jiayin and
  tbutler", led by "In 5 threads," when a thread holds several. The row is a
  `drawer_link_row`, as the conflicts row is ([[BPR-2314]]): the pointing
  hand, underlined words under the pointer, a keyboard stop, Return and
  Space. Its tooltip says the rule in a sentence: "Show these threads in
  Discuss. A reply waits here until you read it, answer it, or its thread is
  resolved." With none waiting there is no row, and a pull request that
  needs nothing else says Merge again.
- **The press** opens Discuss on the whole pull request with Replies to you
  on, any Overview drill-down cleared, the list at its top holding the
  keyboard and no thread opened, so arriving reads nothing. Only new and Hide
  resolved stay as the reviewer left them: a reply that waits is new and its
  thread is not resolved, so neither can hide one. One polite announcement
  says how many threads Discuss shows.
- **Discuss, the band.** A chip **Replies to you** (the reply arrow, its
  words, the same count in the blue Only new's count uses) after Fold bots,
  where a count's drill-down pill also stands. It is the band's own item, so
  a narrow band wraps it to a row of its own rather than clipping the
  filters. Tooltip: "Only unresolved threads with a new reply to you that you
  have not answered: on/off". On, Discuss lists only the conversations
  holding such a reply; the open thread is kept while it is read, as with
  Only new. Up, Down and N move among what is listed; next new comment walks
  the waiting threads and leaves the chip on. A waiting reply is never folded
  into a bots row while the chip is on. Emptied, the list says "No new
  replies to you. Clear filters to show every thread."
- **Not remembered.** Off when a pull request opens; Clear filters and an
  Overview drill-down turn it off; a thread asked for from Threads or Review
  that it would hide turns it off, and Discuss's notice says so ("To show
  this thread, Discuss turned off Replies to you."). It names things in one
  pull request, like the drill-down, so the profile's filter memory
  ([[BPR-1844]]) does not carry it.

## Change

- Core: `replies_to_me.hpp/.cpp` (the rule, the tally,
  `attend_replies_to_me`); `status_attention` gains `Conversations`;
  `decide_status_attention` no longer takes a replies count (the accepted
  read does not say what I have read); `timeline_item::RepliesToMe`,
  `timeline_filters::RepliesToMe`, `timeline_empty::no_replies_to_me`;
  `workbench_discuss_filters::RepliesToMe`.
- Application: `project_pull_request_overview` leaves replies out of
  `Status.Attention`. `SinceLastReview.RepliesToMe` (My review's "Replies to
  me", every reply to a post of mine) is unchanged.
- Qt: `conversation_cards_view` asks the core once per forest, read state,
  resolution and viewer (`replies_to_me`, `replies_to_me_in`,
  `replies_to_me_in_navigation_order`) and filters by it;
  `github_conversation_panel` has the chip, `show_replies_to_me` and the
  observer; `pull_request_overview_page` draws the row from the tally the
  window hands it (`set_replies_to_me`) laid over the projection's list by
  the core; `workbench_window` wires the two and routes next new comment.
- `docs/ux/workbench-specification.md` says the rule, the row, the chip and
  the notice.

## Acceptance

- AC1. The core decides which replies to me wait: unread, in a conversation
  that is not resolved, with no post of mine after them, to me because I
  wrote there or am mentioned; every combination of the three conditions, my
  own posts, mentions and their limits, no viewer.
- AC2. The Overview's row counts them, says who wrote them and in how many
  threads, is a link by pointer and keyboard, and is absent when none wait.
- AC3. Discuss's Replies to you lists exactly the conversations holding one
  (an outdated thread included; resolved, answered, read and strangers'
  threads left out), carries the Overview's count, and keeps keyboard
  navigation and next new comment among them.
- AC4. Reading a reply, answering it or resolving its thread takes it out of
  the count and the list without a refresh; the open thread is kept while
  read.
- AC5. Through the composed application: the Overview's row is pressed and
  Discuss shows exactly the counted threads with the chip on; a resolve and
  reads move both; a thread the filter would hide turns it off with a
  notice.
- AC6. The band and the Status drawer still fit and never pan; format and
  clang-tidy are clean on the changed translation units; the architecture
  boundary checks and the documentation gate pass.

## Verification

macOS arm64, dev preset (Debug), through CTest, on lane commit ff2c3c5ca
(rebased on main `e84d02924`).

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_replies_to_me` (`tests/core/replies_to_me_tests.cpp`: every combination of read, resolved and answered; my own posts, read or not; only what follows my last post; mentions as GitHub links them; a pull request comment; no viewer; the tally; the attention entry). `core_conversation_timeline` (the filter, the kept thread, the empty reason, a waiting reply never folded with bots). `core_review_role`, `core_workbench_interaction` (the route clears the filter). The same four in the Qt-free `core-only` preset | pass |
| AC2 | `qt_pull_request_overview_page` (`test_status_lines_are_their_own_actions`: the row's words, pointer, Return, Space, underline, accessible name and description, focus kept across a recount, no row at none, no stale count after reopening; `test_status_leads_with_my_role_and_what_needs_attention`) | pass |
| AC3, AC4 | `qt_github_conversation_panel` (`test_replies_to_you_lists_what_waits`: waiting, answered, resolved, read, outdated, stranger's and mentioned threads and two pull request comments; the chip's count and words; Down among the four; a read, a partial read, an answer adopted, a resolve shown before any read, the open thread kept; Clear filters, a drill-down, the Overview's press, the route's clear, leaving and re-entering Discuss, another pull request. `test_discuss_top_is_one_named_band`, `test_discuss_top_wraps_when_narrow`) | pass |
| AC5 | `application_replies_to_me_public_path` (`tests/end_to_end/replies_to_me_public_path.cpp`) on conversations-v1 with its recorded read state: the row reads "9 new replies to you / In 5 threads, from jiayin, tbutler and 3 more"; a pointer press on it lands in Discuss on exactly those five threads, chip on, nothing read; Resolve from a thread's menu leaves 8 in 4; next new comment twice reads two threads, leaves 2 in 2 and keeps the chip on; the Overview's row reads "2 new replies to you / From tbutler and jiayin"; Show in Discuss on a stranger's thread turns the chip off with "To show this thread, Discuss turned off Replies to you."; the last two read, the row is gone and the section is Merge. Also run under the native look (Cocoa, QMacStyle), Light and Dark | pass |
| AC6 | `qt_drawer_surfaces_fit_scale_100/125/200` (the Status drawer with the row at its narrowest and widest); `_coding-standard/scripts/format.py` (clang-format 22.1.8) on the 31 changed sources; `_coding-standard/scripts/tidy.py --warnings-as-errors` on the 22 changed translation units; `architecture_boundaries`, `architecture_boundary_contract` (dev and core-only); `scripts/verify_documentation.py` (`DOCUMENTATION_OK` on main `fdf6b1173`; see Limits for main `e84d02924`) | pass |
| Neighbours | `application_pull_request_overview`, `application_setup_destination_public_path` (its row is now "2 new replies to you"), `application_discuss_busy_public_path`, `application_conversation_read_public_path`, `qt_conversation_cards_view`, `qt_button_faces`, `qt_view_filter_memory_window`, `qt_composed_github_scale_100`, `qt_workbench_window_scale_100` | pass |

Not resealed here: the manifest pin and the case inventories, which the new
tests `core_replies_to_me` and `application_replies_to_me_public_path` join.

Renders (native look, Cocoa and QMacStyle, device pixels at 2x, not
committed): before, the Overview and Discuss in Light and Dark; after, ten
states of the course in each.

## Limits

- An answer is not sent in the composed course: the fixture serves a
  published reply as `octo-reviewer`, not as conversations-v1's viewer. The
  answered condition is proved in the core, in the panel test (a forest
  adopted with my reply) and by the fixture's own thread whose last post is
  mine.
- The count is taken from the conversation the window holds, as My review's
  "N threads with new posts" is ([[BPR-1589]]). While Review shows a
  comparison neither of whose sides is the current head, that conversation
  leaves out threads on the current head, and both counts are low until the
  window shows the whole pull request again.
- My review's "Replies to me" detail still counts every reply to a post of
  mine, read or not. It is a different number from the row's.
- On main `e84d02924` `python3 scripts/verify_documentation.py --root .`
  reports one error, in the tracker and not in this change, which touches
  nothing under `docs/issues`: `docs/issues/NEXT_ID: next_id: BPR-2454
  rewinds historical high water BPR-2455`. One commit of this lane earlier,
  on main `fdf6b1173`, the same tree's documentation passed.
- No owner look was asked. The renders named above are what there is to
  look at; a frozen tests-on build on conversations-v1 with its read state
  would show the same states live.
