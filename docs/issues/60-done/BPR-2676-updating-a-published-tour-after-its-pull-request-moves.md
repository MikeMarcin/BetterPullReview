---
schema: "implement-rfc.card.v1"
id: "BPR-2676"
title: "Updating a published tour after its pull request moves"
status: "Done"
rfcs: ["RFC-BPR-0042", "RFC-BPR-0099", "RFC-BPR-0106", "RFC-BPR-0133"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2676--BPR-2676--242cccf7e521.json","found_by":"owner, 2026-12-18: \"Updating an already published tour after updating a PR is so freaking janky that I want to give up.\"","related_cards":["BPR-1538","BPR-2014","BPR-1992","BPR-2451"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$'", "detail": "Passes. After the fixture's push, with the tour's tab in front and no file opened, all four stops are compared: none is left not compared yet."}}, {"criterion": "AC2", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_tour_head_update$|^core_tour_publication_head$'", "detail": "Both pass: each stop's standing, places and choices for a draft and for a published tour after a push; Update tour to the new head and Keep as one restore each; the blocking sentence for every cause; the head of a published tour."}}, {"criterion": "AC3", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$'", "detail": "Passes at 1100 and 2560 pixels: the notice, only stops 2 and 3 listed with their places and choices, each group's controls at most 12 pixels apart and starting at the stop's words; a tour not yet published offers Update tour to the new head as one undoable edit; a push that arrives while the tour is scrolled to its end brings the notice into view once, which fails with the reveal taken out."}}, {"criterion": "AC4", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_tour_head_update_view$|^qt_tour_stop_card_cleanup$|^application_composed_drawer_fit_scale_100$'", "detail": "All pass: the trash shows at rest on the open stop and on every card, a press removes exactly its own stop at once with no question, and Undo restores it."}}, {"criterion": "AC5", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$'", "detail": "Passes: Keep on stop 2, Pick new lines and Use these lines on stop 3, then Publish update: one further review created and submitted once, two new comments, the earlier comment says Continued at, the head reads Published. With the read of earlier comments reverted to the expected head the same course stops at 'Publishing stopped at step 1 of 5 ... got an answer that could not be checked'."}}, {"criterion": "AC6", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$' ; ctest --preset dev -R '^application_review_tour_publication_conflict$'", "detail": "Both pass: every stop removed and two written anew; with a review pending the banner reads 'You have an unsent review on this pull request', offers Open my review on GitHub and nothing is written; with it gone the new tour publishes as one review submitted once and no earlier comment is emptied."}}, {"criterion": "AC7", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R 'github_mutation_contract'", "detail": "Passes: an outdated comment and a comment a push moved are read where they were written for a review published before; the same comments are refused for the review being written; another pull request's comment is refused either way."}}, {"criterion": "AC8", "outcome": "pass", "revision": "ecacc7271", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_review_tour_publication_moved$' ; ctest --preset dev -R '^application_review_tour_publication_(reconciliation|held-read|manual)$'", "detail": "All pass: the choices read 'Tour by octo-reviewer, N stops' with no node ID or middle dot in their text, and the courses select a tour by the identity carried as the item's data."}}]
---

# BPR-2676: Updating a published tour after its pull request moves

## What is wrong

The owner, 2026-12-18:

> Updating an already published tour after updating a PR is so freaking janky
> that I want to give up. I don't even think I can do it through the app right
> now. I asked the agent to do it and I applied all of its suggestions and I
> am still stuck on "complete every stop with an exact available source
> before publishing". And this ux here is a mess: "update on GitHub..."
> doesn't even look like a button. This whole block of source to preview and
> do whatever with it's just confusing and I don't know what to do.

> Even trying to delete a stop on the tour is frustrating. The trash can
> button is on the other side of the universe from the keep/remove options
> when the window is big.

> I also don't think the trash can should be locked behind the edit anymore
> now that we're in a report and out of a drawer.

Having given up, the owner removed every stop and drafted the tour again. It
previewed, and publishing stopped: "Publishing stopped at step 1 of 10. Step
1, Stops 1 to 7, added in a pending review, got an answer that could not be
checked. Nothing is on GitHub yet. 10 steps are not sent." The tour to load
was named by GitHub's node ID of its review.

> it seems like it posted it as a single review but then was trying to update
> non-atomic.

## Cause

Seven defects, each on the one road from a push to a published update.

1. **Accepted code was compared with a new head only while a file was on
   screen.** `check_tour_material` (`src/app/src/github_application/
   window_tours.cpp`) needs the window's epoch context and ran when a selected
   file's comparison was published. In the tour's own tab no file is
   selected, so every stop stayed "not compared yet"
   (`decide_tour_stop_acceptance`, `tour_acceptance_reason::unchecked`) and
   `assess_tour_update` called the tour incomplete.
2. **One sentence for every cause, naming no stop.** `tour_publication_plan.
   cpp` answered every incomplete tour with "Complete every stop with an exact
   available source before publishing." An agent's suggestions cannot remove
   it: no agent can accept a stop (RFC-BPR-0106).
3. **A published tour's head ignored its stops.** `decide_tour_head` read
   "Published" with only On GitHub while stops needed the author, and offered
   "Update on GitHub…" otherwise, drawn as a quiet link.
4. **Nothing put a published stop on its code's new lines.**
   `prepare_tour_source_repair` refuses a published tour. The author had to
   find Edit, the code, the lines and Use selected lines for each stop.
5. **The update's verification read earlier comments where the push left
   them.** `verify_tour_update` (`src/adapters/github/src/
   staged_review_session.cpp`) reads the comments of the review published
   before and holds each to the published stop's source. After a push GitHub
   moves such a comment to the new head with a shifted line, or leaves it
   outdated with `line` null at the commit it was written on (BPR-1538).
   `staged_comment_entity` requires the expected head and a line, so the whole
   collection was refused as `malformed_response` with no HTTP status: "got
   an answer that could not be checked", before any write. Resume and Check
   status run the same read, so neither could recover. This is what stopped
   the owner's redrafted tour: step 1 of an update is the new stops' pending
   review, and it is refused by the read before it.
6. **A review already pending** under the same account answered with a bare
   conflict and the sentence for a changed head.
7. **The stop published again read "not accepted yet" the moment its update
   succeeded**: `published_tour` appends "Replaces [original discussion]" to
   its text, which the acceptance then no longer matched.

The node ID in the owner's header was the published tour's own review in the
list of tours to load (`review_tour_import.cpp`), not a pending review.

A first publication and an update already send their new stops the same way,
as one pending review submitted once. An update's further steps are the
earlier comments' notes and the tour's own comment, which GitHub offers no
transaction for; they are journalled, resumable and repeat nothing. The owner
saw ten steps because the update never got past the read before step 1.

## Change

- **Core** (`bpr/core/tour_head_update.hpp`): `plan_tour_head_update` (each
  stop current, follows, changed, gone or not compared, with its places and
  choices), `prepare_tour_follow_head`, `prepare_tour_keep_here`,
  `decide_tour_publish_blockers` (which stops block, in a sentence, and the
  first to go to) and every word the tab shows for them. `decide_tour_head`
  carries that sentence for a published tour and withholds its update.
- **Host**: the comparison with a new head runs when the window's epoch
  presentation is published. The preview's status is the core's sentence. A
  pending review is reported with its address and opened on request.
  `published_tour` keeps a stop accepted across its own note. The agent's
  context says where each stop stands after a push.
- **GitHub adapter**: comments of a review published before are read where
  they were written (`original_commit_id`, `original_line`,
  `original_start_line`).
- **Qt**: the notice over the stops with its rows and choices, scrolled to
  once when a push brings it; each stop's
  actions as one group at the start of its foot (Accept or Keep / Pick new
  lines, then the trash) with the stop's standing in words; the trash on every
  stop at rest, removing at once with Undo; Publish update… as a push button,
  the default one, disabled with the blocking sentence; Go to stop N beside
  Publish update; Resume, Check status and Stop only when usable; "Open my
  review on GitHub" on the pending-review banner. Pick new lines uses
  RFC-BPR-0133's written stop: the stop's file comes in front and the code's
  menu offers "Use these lines for stop N".
- A tour to load is named "Tour by octo, 4 stops"; GitHub's identity of it
  rides as data beside the label, never as text.
- A local draft's tour (RFC-BPR-0108) is left as it was: it follows its
  candidates, not a pull request's head, and says its own reasons.
- Tests-on only: the `tour-moved-v1` fixture name and
  `--attended-tour-moved-look`, which writes, accepts and publishes a tour to
  the fixture and leaves the tour's tab in front once the push is read. With
  `BPR_ATTENDED_TOUR_UPDATE` set, a check then makes the update itself
  through the tab's buttons (Keep on stop 2, Drop stop 3, Publish update…,
  Publish update) and prints `ATTENDED_TOUR_UPDATE_PUBLISHED` when the tour
  reads Published again.

