---
schema: "implement-rfc.card.v1"
id: "BPR-2680"
title: "A leftover pending review says how to fix it, and the app can discard or submit it"
status: "Done"
rfcs: ["RFC-BPR-0042"]
depends_on: ["BPR-2676"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2678--BPR-2681--9653d27cad5e.json","found_by":"owner, 2026-12-18, verdicts on BPR-2676's attended look","related_cards":["BPR-2676","BPR-2679"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_leftover_review$|^qt_tour_head_update_view$|^application_review_tour_publication_conflict$'", "detail": "All pass. The core's banner is titled \"Submit or discard your unsent review to publish this tour\", says the review holds 2 comments only the author can see, why one unsent review blocks a tour, what Submit and Discard each do, and that nothing of the tour was sent. The Qt banner shows those lines; the composed window's banner, buttons and question contain neither the review's number nor a node ID."}}, {"criterion": "AC2", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^staged_review_session$|^application_review_tour_publication_conflict$'", "detail": "Both pass. The session reports the pending review, with its comment count and first lines, from the first read of the first publish; the stand-in GitHub has received no write when the banner is shown."}}, {"criterion": "AC3", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_conflict$|^qt_tour_head_update_view$|^staged_review_session$'", "detail": "All pass. In the composed window Discard review and publish\u2026 opens the destructive question (\"Discard your unsent review and its 2 comments?\", the comments quoted, \"This cannot be undone.\"); Cancel sends nothing; confirmed, one DELETE of that review is sent and the tour is then published with no further press."}}, {"criterion": "AC4", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$|^staged_review_session$|^github_mutation_contract$'", "detail": "All pass. Submit review and publish sends one submit of that review as COMMENT with the review's own summary (empty when it has none) and the tour's update is then published with no further press."}}, {"criterion": "AC5", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_conflict$|^qt_tour_head_update_view$'", "detail": "Both pass. Open my review on GitHub is the banner's third button in the composed window, and pressed it asks the host to open the review's page, the route [[BPR-2676]] made."}}, {"criterion": "AC6", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^architecture_boundaries$|^architecture_boundary_contract$|^architecture_boundary_entry_contract$|^application_review_submission_application_host$|^application_review_round_trip_composition_contract$'", "detail": "All pass. The words and offers are core functions; the write is one granted, serialized host operation that consumes its grant; the editor only emits two actions. The production app manifest digest is resealed with its note."}}, {"criterion": "AC7", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^staged_review_session$|^application_review_submission_application_host$|^core_tour_leftover_review$|^application_review_tour_publication_conflict$'", "detail": "All pass. A review that gained a comment or a summary, or is another review, is reported changed and nothing is sent; a review already gone lets the publication go on; a refusal, an unreachable GitHub, a lost answer (settled by listing the reviews again, both ways) and a stop each say what stands; a refused discard shows the banner again with its sentence; a Stop that came too late for the review still holds the tour back."}}, {"criterion": "AC8", "outcome": "pass", "revision": "e02815987", "evidence": {"kind": "command", "command": "python3 tests/end_to_end/tour_leftover_live_course.py discard|submit --work SCRATCH --tool build/dev/tests/end_to_end/live_second_account_course", "detail": "Both pass on MikeMarcin/BPR-Test, run offscreen through the shipped composition as the owner's account. Discard, pull request 274: a pending review of 2 comments was left through gh; the application showed the banner and the question, deleted the review and published; GitHub then held one review, the tour's, COMMENTED, none pending and neither leftover comment. Submit, pull request 275: the pending review became a COMMENTED review with an empty summary and both comments standing, and the tour a second COMMENTED review; none pending. Both pull requests are closed and their branches deleted (as are 271, 272 and 273 from the earlier runs)."}}]
---

# BPR-2680: A leftover pending review says how to fix it, and the app can discard or submit it

## What is wrong

The owner's verdict on [[BPR-2676]]'s look (attended session
`3534bfdb0eb6789c06de779d9e9b2d38`, 2026-12-18), `pending-review-words`,
rejected: "It tells me a problem but not how to fix it."

Publishing a tour while a review of the author's own was pending on the pull
request ended in a banner titled "You have an unsent review on this pull
request", with Open my review on GitHub and Preview again. The author had to
leave the application, find the review on the website, submit or discard it
there, come back, preview and publish again.

## Cause

GitHub keeps one pending review per person on a pull request, and a tour's
new stops are a review. [[BPR-2676]] found the pending review in the staged
session's first read, before any write, and reported only its address. The
banner's title named the state, its only remedy was a link out, and the
application had no operation that submits or deletes a review it did not
write. The wire catalog already held both requests (`submit_comment`,
`discard_pending`) for the tour's own review.

## Change

**The core decides and words** (`bpr/core/tour_leftover_review.hpp`, new):

- `leftover_review` is what the review holds: how many comments (unknown
  when they could not be read), whether it has a summary, and the first
  lines of up to three comments.
- `decide_leftover_review` gives the banner. Its title is the remedy
  ("Submit or discard your unsent review to publish this tour"); then what
  the review holds and why it is in the way; what each choice does; that
  nothing of the tour was sent; and the offers. An empty review is offered
  Discard only: GitHub refuses to submit one. What the last attempt did
  leads the banner when it failed.
- `plan_leftover_discard_question` words the question Discard asks: how many
  comments are deleted, the first of them quoted, that nobody else has seen
  them, that the tour is published straight after, that it cannot be undone.
- `decide_leftover_outcome` says whether the publication goes on after an
  attempt and what the section reads; `leftover_review_working` words the
  waiting panel.

**The host performs.**

- `review_submission_port::settle_leftover_review` is the one new effect, and
  `review_submission_application_host::settle_leftover_review` runs it as a
  serialized operation of its own with one terminal
  (`staged_leftover_result`). It is admitted only for the plan whose Publish
  met the review, with a publication grant it consumes; the grant and Stop
  are asked again at the write itself.
- The GitHub session (`review_submission_session`) reports the pending
  review with what it holds, from the same first read as before, still
  before any write. `settle_leftover_review` reads the reviews again; if the
  review is gone the publication simply goes on; if it is not the review the
  author was shown (another comment, a summary, a different review) nothing
  is sent and the banner shows it as it is now. Otherwise it sends one
  request of the closed staged catalog: `submit_comment` with the review's
  own summary, or `discard_pending`. A refusal, an unreachable GitHub and a
  lost answer are told apart by listing the reviews again, so choosing again
  never submits or deletes twice. No journal row is written: the review's
  own state on GitHub is the record.
- The staged contract compiles an empty summary for `submit_comment` alone.
  GitHub takes `{"body":"","event":"COMMENT"}` for a pending review that
  holds a comment and leaves it without a summary (probed on
  MikeMarcin/BPR-Test pull request 271). A pending review's comments are
  read from the review's own list and held to their author and review but
  not to the expected head: they were written at whatever head the author
  saw.
- `review_tour_publication_workflow` keeps the review, the last failed
  attempt and the choice under way. On the terminal it asks the core and,
  when the previewed plan is still the tour's, sends that same plan with a
  new grant: no second preview, no second Publish.

**Qt presents.**

- The banner shows the core's lines and one button for each offer: **Submit
  review and publish**, **Discard review and publish…**, **Open my review on
  GitHub**. The remedies of every publication banner now wrap in a narrow
  tab instead of being cut short.
- Discard opens the application's destructive question
  (`tourDiscardPendingConfirmation`): the count in the title, the quoted
  comments, the consequence, Cancel under the keyboard, and a red **Discard
  review and publish**. A banner that changes under an open question closes
  it, so a confirmation is always about the review on screen.
- While the host works the section is the waiting panel ("Discarding your
  unsent review…", "The tour is published straight after.") with Stop.
- A publication banner that arrives is scrolled into view: Publish stands at
  the section's foot and the banner at its head.
- No node ID or review number is shown anywhere.

**Tests-on only.** The fixture GitHub (`review_submission_fixture`) serves a
pending review of the account's own with two comments, lists its comments,
and takes its submit and its deletion. `main.cpp` gains
`--attended-tour-leftover-look` on the `tour-moved-v1` fixture: a tour is
written and accepted, Publish meets the review, and the tab is left on the
banner (`ATTENDED_TOUR_LEFTOVER_SHOWN`); with `BPR_ATTENDED_TOUR_LEFTOVER`
set to `discard` or `submit` a check takes that way through the banner's own
buttons. `tests/end_to_end/tour_leftover_live_course.py` is the hand-run
course on GitHub itself.

## Acceptance

- **AC1.** The banner says what to do in plain words: its title is the
  remedy, and it says what the review holds, why it is in the way, what each
  choice does and that nothing of the tour was sent. No node ID or review
  number is shown.
- **AC2.** The pending review is found before any write of the tour.
- **AC3.** Discard asks first and says what is lost; Cancel deletes nothing;
  confirmed, exactly that review is deleted and the same publication goes on
  with no further press.
- **AC4.** Submit sends the review as a comment review with its own summary
  and nothing else, and the same publication goes on with no further press.
- **AC5.** Open my review on GitHub is kept.
- **AC6.** The core decides the offers and every word; the application host
  performs the GitHub writes under a grant; Qt performs no effect.
- **AC7.** Nothing more, and nothing other, than the author was shown is
  submitted or deleted; a refusal, a lost answer, a stop and a review that
  changed or went each say what stands; repeating a choice sends nothing
  twice.
- **AC8.** Both ways work on GitHub itself.

## Done

- Commits `25889598c` (the change) and `e02815987` (Stop holds the tour
  back), on the lane `worktree-agent-a51169fb1460236eb`.
- `ctest --preset dev`, 31 rows at `e02815987`, all pass:
  `core_tour_leftover_review`, `staged_review_session`,
  `staged_review_restart`, `github_mutation_contract`,
  `live_review_submission_provider`,
  `live_review_submission_restart_recovery`,
  `application_review_submission_application_host`,
  `qt_tour_head_update_view`, `qt_review_tour_publication_working`, the
  sixteen `application_review_tour_publication_*` courses,
  `application_review_round_trip_composition_contract`,
  `test_waits_contract`, `architecture_boundaries`,
  `architecture_boundary_contract` and
  `architecture_boundary_entry_contract`.
- `main` moved while the card was closed. With `main` at `c7e424201`
  ([[BPR-2684]] and [[BPR-2688]]) merged into the lane (`738247898`), the
  production app manifest pin, which [[BPR-2684]] had resealed too, carries
  both notes and a recomputed digest, and the same 31 rows pass again, as
  do both ways of the tests-on look run offscreen on that build.
- `coding-format-check` passes (clang-format 22.1.8) and clang-tidy reports
  nothing on the eleven changed product translation units.
- The documentation gate passes.
- Live on MikeMarcin/BPR-Test with the final build: discard on pull request
  274, submit on 275 (and on 272 and 273 before the last two edits). The
  probe that showed GitHub takes an empty summary was pull request 271.
  All five are closed and their branches deleted; no review is left pending.
- The design work loaded the `frontend-design:frontend-design` skill first.
  Its bearing here is the words: the title is the action, each button says
  what happens and keeps that name into the question and the waiting panel,
  and the failure sentences say what stands.

## Decisions an owner may want to revisit

- **Submit is a comment review, never an approval.** The banner says so. An
  author who meant to approve or request changes uses Open my review on
  GitHub.
- **An empty pending review is offered Discard only**, because GitHub
  refuses to submit a review with no comment and no summary.
- **The comment count is left out when it cannot be trusted**: the comments
  could not be read, or the review holds a full page of 100 or more. The
  words then say "its comments" and the question quotes none.
- **No journal row for this write.** The publication journal records the
  tour's own review. What happened to the leftover review is read from
  GitHub each time, which is also how a lost answer is settled.
- **Stop while the review is dealt with holds the tour back** even when the
  review was already submitted or deleted; the status line says which.
- **Every publication banner's buttons now wrap**, and a banner that arrives
  is scrolled into view. Both reach the other banners of the section too.

## Not verified

- Windows and Linux: nothing here was built or run off macOS.
- The whole `ctest --preset dev` suite and the whole-tree build: the machine
  was shared with other builds, so the lane built and ran the focused
  targets above. Tests whose executables were not rebuilt (the tour CLI
  courses, the drafted-tour publication courses, the composition public
  paths) were not run after the merges of `main`.
- `application_composition_contract`'s nested Release build was started and
  stopped unfinished; `application_review_round_trip_composition_contract`,
  which holds the resealed digest, passes.
- Stop pressed while the review is dealt with is covered by the core's
  decision and the host's `stopped` terminal, not by a composed-window
  course: the stand-in GitHub answers too fast to press Stop in between.
- A pending review with 100 or more comments was checked against the
  stand-in GitHub only.
- In the tests-on look, after the tour is published the fixture's reread
  leaves a "No file" tab behind the tour: the fixture, not the product (the
  live runs show the published tour).
- The owner's look: prepared below, not served, no verdict.

## Attended look

Prepared and not served. Three questions, each Accept or Reject:

| Candidate | Kind | Question |
|---|---|---|
| `BPR-2680-banner-says-how` | build | Does the unsent review banner now say how to fix it? |
| `BPR-2680-discard-continues` | build | Does Discard ask first, then publish the tour? |
| `BPR-2680-submit-continues` | build | Does Submit send your review, then publish the tour? |

- Attended session `14c892b06d1635b4d3c645b3bff95122`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2680-pending-review-v001`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  in legacy mode with the default registry.
- Lifecycle: checked (no violation, no waiver), initialized, prepared and all
  three candidates marked ready on 2026-12-18. Not served, and no verdict has
  been asked for or given.
- Frozen root `/Users/jaeger/bpr-2680-pending-review-v001.amg8aodv`, frozen
  from `7a3bc37b8cff` (this card's closing commit, the lane's HEAD at the
  freeze, before `main` at `c7e424201` was merged; that merge changes
  nothing of this card's) by `scripts/freeze_attended_build.py freeze`; it
  opens with
  `python3 /Users/jaeger/bpr-2680-pending-review-v001.amg8aodv/launch.py`. A
  tests-on build on the `tour-moved-v1` fixture with the Fixture agent: on
  opening it writes and accepts a tour of three stops, presses Publish
  against a stand-in GitHub that holds a pending review of two comments, and
  leaves the tour's tab on the banner. Every launch starts on fresh data, so
  the second way is taken after closing and opening it again.
- Evidence for the questions: the launcher's own `--check` reached
  `ATTENDED_TOUR_LEFTOVER_SHOWN` offscreen and started no real agent; the
  frozen executable, run offscreen with `BPR_ATTENDED_TOUR_LEFTOVER` set,
  discarded the review through the banner and the question and published
  (`ATTENDED_TOUR_LEFTOVER_DISCARDED_PUBLISHED`), and on fresh data submitted
  it and published (`ATTENDED_TOUR_LEFTOVER_SUBMITTED_PUBLISHED`). The stills
  in the questions are those runs' windows.
- In this fixture, after the tour is published the stand-in GitHub's refresh
  moves the tab down to the stops and adds a "No file" tab. The questions'
  notes say so.
- Remove the root with `scripts/freeze_attended_build.py remove` once the
  verdicts are in.

## Owner verdict

Attended session `14c892b06d1635b4d3c645b3bff95122` (state `~/.mask/attended-review/owner-review-20261218-bpr2680-pending-review-v001`), handed back 2026-12-18. All three candidates accepted: `banner-says-how`, `discard-continues`, `submit-continues`. Host stopped; frozen root removed.
