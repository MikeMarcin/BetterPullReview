---
schema: "implement-rfc.card.v1"
id: "BPR-2471"
title: "Discuss lists the threads I posted in, outdated and resolved ones included"
status: "Done"
rfcs: []
depends_on: ["BPR-2456", "BPR-2171", "BPR-1356", "BPR-1808"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","reservation":"docs/issues/_reservations/BPR-2471--BPR-2471--5b77a584a0e2.json","origin":"owner, 2026-12-02: \"We had in a recent change added a filter to discuss that shows replies to you. That may be useful but I think more ocmmonly what I want to see is all threads i commented on, even if there are no new replies sometimes my comments get outdated because people make changes without posting replies and those are hard to find. Or sometimes I can't recall if I have open questions that havent been addressed. I think a combination of hide resolved (which stays a separate control) and filter to discussions with my posts or however the implementer wants to call it would solve concerns.\"","related":["BPR-2456","BPR-2171","BPR-1844"],"related_rfcs":["RFC-BPR-0028"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"],"candidate":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","attended_session":"3420c44d5d57eb8a2f18f1a948797b70"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"command","detail":"core_replies_to_me (posted_in) pass, dev and core-only"}},{"criterion":"AC2","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"command","detail":"core_conversation_timeline (threads_im_in, files_and_folds) and core_workbench_interaction pass, dev and core-only"}},{"criterion":"AC3","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"command","detail":"qt_github_conversation_panel (test_threads_youre_in_lists_mine; band, Tab order, narrow wrap) pass"}},{"criterion":"AC4","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"command","detail":"application_threads_im_in_public_path on threads-im-in-v1: 13 listed incl. 3 outdated, 11 with Hide resolved, next new keeps both, route notice; pass"}},{"criterion":"AC5","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"command","detail":"16 neighbour suites incl. architecture_boundaries and _contract pass; clang-format 22 clean on 23 files; clang-tidy --warnings-as-errors on 15 units; fixture security tests; DOCUMENTATION_OK"}},{"criterion":"AC6","outcome":"pass","revision":"92e508da44b97a1dbfc2c483c0a1b8ade0f3c59f","evidence":{"kind":"observation","detail":"Owner accepted, no note: attended session 3420c44d5d57eb8a2f18f1a948797b70, candidate threads-youre-in-filter rev threads-youre-in-v001, fingerprint 145ae9c4, decision 0743f6af-29ea-4df4-9c07-6c844ccd8323, handed back 2026-12-03T07:21:59Z, on the frozen build of 92e508da44b9"}}]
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

## Verification

macOS arm64, dev preset (Debug) and core-only, through CTest, on main
`92e508da4`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_replies_to_me` (`posted_in`: my own thread with no reply, one I answered in, case-folded login, read or not; a mention alone, a pending post, a pending post beside a posted one, no viewer, an empty conversation, an unauthored post), dev and core-only | pass |
| AC2 | `core_conversation_timeline` (`threads_im_in`: lists mine read and with nothing new; with Only new; resolved listed, then removed by Hide resolved; the open thread kept; the summary's `Mine` and `no_mine`, `no_mine_unresolved`, `no_mine_new`. `files_and_folds`: a resolved thread and a bot's comment of mine are listed, not folded). `core_workbench_interaction` (the route clears `Mine` alone and with every other filter). Both presets | pass |
| AC3 | `qt_github_conversation_panel` (`test_threads_youre_in_lists_mine`: which conversations are mine, a pending review's comment and summary not; counts and description; on lists exactly five; with Hide resolved, Only new, Replies to you; the open thread kept; the Overview's replies press, Clear filters, the route and a drill-down turn it off; not remembered; Discuss's alone; another viewer's empty list and `no_mine`; all resolved with Hide resolved and `no_mine_unresolved`; another pull request. The band test: reading order, one row, Tab order, the narrow band wraps) | pass |
| AC4 | `application_threads_im_in_public_path` on threads-im-in-v1 with its read state: chip pressed by pointer lists the thirteen, the three outdated among them; Hide resolved pressed leaves the eleven open; next new opens one of mine with both filters on; Show in Discuss on t430 turns the chip off with "To show this thread, Discuss turned off Threads you're in." and keeps Hide resolved | pass |
| AC5 | `qt_drawer_surfaces_fit_scale_100`, `qt_workbench_window_scale_100`, `qt_composed_github_scale_100`, `qt_conversation_cards_view`, `qt_button_faces`, `qt_view_filter_memory_window`, `application_replies_to_me_public_path`, `application_discuss_busy_public_path`, `application_conversation_read_public_path`; `_coding-standard/scripts/format.py` (clang-format 22.1.8) on the 23 changed C++ files; `_coding-standard/scripts/tidy.py --warnings-as-errors` on the 15 changed translation units; `architecture_boundaries` and `architecture_boundary_contract` (dev and core-only); `tests/scripts/github_contract_fixture_security_tests.py`; `scripts/verify_documentation.py` (`DOCUMENTATION_OK`) | pass |
| AC6 | Owner look, attended session `3420c44d5d57eb8a2f18f1a948797b70` (state `/Users/jaeger/.attended-review-state/threads-youre-in-v001-2026-12-02/state`): candidate `threads-youre-in-filter`, revision `threads-youre-in-v001`, fingerprint `145ae9c402b14929bc2158077b23f7afdac70557c49e4cef9a2700b7c122c108`, outcome **accept** by the owner, no note (decision `0743f6af-29ea-4df4-9c07-6c844ccd8323`, saved 2026-12-03T07:21:57Z, handed back 07:21:59Z, cursor 6). Judged on the frozen build of `92e508da44b9` on threads-im-in-v1: "Frozen from 92e508da44b9 “Discuss lists the threads I posted in (BPR-2471)” (2026-12-02T22:37:02-08:00), HEAD of main at freeze." Frozen root removed after the verdict | pass |

Not resealed here: `application_review_round_trip_composition_contract`'s
production application manifest pin. It was already stale before this card:
on `92e508da4~1` the committed tree computes `e886223e…` against the pinned
`3dae3cbd…` (set at `ebb827837`, where the same check passes), after ten
other cards' `src/app` commits. This card's `main.cpp` change (the
threads-im-in-v1 fixture name and its `--attended-read-state` allowance,
test-only) moves it to `e004abe781da7ef73e5cb40ba9982c4ea03e0a7e3c651d8788ee1533b89cded0`,
which is also HEAD's at `6c3b096fc`. Resealing to that value would vouch for
the other cards' production changes too, so it is left to whoever reviews
them. The full application and mutation-host digests are unchanged, and the
workbench case inventory is untouched (`workbench_window_tests.cpp` is not
changed). The new course is not yet in `scripts/verify_test_network_isolation.py`;
like its sibling it may need `private-test-root-refused` after a native
Windows run.

## Limits

- Discuss's card head says nothing of a thread being outdated: `thread_card::Outdated`
  also covers a thread with no placeable line, so a mark needs its own flag.
  The look names this as not in this round; it is the likeliest follow-up.
- Not remembered across pull requests; carrying it needs the stored filter
  choice ([[BPR-1844]]) widened.
- A comment of a review pending on GitHub is decided from the pending review
  node in the forest; the fixtures serve no pending review, so this is proved
  in the panel test only.
