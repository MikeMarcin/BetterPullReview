---
schema: "implement-rfc.card.v1"
id: "BPR-2676"
title: "Updating a published tour after its pull request moves"
status: "In Progress"
rfcs: ["RFC-BPR-0042", "RFC-BPR-0099", "RFC-BPR-0106", "RFC-BPR-0133"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2676--BPR-2676--242cccf7e521.json","found_by":"owner, 2026-12-18: \"Updating an already published tour after updating a PR is so freaking janky that I want to give up.\"","related_cards":["BPR-1538","BPR-2014","BPR-1992","BPR-2451"]}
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
- **Qt**: the notice over the stops with its rows and choices; each stop's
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
  the fixture and leaves the tour's tab in front once the push is read.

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
