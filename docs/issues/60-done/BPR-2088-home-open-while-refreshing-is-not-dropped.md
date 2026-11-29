---
schema: "implement-rfc.card.v1"
id: "BPR-2088"
title: "An open from Home while the window refreshes its pull request is not dropped"
status: "Done"
rfcs: ["RFC-BPR-0105"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2088--BPR-2090--e27a6d8aee2e.json","origin":"agent-run live course of 2026-11-11 (RFC-BPR-0105 AC08 record, Observed, not changed); layout round of 2026-11-11"}
depends_on: []
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"63a1b20d07551e33b93d50ef79c193f2d7636028","evidence":{"kind":"command","detail":"An open of #18 from Home's bar while the window refreshes #17 after its tour's publication takes: the core says the refresh gives way, the host cancels it (logged cancel_cause=superseded) and #18 is shown ready","command":"ctest --preset dev -R 'application_review_tour_publication_home-open|core_github_policy|application_github_window_read_host'"}},{"criterion":"AC2","outcome":"pass","revision":"63a1b20d07551e33b93d50ef79c193f2d7636028","evidence":{"kind":"command","detail":"The composed course fails on main's product code e1bf4e6fa and with the host supersede withheld (window back on #17, Pull request ready., status bar and Home notice empty), and passes with the fix; docs/verification/RFC-BPR-0105.md","command":"ctest --preset dev -R application_review_tour_publication_home-open"}}]
---

# An open from Home while the window refreshes its pull request is not dropped

## Scope and acceptance

In the agent-run live course of 2026-11-11 on BPR-Test, the first open from
Home, made while the window still read "Refreshing the pull request." after
the tour's publication, was dropped without a word; the course opened again
and it took ([record](../../verification/RFC-BPR-0105.md)). RFC-BPR-0105 says
no submission waits or vanishes without a visible, bounded, logged
condition; an open is such a submission.

- AC1: An open asked from Home while the window refreshes the pull request it
  shows either takes (the refresh is superseded, as another open's would
  be) or is refused with words that say why and what to do, and the refusal
  is logged.
- AC2: A composed course reproduces the drop first (open from Home during a
  refresh that follows a tour publication), then passes.

Not scheduled in any milestone; found outside the layout round's surfaces.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix commit since it was filed (2026-11-10). Not reproduced in this audit.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Validity check and resolution (2026-11-29)

Still valid on main `e1bf4e6fa`: `core::start_pull_request` refused every
open while a read was pending, a refresh included
(`pull_request_load_in_progress`). The window had already cleared its review
for the open, the refusal reached only the session panel's diagnostic, and
the refresh then put the earlier pull request back.

The open now takes (no architecture rule forbids it, so no refusal wording
was needed). The core decides: `core::github_open_supersedes_read` says a
refresh of the shown pull request gives way to an open, and an opening in
flight does not; Open is offered during a refresh. The host performs:
`github_window_read_host::dispatch` stops the refresh as a cancelled read
logged `cancel_cause=superseded`, then reads the open as an ordinary opening.
Qt presents the cancelled refresh and the opening by its existing paths. No
user-visible words changed.

- AC1, AC2: `application_review_tour_publication_home-open` publishes a tour
  on #17 and, while the window reads "Refreshing the pull request.", opens
  `octo-org/review-repository#18` from Home's bar. On main's product code
  (and with the host's supersede withheld) it fails: the window is back on
  #17, "Pull request ready.", status bar and Home notice empty. With the fix
  #18 is shown and ready and the log names the superseded refresh.
- Focused checks and what was not run are in the
  [verification record](../../verification/RFC-BPR-0105.md#bpr-2088-an-open-from-home-during-a-refresh-takes-2026-11-29).