Kept as decided before, and now stated in RFC-BPR-0042: an update deletes,
minimises and resolves nothing. A stop published again keeps its earlier
comment, which gains "Continued at replacement stop"; a removed stop keeps
its comment and loses its route links; the tour's own comment is edited last.

Not in this card (the coordinator is asked for two IDs):

1. Discarding or submitting a leftover pending review from the application.
   Here the banner says it is there and opens it on GitHub; the review may
   hold comments the author has not sent, so removing it is its own decision
   and its own write.
2. A rendered excerpt of the code at a stop's new place inside the notice's
   row. Here the row says the old and new place in words, and the stop's own
   card shows its lines.

The trash is drawn as the other icons are. Red said "a click will not ask"
while Shift was held; no click asks now, so the red and the Shift tracking
are gone rather than made permanent. The stop-actions look asks.

## Acceptance

- **AC1** After a push, with no file opened, every stop of a tour is compared
  with the new head.
- **AC2** The core says where each stop stands, what may be done with it, and
  which stops keep the tour from being published, in words that name them.
- **AC3** The tour's tab shows the notice, only the stops that need the
  author, and each stop's actions as one group at 1100 and at 2560 pixels.
- **AC4** The trash is on every stop at rest, removes at once and is undone.
- **AC5** A published tour is updated after a push that shifted one stop's
  comment and outdated two, through the application, with one further review
  submitted once; the earlier comments stay and say where the stop continues.
