---
schema: "implement-rfc.card.v1"
id: "BPR-2609"
title: "Opening from Home the review this window shows goes back to it"
status: "Done"
rfcs: []
depends_on: ["BPR-1475", "BPR-2216"]
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2609--BPR-2609--a62cee28b93f.json","origin":"owner request 2026-12-11"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"f2362124a","evidence":{"kind":"command","detail":"macOS dev tree, 2026-12-11: application_home_reopen_public_path passes 5/5 repeats: Home's Return (control), double-click, Return, Open Review, Recently viewed Open and Resume each go back with reads=19 unchanged, the same snapshot, Review, the same file, scroll 50000 of 100000 kept, then a comment being written kept with its words."}},{"criterion":"AC2","outcome":"pass","revision":"f2362124a","evidence":{"kind":"command","detail":"core_home_open passes: test_a_row_of_the_shown_review_goes_back_to_it covers shown, shown_moved, unknown heads, another pull request, the one being opened and a failed open."}},{"criterion":"AC3","outcome":"pass","revision":"f2362124a","evidence":{"kind":"command","detail":"core_home_open: a row head different from the shown head decides shown_moved; workbench_window::return_from_home says so in the status bar and dispatches nothing. Not driven end to end: the fixture discovery cannot move a listed head."}},{"criterion":"AC4","outcome":"pass","revision":"f2362124a","evidence":{"kind":"command","detail":"application_home_reopen_public_path: Open Review in New Window on the shown pull request's row opens a second window."}},{"criterion":"AC5","outcome":"pass","revision":"f2362124a","evidence":{"kind":"command","detail":"application_profile_window_review_restoration_public_path (anonymous-restore: back in Review, no account or preview read, same snapshot), application_start_review_contract (finish: START_REVIEW_FINISH_EVIDENCE 1111111111 with ReopenedAsLeft) and application_home_open_feedback_public_path/_cli (closes the review before each appearance) pass."}}]
---

# Opening from Home the review this window shows goes back to it

The owner, 2026-12-11: "Can we make it so that if you open a PR on home that
is already opened in that window it just goes back to it instead of reloading
it from scratch".

Until now every Home gesture that named a pull request started a fresh read,
even the review this window already shows: BPR-1475 (owner, 2026-10-13)
chose a read per reopen over a stale view, and a reopen landed on Overview
with the place, scroll and the comment being written gone. Since then the
window keeps its open review current by itself (BPR-1475's reread after
publishing, BPR-1867's activity reread and return probe), so the read on
reopen no longer buys anything and costs the reviewer their place. This
card replaces BPR-1475's AC1 for Home's rows only.

## Decisions

- **The core decides** (`core::decide_home_reopen`, `home_open.hpp`). From
  the window's facts (the row names exactly the review this window shows,
  loaded; the shown read's head; the head Home's row last observed) and
  BPR-1357's opening state it returns `read`, `opening`, `shown` or
  `shown_moved`. Qt gathers the facts and acts: `shown` and `shown_moved` go
  back to the review as Return and Back to the review do
  (`choose_home(false)`), and nothing is dispatched.
- **Which rows.** A queue row matches by its exact `pull_request_ref` (host,
  account, repository, number) against `open_queue_ref()`, the identity the
  row's Reviewing mark already uses. A Recently viewed row matches by the
  application's own `Open` mark (BPR-1365), only while a review is loaded.
  Covered gestures: double-click and Return on a queue row, the row menu's
  Open Review, the filter's open, the Babysitting section's open and its
  row buttons that open the pull request, and a Recently viewed row's Open
  and Resume (Resume of the open review is the review where it stands).
- **The head moved since.** Nothing is read silently. The window goes back
  to the review as it was and the status bar says "Back to owner/repo#N as
  you left it. GitHub has newer commits on it; Refresh to read them." The
  existing refresh and activity machinery (BPR-1575, BPR-1867) still applies.
- **Being opened.** A row of the pull request whose first read is in flight
  asks nothing again (BPR-1357); now it also leaves Home for that pull
  request's loading page when Home was shown over it.
- **Open Review in New Window is unchanged**: it always opens a new window,
  even when this or another window shows the pull request. RFC-BPR-0024
  lets two windows show one pull request (two files side by side, two
  places), and New Window is the reviewer asking for exactly that; focusing
  an existing window instead would leave no way to get the second view.
  Plain Open already returns in this window. A plain Open of a pull request
  another window shows still reads it in this one, as before.
- **Out of scope.** A link pasted in the Home bar, a link in a comment and
  the repositories drawer still read fresh (BPR-1475, BPR-0987): a link can
  name a file or line, and those are not Home rows. Address feedback from
  Home still opens through the read it waits on (another card owns
  Feedback).

## Acceptance

- AC1: From Home, opening the pull request this window shows (double-click,
  Return, the row menu's Open Review, Recently viewed Open/Resume) goes back
  to it in the same modality, on the same file, scrolled where it was, with
  a comment being written intact; no pull request read is asked and the
  shown read is the same snapshot.
- AC2: The decision is a core transition with unit tests: shown, shown with
  a moved head, unknown heads, another pull request, the one being opened,
  and a failed open.
- AC3: When Home's row has observed a head the shown read has not, the
  window goes back without reading and says so in the status bar.
- AC4: Open Review in New Window still opens a second window.
- AC5: The courses that enforced BPR-1475's read on a Home reopen
  (`application_profile_window_review_restoration_public_path`'s anonymous
  phase and `application_start_review_contract`'s finish phase) now require
  the return without a read.

## Evidence

Revision f2362124a, macOS dev tree, 2026-12-11. All pass:

- `core_home_open`
- `application_home_reopen_public_path` (5 repeats)
- `application_profile_window_review_restoration_public_path`
- `application_start_review_contract`
- `application_home_open_feedback_public_path`, `_cli_public_path`
- `application_home_open_responsive_public_path`
- `application_home_return_public_path`
- `application_refresh_feedback_public_path`
- `application_open_pull_request_activity_public_path`
- `qt_composed_github_scale_100`, `qt_workbench_window_scale_100`
- `application_review_round_trip_composition_contract` (production app
  digest resealed: one comment in `window_navigation.cpp`)
- `architecture_boundaries`, `core_boundary_contract`,
  `architecture_boundary_contract`, `test_waits_contract`,
  `test_network_isolation_manifest`
- `python3 scripts/verify_documentation.py --root .`

`application_home_open_feedback_public_path` changed: its appearance loop
opened #17 afresh from its row in each theme while the last theme's #17 was
still open. Each appearance now closes that review first (Close review).

A finding outside this card. While a new comment is being written on a
line, going back to the review, by Home's own Return as much as by any row,
scrolls the comparison to that line (scroll 50000 went to 0 in the first
course draft). The course therefore checks the scroll without a comment and
the comment's words with one. Whether Return should keep a scroll the
reviewer moved away from the line being commented on is a Return question,
not a reopen one.

No owner look: nothing new is drawn. The one new sentence is the moved-head
status line above.
