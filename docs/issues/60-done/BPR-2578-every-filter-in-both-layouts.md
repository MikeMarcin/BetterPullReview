---
schema: "implement-rfc.card.v1"
id: "BPR-2578"
title: "Every filter in both layouts"
status: "Done"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2577"]
metadata: {"criteria":["AC02","AC08","AC10"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0003"}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"command","detail":"core_discuss_listing (1024 combinations on bot-threads-v1 as a model) and application_discuss_every_filter_public_path_{conversations,bot_threads}_v1 (67 and 88 combinations through the composed window) pass"}},{"criterion":"AC08","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"command","detail":"application_discuss_every_filter_public_path_{conversations,bot_threads}_v1: Find, Label, Show, Replies to you, Threads you're in and File each change what both layouts list"}},{"criterion":"AC10","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"observation","detail":"bpr-2578-every-filter accepted (session 3e2798fd1ef1d829b53c66279d3981c7, decision 240e982e) on the frozen build of b3439b1c6"}}]
---

# Every filter in both layouts

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC02`, `AC08`, `AC10`.

Stage 3 of the RFC. Find, Label and Show act in Cards (a draft or local
comment is a one-line note in its file's place); Replies to you, Threads
you're in and File act in List. Both layouts list the same conversations
under any combination of filters, save the bot runs Cards folds. The stage
ends in the owner's look (AC10, Stage 3).

## Intended verification

Core tests that both layouts list the same conversations on
`conversations-v1` and `bot-threads-v1` for combinations of the bar's
filters. Qt tests through the composed window for each filter in each
layout. A frozen tests-on build for the owner's look.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No
implementation revision or passing result has been assigned. Follow the
[plan](../../rfcs/plans/discuss-absorbs-threads-v1/MILESTONES.md).

## Checkpoint, 2026-12-09 (M3, lane `claude/threads-layout-discuss-6303be`)

Claimed at `01889d886`. `frontend-design:frontend-design` was loaded before
the Qt work.

Stage 2's one bar already sent Find, Label and Show to Cards (as the set
Tree finds) and Replies to you, Threads you're in and Only this file to Tree.
What this stage adds:

- **One rule, in the core.** `core::discuss_lists`
  (`src/core/{include/bpr/core,src}/discuss_listing.*`) decides which
  conversations Discuss lists from the bar's filters. Tree's
  `conversation_finder::matches` is now that rule; the words, a label's
  members and the Within set stay facts the host decides.
- **Cards' notes (Q3).** `timeline_item_kind::note` and
  `timeline_row_kind::note`: `arrange_conversation_timeline` places each of
  my drafts and Local comments after the last row on its file, under a file
  row of its own when its file has none, and one on no file last. The notes
  Cards shows are exactly those Tree lists (`conversation_finder::listed_notes`),
  so Show's Draft and Local mean the same in both layouts. A note is one line
  labelled as its Tree row is (the dashed tag, Not in review in amber, its
  line, its first words); pressing it goes where Return on its row goes
  (`open_mine`).
- **File: Not on a file.** The last choice of File's chooser and of the
  Filters menu's File, offered when something is on no file.
  `timeline_filters::NotOnAFile` narrows Cards (a kept thread too), and
  Tree's File is the empty path. Turning File on or off now reapplies
  Cards' filters.
- Tree is rebuilt before the bar syncs, so Cards reads Tree's current list
  while Tree is hidden.

Deviations from the RFC text:

- Under File with one file chosen, Cards keeps its existing one-file list
  (the file's threads beside the code, its drafts as cards for the shown
  comparison); the notes are drawn in the whole pull request's list and
  under Not on a file. The courses compare published threads there.
- Cards keeps the thread that is current listed while filters change, as it
  did before; Tree does not. AC02's comparison allows that one thread.
- A Local comment on the pull request itself is not listed by Tree, as
  before this RFC, so it is not a note in Cards either.
- Notes are not reached by Cards' arrow keys; they are pressed.

Verification (dev, Debug):

- `core_discuss_listing` (new): the rule; notes' places; Not on a file; and
  AC02 over bot-threads-v1 as a model (its 26 threads and two comments, with
  my drafts and Local comments added): 1024 combinations of Only new, Hide
  resolved, Hide bots, Threads you're in, Replies to you, Label, Find, Show
  and File (all, Not on a file), Tree's list equal to Cards' save Hide bots'
  folds. A mutation that dropped Not on a file from Cards failed it.
- `application_discuss_every_filter_public_path_{conversations,bot_threads}_v1`
  (new): through the composed window with a saved draft and a Local comment,
  each of Find, Label, Show (Draft, Local, Published), Replies to you,
  Threads you're in and File (one file; Not on a file on bot-threads-v1)
  changes what both layouts list, and 67 and 88 combinations (every
  combination of the five toggles over the whole pull request; none, each
  alone and all under each Show and File) list the same in Tree and Cards;
  the notes stand under their file's heading; pressing the draft's note goes
  to Review. A first version that compared 216 combinations timed out at 600
  seconds once under the machine's load (it passed alone in 90); it was cut
  to these.
- `qt_conversation_cards_view` gains `test_discuss_notes_stand_in_their_files_place`.
- Passed: `core_{discuss_listing,conversation_timeline,discuss_layout,discuss_bar,view_filter_memory}`,
  `qt_conversation_cards_view`, `qt_github_conversation_panel`,
  `qt_conversation_finder_scale_{100,125,200}`, `qt_workbench_window_scale_{100,125,200}`,
  `qt_view_filter_memory_window`, `qt_composed_github_scale_100`,
  `application_discuss_{busy,top}_public_path`,
  `application_discuss_one_page_public_path_scale_{100,200}`,
  `application_{threads_im_in,replies_to_me,local_comments_found}_public_path`,
  `architecture_boundaries`, `architecture_boundary_{contract,entry_contract}`,
  `test_network_isolation_manifest` (the two new courses are pinned
  "unmeasured (registered on macOS)" in `verify_test_network_isolation.py`).
- clang-format 22 clean on every changed C++ file; `tidy.py
  --warnings-as-errors` clean on `discuss_listing.cpp`,
  `conversation_timeline.cpp`, `conversation_finder.cpp`,
  `conversation_cards_view.cpp`, `github_conversation_panel.cpp`,
  `workbench_window_discuss_layout.cpp` and
  `workbench_window_central_surface.cpp`.

### The owner's look (AC10)

- Frozen: `b3439b1c6359` (tests-on, bot-threads-v1 with the Local comments
  look; the launcher's `--check` passed, fixture agent only). Root
  `/Users/jaeger/bpr-2578-every-filter-v001.h3p4d2lq`, launch
  `python3 /Users/jaeger/bpr-2578-every-filter-v001.h3p4d2lq/launch.py`.
- Attended session `3e2798fd1ef1d829b53c66279d3981c7`, state
  `/Users/jaeger/.attended-review-state/bpr-2578-every-filter-v001-2026-12-09`,
  served over Tailscale; one Accept or Reject question
  (`bpr-2578-every-filter`).

## The owner's look, 2026-12-10 (session `3e2798fd…`)

Handed back at event 5. The owner accepted `bpr-2578-every-filter` on the
frozen build of `b3439b1c6`, with no note (decision `240e982e`).

Released: protection with `resume-development --candidate
bpr-2578-every-filter` (event 6); the review host (pids 80186 and 80196)
stopped; the root `/Users/jaeger/bpr-2578-every-filter-v001.h3p4d2lq`
removed with the freeze tool's `remove`.

The deviations listed in the checkpoint above stand as the owner accepted
them on this build; [[BPR-2579]]'s closeout carries them into the governing
text.