- **AC6** A published tour whose every stop was removed and drafted again is
  published over the earlier one; a review pending on GitHub is said in plain
  words before anything is sent, and after it is gone the tour publishes.
- **AC7** Earlier comments are read where they were written; the review
  being written is still held to the expected head.
- **AC8** No GitHub node ID is shown where a tour to load is named.

## Done

Built at `ecacc7271`. Focused rows pass on macOS in the dev preset: the core,
GitHub contract, Qt tour and `application_review_tour_publication_*` rows, the
three composed drawer-fit rows, the keyboard shortcut rows, the architecture
boundaries and the format gate; clang-tidy over the 28 changed translation
units reports nothing in this card's lines.

Not verified: Windows and Linux; the whole suite; the full
`application_composition_contract` (its focused source-digest check passes
after the reseal); live GitHub (the courses run against the fixture, which
serves an outdated comment and a moved comment as BPR-1538 recorded GitHub
doing); a stopped update resumed part-way after a push (the existing
`update` and resume courses cover the journal, not together with pushed
comments); and the owner's look, prepared and not served.

The documentation gate passes with `main`'s `docs/issues/NEXT_ID`; on this
lane alone it reports that the lane's counter is behind `main`'s, which the
merge resolves.

## Attended look

Prepared and not served. Ten questions, each Accept or Reject:

