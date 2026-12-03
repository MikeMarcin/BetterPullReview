---
schema: "implement-rfc.card.v1"
id: "BPR-2493"
title: "An outdated thread's card in Discuss wears an Outdated mark"
status: "Done"
rfcs: []
depends_on: ["BPR-2471", "BPR-1745"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","reservation":"docs/issues/_reservations/BPR-2493--BPR-2493--8c1c6690e86a.json","origin":"owner decision, 2026-12-03: yes, build an \"outdated\" mark on Discuss cards: a review thread whose anchored code has changed since it was posted shows a clear Outdated mark on its card in the Discuss view","related":["BPR-2471","BPR-1745","BPR-0929"],"related_rfcs":["RFC-BPR-0028"],"acceptance":["AC1","AC2","AC3","AC4","AC5"],"candidate":"15dd0301c53c9f4a70165b4edfc095bedeab588b","attended_session":"f8372719b2d317b7aa4b0c160c1d45fc"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"15dd0301c53c9f4a70165b4edfc095bedeab588b","evidence":{"kind":"command","detail":"core_thread_reply (outdated_mark) pass, dev and core-only"}},{"criterion":"AC2","outcome":"pass","revision":"15dd0301c53c9f4a70165b4edfc095bedeab588b","evidence":{"kind":"command","detail":"qt_conversation_cards_view (test_an_outdated_thread_wears_the_outdated_mark: marked outdated and resolved-outdated, none on current, other-comparison and whole-file; inside card, left of check; hover tooltip; open card names Outdated) pass"}},{"criterion":"AC3","outcome":"pass","revision":"15dd0301c53c9f4a70165b4edfc095bedeab588b","evidence":{"kind":"command","detail":"application_threads_im_in_public_path on threads-im-in-v1: exactly the three outdated threads of the viewer's carry and draw the mark; pass"}},{"criterion":"AC4","outcome":"pass","revision":"15dd0301c53c9f4a70165b4edfc095bedeab588b","evidence":{"kind":"command","detail":"format_check.py (clang-format 22.1.8) clean on 7 files; tidy.py --warnings-as-errors on 5 units pass; verify_documentation.py DOCUMENTATION_OK"}},{"criterion":"AC5","outcome":"pass","revision":"15dd0301c53c9f4a70165b4edfc095bedeab588b","evidence":{"kind":"observation","detail":"Owner accepted, no note: attended session f8372719b2d317b7aa4b0c160c1d45fc, candidate outdated-mark-discuss rev outdated-mark-v001, fingerprint 93ccff20, decision 4b22a681-a775-465e-8a90-500b1fdf3343, handed back 2026-12-03T16:13:24Z, on the frozen build of 15dd0301c53c"}}]
---

# BPR-2493: An outdated thread's card in Discuss wears an Outdated mark

## The owner's decision

2026-12-03: yes, build an "outdated" mark on Discuss cards. A review thread
whose anchored code has changed since it was posted (GitHub's Outdated state:
its position no longer maps to the head) shows a clear Outdated mark on its
card in the Discuss view.

## Earlier framing

[[BPR-0926]] and [[BPR-0929]] (RFC-BPR-0028's Discuss) required the index to
carry "resolved/outdated state"; the open card's header has said "Outdated"
(or "Resolved, outdated") since [[BPR-1290]]. The closed card, which is what
Discuss lists, showed the resolved check and nothing for outdated, so an
outdated thread could only be told apart by opening it. [[BPR-2471]] (Threads
you're in) was asked for because "my comments get outdated ... and those are
hard to find"; this card makes them visible in that list. No card framed the
mark itself; this one follows the owner's decision.

## Decisions

- **Source:** GitHub's own state, already read: the thread's `isOutdated`
  (`github_conversation_projection::Outdated`). No new fetch.
- **Core decides** (`core::decide_thread_outdated_mark`): a published review
  thread on a file that GitHub calls outdated wears the mark. A pull request
  comment or review summary never does; neither do my drafts, unsent replies
  or Local comments, which say where they stand in their own notice. A thread
  the shown comparison cannot place (another comparison, a whole-file thread,
  a missing side or line) is not outdated on GitHub and wears none. A resolved
  outdated thread keeps the mark beside its check, as GitHub shows both.
- **Look:** the word "Outdated" in a hairline outline (GitHub's own label
  vernacular), small, in the secondary ink, at the right of the author row,
  left of the new count and the resolved check so it stands in the meta
  column with the other states; it fades with a resolved card. The words, not
  a colour, carry it. Hover says "Outdated: this thread's line has changed
  since it was written" (the reply field's existing sentence, [[BPR-1745]]);
  a thread's edge chip names it ", outdated". The open card's header word is
  unchanged.
- The mark is the shared closed card's, so the Review drawer's and Overview's
  closed cards wear it too: one meaning of Outdated wherever the card is.

## Change

- Core: `thread_outdated_mark_facts`, `decide_thread_outdated_mark`
  (`src/core/include/bpr/core/thread_reply.hpp`).
- Qt: `thread_card::OutdatedMark`, `closed_note_meta::Outdated`; the closed
  card paints and hit-tests the mark (`conversation_cards_view.cpp`).
- `docs/ux/workbench-specification.md`.
- Fixture: the committed `threads-im-in-v1` (three outdated threads of the
  viewer's, two current, two resolved) holds the state; no new fixture.

## Acceptance

- AC1. The core decides the mark from GitHub's outdated state alone: a
  published review thread on a file; not a comment, summary, draft or a
  current thread.
- AC2. Discuss's closed cards: GitHub's outdated thread wears the mark, a
  resolved one keeps it left of the check, a current, other-comparison or
  whole-file thread wears none; the mark fits its word inside its card, says
  what it means on hover, and the open card still names the state.
- AC3. Through the composed application on threads-im-in-v1 with Threads
  you're in on: exactly the three outdated threads of the viewer's wear the
  mark and draw it.
- AC4. Format (clang-format 22) and clang-tidy are clean on the changed
  translation units; the documentation gate passes.
- AC5. Owner look (attended): the mark is clear in Discuss. Accepted.

## Verification

macOS arm64, dev preset (Debug), through CTest.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_thread_reply` (`outdated_mark`) | pass |
| AC2 | `qt_conversation_cards_view` (`test_an_outdated_thread_wears_the_outdated_mark`; offscreen render `--render-outdated-mark`) | pass |
| AC3 | `application_threads_im_in_public_path` | pass |
| AC4 | `_coding-standard/scripts/format_check.py` and `tidy.py --warnings-as-errors` on the 7 changed files; `scripts/verify_documentation.py --root .` | pass |
| AC5 | attended session `f8372719b2d317b7aa4b0c160c1d45fc`, candidate `outdated-mark-discuss` rev `outdated-mark-v001` (fingerprint `93ccff20`), on the frozen tests-on build of `15dd0301c` with threads-im-in-v1: owner accepted, no note, decision `4b22a681-a775-465e-8a90-500b1fdf3343`, handed back 2026-12-03T16:13:24Z | pass |

## Checkpoint

Done. The frozen root was removed and the review host stopped; the session
state stays at
`/Users/jaeger/.attended-review-state/outdated-mark-v001-2026-12-03/state`.
