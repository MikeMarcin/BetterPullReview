---
schema: "implement-rfc.card.v1"
id: "BPR-1713"
title: "A line chosen while a kept tab revalidates after a reread stays chosen"
status: "Done"
rfcs: ["RFC-BPR-0089"]
depends_on: ["BPR-1707"]
priority: "P3"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1713--BPR-1713--d7dfe4ce2b88.json","origin":"Observed while building BPR-1707's composed course (2026-10-21)","related_cards":["BPR-1707","BPR-1478","BPR-1527"],"triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"Its dependency BPR-1707 is Done."}}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"ea10b93a0924e59d51457e76770a8ad802675fc0","evidence":{"kind":"command","command":"ctest --preset dev -R '^application_commit_filter_public_path$' --repeat until-fail:3; ctest --preset dev -R '^(core_document_tabs|core_window_review_restoration)$'","detail":"Fixture, shipped composition, offscreen (commit-filter-comment-v1). After the second publication (C3 hidden) and the sixth (Whole PR), the course waits until the reread is accepted and the kept tab is revalidating with src/notes.txt's diff on screen. It selects right line 5 there. Once the revalidation lands, right line 5 is still selected and a draft is offered on it. Three repeated runs pass. Negative control: with the composition's adoption disabled, the course fails at 'the line selected while the kept tab revalidated is the line selected once it lands (BPR-1713 AC1)'. core_document_tabs covers the transition: a reading for the load in force is the tab's and the load's; one for the earlier load, or an invalid one, changes nothing. core_window_review_restoration covers the retarget: an adopted reading continues from the stage reached. macOS."}},{"criterion":"AC2","outcome":"pass","revision":"ea10b93a0924e59d51457e76770a8ad802675fc0","evidence":{"kind":"command","command":"ctest --preset dev -R '^(application_commit_filter_public_path|application_reopened_tabs|application_document_tabs_restoration_public_path|application_profile_window_review_restoration_public_path|application_refresh_current_file_public_path|application_refresh_pick_contract|application_label_authoring_contract|application_document_tab_host|application_window_review_restoration|core_document_tabs|core_window_review_restoration)$'","detail":"On the first publication's reread, nothing is selected during the revalidation, and the course checks that the line selected before the publication is the one selected once it lands. core_document_tabs: with nothing chosen, the next revalidation presents the tab's line. core_window_review_restoration: with nothing adopted, the remembered line is still the one restored. The window's kept-tab restoration courses all pass unchanged: reopened tabs (BPR-2324), document-tab and profile restoration, refresh of the current file, the refresh pick, and label authoring. macOS."}}]
---

# BPR-1713: A line chosen while a kept tab revalidates after a reread stays chosen

[[BPR-1707]] keeps the reviewer's chosen file across the reread that follows
a publication. One narrower gesture is still lost.

## Observed

A refresh that keeps the diff on screen revalidates the active tab: the
composition asks the tab host to load the same view again
(`represent_refreshed_tab`), and when the refreshed publication arrives it is
adopted under its new request without being presented again. A line the
reviewer selects in that window, typically a few hundred milliseconds, is
replaced once the revalidation lands by the tab's remembered reading
position. In BPR-1707's composed course (commit-filter-comment-v1, with C3
hidden), right line 5 was selected after the reread was accepted. The kept
publication then arrived, and the selection observer received right line 10,
the line selected before the publication, so no draft was offered on line 5.
The course now waits for the tab presentation to settle before it selects a
line.

The likely cause is that the reading position observed during the
revalidation is recorded against the previous load's request, so the tab host
keeps the older selection and presents it when the load completes.

## Acceptance

- **AC1.** A line selected while a kept tab revalidates after a reread is
  the line selected once the revalidation lands, under a filter and on Whole
  PR.
- **AC2.** A reading position restored from the window's kept tabs is still
  restored when the reviewer selected nothing meanwhile.

## Validity check, 2026-11-28

Still reproduced on main 910ed8636. With the composed course selecting right
line 5 while the kept tab revalidated after the second publication's reread
(C3 hidden) and the fix disabled, it failed at "the line selected while the
kept tab revalidated is the line selected once it lands".

## Cause

The card's guess was right. `TabHost->refresh()` starts a fresh load, and
`load_active` clears the core's presented load. The window still reported
the reviewer's reading against the earlier request (`TabPresented`), which
the core refused as `stale_view`. The tab driver had copied the remembered
line when the load began, and its `select_location` step put that line back.
The line also drew no draft: while the revalidation ran, the refreshed diff
was not yet the selected file's current one, and nothing offered the draft
once it was.

## Change

- **Core.** `observe_reading_position_for_load` adopts a reading for the load
  in force, on that load's own file and pair, into both the tab and the
  pending load. Any other request is `stale_view`. A new
  `window_reading_restoration::adopt_selection` retargets the restoration
  from the stage it has reached.
- **Composition.** A reading gesture made while the kept tab revalidates,
  with the kept diff on screen, is adopted for that load
  (`adopt_reading_during_revalidation`). When the load lands, the line
  takes its draft.
- **Courses.** `application_commit_filter_public_path` selects right line 5
  during the revalidation, under the filter and on Whole PR. It checks the
  line is still selected and offers a draft once the revalidation lands.
  On the first publication, where nothing is selected meanwhile, it checks
  that the remembered line is restored.

## Triage, 2026-10-26

[[BPR-1707]] is Done, so nothing blocks this
defect, and it moves to Ready. BPR-1707's composed course works around it
by waiting for the tab presentation to settle before selecting a line. The
fix needs a course that selects inside that window.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix commit since 2026-10-21.
This is a read-only tracker audit: it changes no status, folder or metadata.