| Candidate | Kind | Question |
|---|---|---|
| `BPR-2676-moved-notice` | build | Does the tour say plainly that the pull request moved? |
| `BPR-2676-only-deciding-stops` | build | Are only the stops that need you listed? |
| `BPR-2676-follow-head` | design | Is one button right for a tour not yet published? |
| `BPR-2676-stop-places` | build | Does each listed stop show where it was and where it is? |
| `BPR-2676-stop-choices` | build | Do Keep, Pick new lines and Drop stop do what they say? |
| `BPR-2676-stop-actions-together` | build | Do a stop's actions sit together, trash included, without Edit? |
| `BPR-2676-trash-plain` | design | Is a plain trash right now that it never asks? |
| `BPR-2676-publish-update` | build | Is Publish update a real button that says what blocks it? |
| `BPR-2676-update-publishes` | build | Does the update publish after the push, start to finish? |
| `BPR-2676-pending-review-words` | design | Is the unsent review message clear enough to act on? |

- Attended session `3534bfdb0eb6789c06de779d9e9b2d38`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2676-tour-moved-v002`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`
  with the default registry.
- Lifecycle: checked (no violation, no waiver), initialized, prepared and all
  ten candidates marked ready on 2026-12-18. Not served, and no verdict has
  been asked for or given.
- Frozen root `/Users/jaeger/bpr-2676-tour-moved-v001.1byfh4q6`, frozen from
  `67e649ef84b8` (this card's closing commit, the lane's HEAD at the freeze) by
  `scripts/freeze_attended_build.py freeze`; it opens with
  `python3 /Users/jaeger/bpr-2676-tour-moved-v001.1byfh4q6/launch.py`. A
  tests-on build on the `tour-moved-v1` fixture with the Fixture agent: on
  opening it writes and publishes a tour of three stops to the stand-in
  GitHub, the push arrives, and the tour's tab is left in front.
- Evidence for the build questions: the launcher's own `--check` reached
  `ATTENDED_TOUR_MOVED_SHOWN` offscreen and started no real agent; the frozen
  build's `tour_head_update_view` passed; and the frozen executable, run
  offscreen with `BPR_ATTENDED_TOUR_UPDATE` set, kept stop 2, dropped stop 3
  and published the update (`ATTENDED_TOUR_UPDATE_PUBLISHED`).
- The three design questions show stills rendered by the frozen build's
  `tour_head_update_view --render`: a tour not yet published after a push, the
  trash at rest, and the banner for a review pending on GitHub.
- Remove the root with `scripts/freeze_attended_build.py remove` once the look
  is taken.


## Owner verdict

Attended session `3534bfdb0eb6789c06de779d9e9b2d38` (state `~/.mask/attended-review/owner-review-20261218-bpr2676-tour-moved-v002`), handed back 2026-12-18. Host stopped; frozen root removed.

- Accepted: follow-head, moved-notice, only-deciding-stops, stop-places, publish-update.
- `stop-actions-together`: accepted. Note: the trash should sit in a consistent place so deleting several stops needs no hunting.
- `stop-choices`: rejected. Pick new lines landed on a diff with no guidance on what to do; and there is no agentic way to fix up the tour, which is what the owner wants most of the time.
- `trash-plain`: rejected. Delete should ask for confirmation, with Shift bypassing it; otherwise a stop is too easy to delete by accident.
- `pending-review-words`: rejected. It names the problem but not how to fix it.
- `update-publishes`: rejected as untestable through the fixture ("No idea. Don't think I can test through the fixture.").

Follow-ups: BPR-2679 (stop choices, agentic fix-up, trash placement and confirmation, a live-testable update), BPR-2680 (leftover pending review: say how to fix it and offer discard or submit in the app), BPR-2681 (show a stop's new code in the moved notice).
