---
schema: "implement-rfc.card.v1"
id: "BPR-2503"
title: "Seen is one press on the review bar, beside Compose review, and leaves the review page"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2503--BPR-2503--1a3067c61743.json","kind":"change","origin":"owner request, 2026-12-04","related":["BPR-2049","BPR-2217","BPR-2249","BPR-2466"],"acceptance":["BPR-2503:bar","BPR-2503:one-press","BPR-2503:not-offered","BPR-2503:page","BPR-2503:owner-look"]}
acceptance: [{"criterion":"BPR-2503:owner-look","outcome":"pass","revision":"623032688","evidence":{"kind":"freeform","detail":"Owner, 2026-12-04: \"no need for a freeze just land everything on main\". The look is waived; the change is accepted without one."}}]
---

# BPR-2503: Seen is one press on the review bar

## Report

The owner, 2026-12-04: "I would like to move seen out of the approve or a one
comment dialog and instead just put it on the bar next to the approve or
comment button when the option should appear. So it is a one-click operation
to Mark the PR as seen and close it instead of two clicks."

[[BPR-2217]] put Seen beside Approve on the review page (the Approve or
comment… lightbox); [[BPR-2249]] made a recorded Seen close the review as a
confirmed Approve does. Reaching it took two presses: Compose review, then
Seen.

## What Seen does (unchanged)

It records the open pull request's current head as seen in the review
queue (`application::queue_seen_intent`) and marks every comment then there
read ([[BPR-2476]]). Nothing is submitted to GitHub. Once the queue's store
has kept it, `core::decide_seen_finish` takes Approve's own finish choice
(Settings › Review › Finishing a review): ticked (the default) the review
closes and Home shows, unticked the pull request stays open. The status line
and a polite announcement say "Marked the new commits and comments on
OWNER/REPO#N seen; <what stands>. Nothing changed on GitHub." with
". Closed the review of OWNER/REPO#N." when it closes. A Seen the store did not
keep leaves everything open and says "The new commits were not marked seen.
The review stays open; try Seen again." There is no undo, as Approve has
none.

## Scope and acceptance

- **BPR-2503:bar.** The review bar shows a Seen button just after Compose
  review ("Approve or comment…"), words only, in the bar's own button style,
  exactly when the core offers Seen on the open pull request
  (`core::seen_offered`: a `seen` follow-up, or a re-request with unseen
  commits since my standing review; its words from
  `core::review_followup_words_for`), a Seen dispatch is wired, and no review
  of it is being submitted (none, or a draft still being written: the old
  page's rule). Like Compose review it steps aside in Author and on a local
  draft. Its tooltip and accessible description are the core's SeenTip; its
  accessible name is "Seen: mark the new commits seen", distinct from the
  progress track's file Seen step on the same bar. It is a Tab stop right
  after Compose review. No new shortcut.
- **BPR-2503:one-press.** One press does what the page's Seen did, through
  the same `see_new_commits_from_review` / `finish_seen` /
  `leave_review_page` path, with the review page open or not.
- **BPR-2503:not-offered.** A pull request the core does not offer Seen on
  (a dismissed approval, up to date, my own) shows no bar Seen.
- **BPR-2503:page.** The review page offers no Seen; its line about where my
  review stands and Approve's own name ("Approve again") are unchanged. The
  Pull Request menu's Mark New Commits Seen is unchanged.
- **BPR-2503:owner-look.** The owner judges the bar.

## Evidence

Composed course `test_home_oversized_public_path` (the public-path fixture,
#17 approved before commits were pushed):

- `application_review_seen_public_path` (`--seen`): the bar's Seen shows,
  sits on the bar just after Compose review on the same centre line, takes
  focus, says it submits nothing, has its own accessible name; the review
  page holds no Seen; at the window's minimum width Seen and Compose review
  stay whole on the bar; with the page closed, one press closes the review
  to Home and says both; the row moves to Following; no review submitted.
- `application_review_seen_stays_public_path` (`--seen-stays`): Approve
  unticked, one press stays on the pull request, says so, and the bar's
  Seen goes.
- `application_review_seen_fails_public_path` (`--seen-fails`): a refused
  store write keeps the pull request open and says so.
- `application_home_approve_again_public_path` (`--approve-again`): a
  dismissed approval shows no bar Seen and no page Seen.

Also: `qt_workbench_window_scale_{100,125,200}` (the review bar's exact
order now ends Compose review, Seen), `qt_workbench_focus_order_scale_*`
(every interactive element named and described),
`qt_workbench_title_row_scale_*`, `qt_compose_review_entry_scale_*`,
`qt_keyboard_shortcuts_scale_*`, `qt_center_ribbon_width_scale_*`,
`qt_drawer_surfaces_fit_scale_{100,125,200}`,
`application_home_oversized_public_path`: all pass on the dev preset.
clang-format 22 on the touched C++ files; `verify_documentation.py` fails
only on this card's placeholder id.

## Owner look (pending)

Freeze from the lane's clean HEAD (tests-on, Fixture agent only; the
`github-com` fixture's #17 is approved before new commits were pushed and
#4004's approval was dismissed):

    python3 scripts/freeze_attended_build.py freeze --name bprNNNN-bar-seen-v001 \
        --fixture github-com --open-file review.cpp --ready ATTENDED_HOME_SHOWN \
        --argument=--attended-home-look --argument=--attended-home-approvals \
        --title "BPR-2503: Seen on the review bar"

On Home, open #17: Seen shows on the review bar just right of "Approve or
comment…"; one press marks it seen and closes it to Home, where #17 has
moved to Following. The frozen fixture opens only #17, so the not-offered
case is the course's (`--approve-again`), not the look's. One Accept/Reject question for the bar Seen; its label ("Seen", the
same word as the file progress step on that bar) is part of it.

## Owner decision

Owner, 2026-12-04: "no need for a freeze just land everything on main". The attended look is waived and the card closes.
