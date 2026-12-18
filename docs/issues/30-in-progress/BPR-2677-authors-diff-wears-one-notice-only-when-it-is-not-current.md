---
schema: "implement-rfc.card.v1"
id: "BPR-2677"
title: "Author's diff wears one notice, only when it is not current"
status: "In Progress"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2677--BPR-2677--afd2f572a099.json","found_by":"owner, 2026-12-18, rejecting BPR-2674's line over the diff in attended session 04d9929e426bad69594fc0455bcc06ea: \"This is garbage ux\"; asked which direction to take: \"put a deep-worker to /frontend-design it\"","related_cards":["BPR-2674","BPR-2664","BPR-2642","BPR-2172"],"related_rfcs":["RFC-BPR-0108","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before any candidate was drawn"}
acceptance: []
---

# BPR-2677: Author's diff wears one notice, only when it is not current

## What the owner said

[[BPR-2674]] made Author's diff follow its worktree and stood a line over
every diff: "Files on disk, over local branch 4e99e18, against its merge base
with main, cbc3fd9. GitHub head 4e99e18 is the same commit." It turned amber
and offered Refresh or Fetch and Update when something differed.

The owner's verdicts on 2026-12-18 (session
`04d9929e426bad69594fc0455bcc06ea`): the diff behind its branch and GitHub
ahead of the branch were accepted. The line itself was rejected: "This is
garbage ux". Asked which direction to take: "put a deep-worker to
/frontend-design it".

So the behaviour stays and the line goes.

## Design

`frontend-design:frontend-design` was loaded first and the candidates were
drawn with it.

What the line got wrong, read against the owner's verdicts:

- It was always there. A diff that is current needs nothing said over it.
- Its headline was two commit hashes and the words "merge base". The author
  wants to know whether the diff is current and what to press.
- Its action was a small quiet button at the end of a wrapped sentence.

The principles the candidates share:

1. Silence is the default. In sync, nothing is drawn and the code stands
   directly under its tab.
2. One sentence a person would say, about the diff or the branch, with no
   commit in it: "This diff is behind your branch."
3. One push button of the platform's own, named as the same action is named
   everywhere else in the application.
4. Commits are a tooltip.
5. Nothing invented: the warning mark and amber ground of the Placement
   warning ([[BPR-2172]]), the window's font, the palette's colours.

Three candidates were built in the real window and drawn by the desktop
course under Cocoa, off screen:

| | Where | What it costs |
|---|---|---|
| A, strip | One row between the document tabs and the code | One row, only while something is wrong |
| B, tab row | At the right end of the document tab strip | No row; a short phrase and a small chip beside the tabs |
| C, card | A rounded warning card over the code | Two rows; the commits are on its face |

**A is built.** The reasons:

- The file's tab is the wrong owner. A diff behind its branch is the draft's
  capture, and GitHub ahead is the branch: neither is a property of one file.
  The strip also stays over a report's and the tour's tab, where the notice
  has nothing to say.
- The tab row cannot hold it. The strip is 28 pixels high; a platform push
  button asks for 32 and is cut (the course refused it: "authorSourceOffer
  'Fetch and Update' is 28 high and asks for 32"). With a chip instead, "GitHub
  is ahead" and "Fetch and Update" take half of the document column at the
  window's default size and squeeze the file's tab; a second tab makes them
  scroll. The words must also shrink to a phrase that drops its subject.
- The card spends two rows and puts the commits back on the face, which is
  what the owner called secondary.
- A row over the code is where the thing it describes is, with the button at
  the end of the reading line. It moves the code down by one row only when
  there is something to act on.

The renders of all three are kept at `/Users/jaeger/bpr-2677-design-renders`
(outside the repository) and are the options of the owner's decision
question.

## What the notice says

`core::decide_author_source` names one notice at a time, the one the author
can act on first.

| State | Sentence | Button |
|---|---|---|
| In sync, unpushed commits, an earlier capture the author chose | nothing | none |
| The captured diff is behind the branch | This diff is behind your branch. | Refresh |
| It is behind the worktree (the target or merge base moved) | This diff is behind your worktree. | Refresh |
| GitHub has commits the branch lacks, counted | GitHub has 3 commits your branch does not. | Fetch and Update |
| GitHub's head is not fetched yet, so it cannot be counted | GitHub has commits your branch does not. | Fetch and Update |
| The branch and GitHub each have commits the other lacks | Your branch and GitHub each have commits the other lacks. Merge GitHub's branch into yours in your worktree. | none |
| Behind, and the draft keeps as many captures as it may | This diff is behind your branch. This draft keeps 32 captures at most, so it cannot be refreshed. | none |
| The file has uncommitted changes a captured diff does not show | This file has uncommitted changes that this diff does not show. Edit shows them. | none |

The tooltip names the commits: "This diff shows your branch at 557e212. It is
now at 7e5f56c.", "Your branch is at 18a7f7c. GitHub's is at 6e0abd6."

## Not in this card

- What [[BPR-2674]] decided about following a worktree, which comparison
  Files shows, and when the worktree is read. None of it changes.
- The 32-capture ceiling.
- The Workflow drawer's own words for a branch behind its pull request.
