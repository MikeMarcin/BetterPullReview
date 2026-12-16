---
schema: "implement-rfc.card.v1"
id: "BPR-2654"
title: "A stop's place pressed beside Review's follower while the tour's tab closes is dropped"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2654--BPR-2654--97242d496989.json","found_by":"BPR-2653 worker, 2026-12-16: application_review_tour_cold_import_public_path fails at \"reopened tour's exact source and receipt observation settle\" on the BPR-2653 lane and on main 69f059a3a's sources alike.","regressed_by":"ca7ed73c6 (BPR-2644, merged 75ad793f1)","related_cards":["BPR-2644","BPR-2653","BPR-2582","BPR-2639"],"related_rfcs":["RFC-BPR-0133"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "5dc62cd72", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_cold_import_public_path$' --output-on-failure", "detail": "Fails on main 9a3d16435 at \"reopened tour's exact source and receipt observation settle\" with no comparison open (Review, route editor, stop selected, ledger settled). Passes with the fix, unchanged course."}}, {"criterion": "AC2", "outcome": "pass", "revision": "5dc62cd72", "evidence": {"kind": "command", "command": "ctest --preset dev -j1 -R '^(application_review_tour_(composition_public_path|composition_scale_125|composition_scale_200|cold_import_public_path|link_public_path|others_draft_public_path|page_home_public_path|publication_.*|writing)|application_drafted_tour_publication_.*|application_local_tour_publish_desktop_public_path|application_local_draft_tour_desktop_public_path|application_tour_chat_queue_.*|application_review_round_trip_composition_contract|core_tour_authoring|core_author_tab|qt_workbench_tour_way_out)$'", "detail": "34 of 34 pass offscreen: every tour composition, link, page-home, others'-draft, writing and publication course (native, compat, stop, conflict, unsupported, maintenance, reconciliation, held-read, manual, repairs, mixed, file, push, home-open, revoked), drafted publication on github.com and GHES, the local draft tour and publish courses, the three tour chat queue courses, core_tour_authoring, core_author_tab, qt_workbench_tour_way_out and the resealed round-trip composition contract."}}, {"criterion": "AC3", "outcome": "pass", "revision": "5dc62cd72", "evidence": {"kind": "command", "command": "python3 _coding-standard/scripts/format.py --dry-run src/app/src/github_application/window_tours.cpp && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths src/app/src/github_application/window_tours.cpp && PYTHONPATH=.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "clang-format 22.1.8 leaves the file unchanged, clang-tidy passes, and the documentation gate passes."}}]
---

# BPR-2654: A stop's place pressed beside Review's follower while the tour's tab closes is dropped

## What was wrong

`application_review_tour_cold_import_public_path` failed at "reopened
tour's exact source and receipt observation settle". The BPR-2653 worker
found it and showed it failed the same way on main 69f059a3a's sources.

The course reopens the author's pull request, which comes back in Author
with the tour's tab in front. It chooses Review, where following a tour
happens, and presses the first stop's place in the follower while the
reopened pull request is still settling. No file opened.

Traced through `navigate_tour_source`: the press saw the tour's tab "in
front" and a settling refresh, so it held the place in
`DeferredTourSource` for the tour's tab ([[BPR-2582]]'s deferral). When
the refresh settled, `resume_deferred_tour_source` found the tour's tab no
longer in front and dropped the place.

## Root cause

[[BPR-2644]] (ca7ed73c6, merged 75ad793f1) made the tour's tab Author's
alone. Leaving Author, `settle_author_tab` posts the strip's close to the
decision lane, and the window stops showing the tour's document at once
(`core::author_tab_stands` in `apply_report_surface`). But the app's
`tour_tab_in_front` still read the strip's active tab, which names the
tour's tab until the close is applied. In that one turn the app and the
window disagreed about where the press came from. Before BPR-2644 the tab
stayed in Review, so the held place was resumed. Since BPR-2644 the tab
closes in between, so the place was dropped.

The regressing commit comes from the trace and the code, not from a
bisect: only BPR-2644 makes the strip close the tour's tab when Author is
left, and the place is lost exactly at that close.

The course was right. It asserts the owner-accepted behaviour: the tour's
tab shows only in Author, a tour is followed in Review, and Review keeps
its Tour drawer tab. Any path that leaves Author and goes to a stop in the
same turn hits this, not only the course. For example, a published tour's
link or Start tour asked for from the tour's tab in Author goes to Review
and then to its stop at once ([[BPR-2653]]).

## Fix

`github_application::implementation::tour_tab_in_front`
(`src/app/src/github_application/window_tours.cpp`) asks
`core::author_tab_stands` with the window's mode, author case and whether
tour writing is offered, as the window does. A tour tab that the strip
still names while it closes is not in front, so a press beside Review's
follower opens its file as the follower always has. The deferral for a
place pressed in the tour's own tab during a settling refresh is
unchanged. The round-trip composition digest is resealed with a note.

No course changed. Of the courses that choose Review before a stop's
place, the composition ones are in `review_tour_composition_public_path`
(all run). `live_second_account_course` goes to live GitHub and was not run
for this card.
