---
schema: "implement-rfc.card.v1"
id: "BPR-2471"
title: "Discuss lists the threads I posted in, outdated and resolved ones included"
status: "In Progress"
rfcs: []
depends_on: ["BPR-2456", "BPR-2171", "BPR-1356", "BPR-1808"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","reservation":"docs/issues/_reservations/BPR-2471--BPR-2471--5b77a584a0e2.json","origin":"owner, 2026-12-02: \"We had in a recent change added a filter to discuss that shows replies to you. That may be useful but I think more ocmmonly what I want to see is all threads i commented on, even if there are no new replies sometimes my comments get outdated because people make changes without posting replies and those are hard to find. Or sometimes I can't recall if I have open questions that havent been addressed. I think a combination of hide resolved (which stays a separate control) and filter to discussions with my posts or however the implementer wants to call it would solve concerns.\"","related":["BPR-2456","BPR-2171","BPR-1844"],"related_rfcs":["RFC-BPR-0028"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
---

# BPR-2471: Discuss lists the threads I posted in, outdated and resolved ones included

## The owner's words

"We had in a recent change added a filter to discuss that shows replies to
you. That may be useful but I think more ocmmonly what I want to see is all
threads i commented on, even if there are no new replies sometimes my comments
get outdated because people make changes without posting replies and those are
hard to find. Or sometimes I can't recall if I have open questions that
havent been addressed. I think a combination of hide resolved (which stays a
separate control) and filter to discussions with my posts or however the
implementer wants to call it would solve concerns."

No open RFC owns Discuss's filters: RFC-BPR-0028, which designed Discuss, is
closed, and [[BPR-2456]] (Replies to you) was filed as a standalone card. This
card follows it.

## Decisions

- **Name: Threads you're in.** A noun phrase like its neighbour Replies to
  you, in Discuss's own word (threads); it says the predicate, I am in the
  thread, without the reader having to know whether a pull request comment
  counts as "commented". Glyph: a person's head and shoulders.
- **Kept beside Replies to you, not replacing it.** They answer different
  questions. Replies to you is what waits for me now (unread, unanswered,
  unresolved, mentions included) and is where the Overview's "N new replies to
  you" row lands. Threads you're in is everything I am part of, with nothing
  new in it. Neither contains the other: a mention can wait where I never
  posted. Pressing the Overview's row turns Threads you're in off for that
  reason.
- **What counts as mine:** a conversation with a posted post of mine: a
  thread I started or replied in, my pull request comment, my review summary.
  Read or not, answered or not, outdated or not, resolved or not.
- **What does not:** a mention alone (I did not post); my local drafts and
  unsent replies (not posts; the existing rule already keeps a thread holding
  my unsent reply listed under every filter, so a draft-only thread is not
  hidden while I am writing in it, but it is not counted as mine); a comment
  or summary of a review still pending on GitHub (only I see it; not yet
  said). A draft-only thread is therefore not "a thread you're in".
- **Hide resolved stays separate** and combines: with Threads you're in on,
  none of my threads folds (a resolved one is listed under its file rather than
  counted on the file's row; a bot's thread I answered is not folded with the
  bots), so Hide resolved alone decides whether a resolved one shows. Only new
  and Replies to you narrow further, each must hold.
- **No count on the chip.** Only new and Replies to you carry a blue count of
  what is new; a neutral count of my threads beside them would read as new, and
  with Hide resolved on it would not match the list. The accessible description
  says how many threads are mine and how many are not resolved.
- **Not remembered** across pull requests, as Fold bots and Replies to you
  are not: the stored filter choice ([[BPR-1844]]) holds Only new and Hide
  resolved, and widening its stored form is its own change. Turned off by Clear
  filters, a drill-down, the Overview's replies row, and a thread asked for that
  it would hide (with the notice "To show this thread, Discuss turned off
  Threads you're in.").
- Next new comment, with the chip on, walks the new threads among mine and
  leaves the chip on.

## Change

- Core: `decide_posted_in` and `reply_post::Pending`
  (`src/core/include/bpr/core/replies_to_me.hpp`); `timeline_item::Mine`,
  `timeline_filters::Mine` (never folds what it lists), `timeline_empty::no_mine`,
  `no_mine_unresolved`, `no_mine_new`, `timeline_filter_summary::Mine`;
  `workbench_discuss_filters::Mine`.
- Qt: `conversation_cards_view` decides each conversation once per forest and
  viewer (`posted_in`, `posted_in_count`, `posted_in_unresolved_count`) and
  filters by it; `github_conversation_panel` has the chip
  (`filter_mine_button`) and its state; `conversation_glyph::you`; the window
  routes a hidden thread and next new comment.
- Fixture: `threads-im-in-v1`, conversations-v1 with two of the viewer's
  threads outdated and two unanswered questions of the viewer's, one outdated
  (`scripts/build_threads_im_in_fixture.py`).
- `docs/ux/workbench-specification.md`.

## Acceptance

- AC1. The core decides which conversations are mine: posted posts by me,
  read or not, answered or not; not a mention alone, a pending post, an
  unauthored post or no viewer.
- AC2. The timeline filter lists exactly mine, resolved and outdated ones
  included and never folded; with Hide resolved the resolved ones leave; with
  Only new and Replies to you each must hold; the open thread is kept; the
  summary says why an emptied list is empty.
- AC3. Discuss's chip: its name, tooltip and description; on and off by hand;
  turned off by Clear filters, a drill-down, the Overview's replies press and
  the route; Discuss's alone; off on another pull request; not remembered.
- AC4. Through the composed application on threads-im-in-v1: the chip pressed
  lists exactly the thirteen threads, outdated ones included; Hide resolved
  leaves the eleven open ones; next new keeps both on; a stranger's thread
  asked for from Review turns the chip off with its notice.
- AC5. The band still lays out in reading order and wraps when narrow; format
  and clang-tidy are clean on the changed translation units; the architecture
  boundary checks and the documentation gate pass.
- AC6. Owner look (attended): the chip and its combination with Hide resolved
  answer the request. Pending.
