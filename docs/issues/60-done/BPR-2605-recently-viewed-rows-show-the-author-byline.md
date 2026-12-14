---
schema: "implement-rfc.card.v1"
id: "BPR-2605"
title: "Recently viewed rows show the author byline"
status: "Done"
rfcs: []
depends_on: []
metadata: {"reservation":"docs/issues/_reservations/BPR-2605--BPR-2605--4ce8468a439e.json","requested_by":"owner","requested_on":"2026-12-10"}
acceptance: [{"criterion": "A Recently viewed row whose author is known shows Home's byline (the identity, then \"by\" and the login) drawn by the same row delegate as the other sections; a row with no recorded author shows none", "outcome": "pass", "revision": "43d24d84c", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: ctest --preset dev -R '^qt_composed_github_scale_(100|125|200)$' passes; the Recently viewed course asserts home_row_role::author on the row and that the delegate's line_texts read 'microsoft/terminal#42 by zadjii-msft', and that a row with no author has no ' by '. Renders home-before.png / home-after.png (BPR_HOME_RECENT_BYLINE_RENDER_DIR) show the Needs me row and both Recently viewed rows with the same byline."}}, {"criterion": "Opening a pull request records its author login on its recently viewed entry, a revisit keeps it, and a queue row for a listed pull request backfills it", "outcome": "pass", "revision": "43d24d84c", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: core_window_review_restoration and application_window_review_restoration pass; the core records a named author once, refuses an empty, overlong or unlisted one, keeps it across a revisit and across the initial load's merge. The composition calls accepted_author from the accepted read's snapshot author (window_navigation.cpp) and from queue rows in observe_recent_facts (profile_runtime.cpp)."}}, {"criterion": "The author survives a restart; a version 7 restoration file migrates to version 8 with every entry, reading, draft status and filter kept and no author, and a cancelled migration leaves the file as it was", "outcome": "pass", "revision": "43d24d84c", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: sqlite_window_review_restoration_storage passes, with test_recent_author_round_trip_and_migration cancelling at each migration step and an overlong stored author refused as corrupt; application_profile_window_review_restoration_public_path and application_offline_inventory (its version 4 fixture now drops the author column too) pass."}}, {"criterion": "Neighbouring rows and gates", "outcome": "pass", "revision": "43d24d84c", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: application_review_round_trip_composition_contract (production_app_manifest resealed to fbe5164b; full application and mutation branch unchanged) and architecture_boundaries pass; format.py clean on the 13 touched C++ files; verify_test_waits OK; tidy --warnings-as-errors clean on the touched translation units except one pre-existing finding at profile_runtime.cpp:418 (BPR-2562's babysat_pull_request copy), outside this change."}}, {"criterion": "The owner accepts the Recently viewed byline as drawn", "outcome": "pending", "revision": "43d24d84c", "evidence": {"kind": "observation", "detail": "Waiting on the owner's Accept or Reject of the before/after Home renders."}}]
---

# Recently viewed rows show the author byline

## Request

The owner, 2026-12-10: "Can we get the author name in the pr for the recently
viewed section, the same byline as the other sections".

Home's queue sections draw each row's second line as `owner/repo#N by login`
followed by why it is listed ([[BPR-1414]]). Recently viewed rows used the
same delegate but carried no author, so they read `owner/repo#N  Viewed.`

## Scope and acceptance

- The entry carries the author login; the Qt row sets `home_row_role::author`
  so the one delegate draws the byline, with the filter's author marks, as on
  every other row.
- The author is recorded when a read of the pull request is accepted (the
  snapshot's author) and taken from a queue row for a listed pull request, so
  older entries gain it without being reopened.
- It persists in the profile's `window-restoration.sqlite3` (schema version 8,
  `recent_reviews.author`). Older files migrate with an empty author; an
  author is bounded by `core::maximum_recent_review_author`.
- `frontend-design:frontend-design` was loaded before the Qt work. No new
  visual treatment: the byline is the existing one.

## Result (2026-12-10)

Implemented in 43d24d84c.

- **Core.** `core::window_recent_review` gains `Author` (bounded by
  `maximum_recent_review_author`, 256). `accepted_author` records a named
  login for a listed destination; a revisit and the initial load's merge keep
  it.
- **Composition.** An accepted read records the snapshot's author with the
  title and draft status. A queue row for a listed pull request supplies its
  author too (`observe_recent_facts`, formerly `observe_recent_drafts`), so an
  entry stored before this change gains its byline once the queue refreshes,
  without being reopened. A pull request no longer in the queue gains it the
  next time it is opened.
- **Storage.** `window-restoration.sqlite3` version 8 adds
  `recent_reviews.author TEXT NOT NULL`; versions 1 to 7 migrate in one
  transaction with `''`. A build older than this one refuses a version 8 file
  as `schema_mismatch`, as earlier bumps did.
- **Qt.** The row sets `home_row_role::author`; the delegate, the filter's
  author matching and its marks were already shared with the queue rows.

## Owner look

One question: **Accept or Reject the Recently viewed byline as drawn.** The
renders are offscreen grabs of the composed window from
`qt_composed_github_scale_100` with `BPR_HOME_RECENT_BYLINE_RENDER_DIR` set:
`home-before.png` (entries with no recorded author, as every row drew before
this change) and `home-after.png` (the same Home with authors recorded).


Closed on the tests: the row reuses the existing byline the owner asked for, so no separate look was held.
