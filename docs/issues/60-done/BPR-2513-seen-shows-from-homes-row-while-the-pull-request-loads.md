---
schema: "implement-rfc.card.v1"
id: "BPR-2513"
title: "The review bar's Seen shows from Home's row while the pull request loads; a press then waits for the review"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"change","origin":"owner report, 2026-12-05","related":["BPR-2216","BPR-2249","BPR-2476","BPR-2503"],"acceptance":["BPR-2513:early","BPR-2513:press-waits","BPR-2513:decided-in-core","BPR-2513:unchanged"],"reservation":"docs/issues/_reservations/BPR-2513--BPR-2513--39ee31c9c81d.json"}
acceptance: [{"criterion":"BPR-2513:early","outcome":"pass","revision":"e711bc5d9","evidence":{"kind":"command","detail":"ctest --test-dir build/dev -R \"application_review_seen|application_home_approve_again|core_review_submission\" on main's dev tree: 6/6 passed. application_review_seen_early_public_path (--seen-early): #17's read held 4 s; the bar's Seen is visible and enabled, in the core's words, while the status is still loading_pull_request."}},{"criterion":"BPR-2513:press-waits","outcome":"pass","revision":"e711bc5d9","evidence":{"kind":"command","detail":"application_review_seen_early_public_path: a press while loading waits (Seen disabled, status line and tip say so, no read asked, nothing recorded or closed); once read, Seen records, reads every comment, closes to Home with BPR-2249's sentence, #17 in Following; GitHub writes 0 -> 0 (discovery reads 5 -> 6: Home's BPR-1848 row read on return)."}},{"criterion":"BPR-2513:decided-in-core","outcome":"pass","revision":"e711bc5d9","evidence":{"kind":"command","detail":"core_review_submission passed (test_review_seen_bar covers decide_review_seen_bar without QApplication)."}},{"criterion":"BPR-2513:unchanged","outcome":"pass","revision":"e711bc5d9","evidence":{"kind":"command","detail":"application_review_seen_public_path, application_review_seen_stays_public_path, application_review_seen_fails_public_path, application_home_approve_again_public_path, application_home_oversized_public_path, application_home_open_responsive_public_path passed on main's dev tree."}}]
---

# BPR-2513: Seen shows from Home's row while the pull request loads

## Report

The owner, 2026-12-05: "Seen shows up very late in PR loading, seems to me
like we should know it early since we already have the approved tag on it
even in the home screen."

## Diagnosis

[[BPR-2503]] put Seen on the review bar. `workbench_window::present_review_seen`
found the queue row through `open_queue_ref()`, which is empty until
`HasGithubPullRequest` is set at the end of `present_github_pull_request`,
that is, once the whole review (files, threads, timeline) has been read and
adopted. The decision itself never needed the read: `core::seen_offered` and
`core::review_followup_words_for` take only the Home queue row
(`QueueLanding->item_for`), which already holds my verdict and the head
since it (the row's verdict chip). [[BPR-2216]] had already made the pull
request being opened from a Home row the window's own from the request on
(`reviewing_queue_ref()`, the row's reviewing mark), but left Follow, Save
and Seen on `open_queue_ref()` ("still wait for the review itself").

Seen cannot simply act before the read either: [[BPR-2476]] has a recorded
Seen read every comment it was pressed over, and that needs the accepted
snapshot (`read_conversations_seen`). Recording early would leave the
comments new and the row in Needs me.

## Change

- **Core** (`bpr/core/review_submission.hpp`): `decide_review_seen_bar`
  decides the bar's Seen from explicit facts (offered by the row, the
  reviewer's controls, no review being submitted, the review read, a press
  waiting): whether it shows, whether it can be pressed, what a press does
  (`record` once read, `hold` before), what a waiting press does (`record`
  once read, `drop` once Seen is no longer offered) and the tip said while a
  press waits.
- **Qt** (`workbench_window`): the bar's Seen reads the row of
  `reviewing_queue_ref()`, so it shows from the opening request on (a Home
  row's open; a typed name once GitHub has answered). A press before the
  review is read is held (`HeldReviewSeen`): Seen stays shown and disabled,
  its tip and the status line say it waits ("Seen: marking the new commits
  on OWNER/REPO#N seen once its comments are read."). When the review is
  adopted the held press is recorded on the next turn through the unchanged
  [[BPR-2249]] path (`see_new_commits_from_review`), so the comments are
  read and the finish choice applies. A held press is given up when the
  opening fails, is closed or gives way to another pull request, or Seen is
  no longer offered. The row's reviewing mark and the bar's Seen also follow
  a typed name's opening once GitHub answers.
- Unchanged: Seen's words, what it records, its finish, the review page (no
  Seen), the Pull Request menu's Mark New Commits Seen, Follow and Save
  Repository (still on the read review).

## Acceptance

- **BPR-2513:early.** Opening a pull request from a Home row the core offers
  Seen on shows the review bar's Seen while it is still loading, in the
  core's words.
- **BPR-2513:press-waits.** A press before the review is read records
  nothing and closes nothing until it is read, cannot be repeated, says it
  waits; once read, Seen records, reads every comment it was pressed over and
  finishes as [[BPR-2249]] does.
- **BPR-2513:decided-in-core.** The bar's Seen and a waiting press are
  decided by `core::decide_review_seen_bar`, tested without `QApplication`.
- **BPR-2513:unchanged.** The [[BPR-2503]] courses still pass.

## Evidence

- Core: `tests/core/review_submission_tests.cpp` with the new
  `test_review_seen_bar`, built from its core sources outside the build tree
  (the shared disk had no room for a build directory) and run: exit 0.
- Every changed C++ file (core, `workbench_window*`, the course) compiles
  `-fsyntax-only` under the project's `-Werror` warning set; clang-format 22
  applied.
- On main's dev tree at `e711bc5d9`: `core_review_submission`, the new
  `application_review_seen_early_public_path` (`--seen-early`: #17's read
  held; Seen shows while loading, a press waits and asks nothing, and after
  the read Seen closes the review to Home, #17 in Following, no comment
  counted new, no GitHub write) and the unchanged-behaviour courses
  `application_review_seen_public_path`, `_stays_`, `_fails_`,
  `application_home_approve_again_public_path`,
  `application_home_oversized_public_path`,
  `application_home_open_responsive_public_path`: all passed.
- The course first failed on main with "Seen asks GitHub for nothing": it
  compared personal discovery's read count across the whole held Seen, and
  coming back to Home after Seen closes the review reads #17's row again
  ([[BPR-1848]]), Home's read rather than Seen's (measured: reads 5 -> 6,
  GitHub writes 0 -> 0). `e711bc5d9` checks instead that a waiting press
  asks for no read and that Seen writes nothing to GitHub.

No owner look: the change is when an existing button appears, and the owner
waived [[BPR-2503]]'s look of the button itself.
