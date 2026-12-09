---
id: "RFC-BPR-0140"
title: "An uninteresting update to a pull request I reviewed is marked seen for me"
status: "Proposed"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0003","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0007", "RFC-BPR-0089", "RFC-BPR-0116", "RFC-BPR-0138"]
---

# An uninteresting update to a pull request I reviewed is marked seen for me

## Problem and grounded current behavior

The owner suggested "a useful mode for auto marking uninteresting changes on
reviewed PRs as seen" ([note 1](assets/babysit-pr-v1/SOURCE_NOTES.md)). Today every new head of a
pull request I reviewed comes back as mine to look at, whatever it changed.

- A pull request I reviewed whose head moved is in the bucket
  `changed_since_my_review`, which Home puts in Needs me with "New commits
  since you approved. Your approval still stands on GitHub."
  ([review_queue_attention.cpp](../../src/core/src/review_queue_attention.cpp)).
  The author merging the base branch in is enough. The row's **Seen** button
  is how I say I have looked, and it is a press per update.
- Inside the review, a file's receipt survives a new head "exactly when the
  compared material identity is unchanged" (`carry_over`,
  [review_ledger.hpp](../../src/core/include/bpr/core/review_ledger.hpp)).
  That material is the pair of blobs compared and my diff options
  (`file_material`,
  [diff_model.cpp](../../src/core/src/diff_model.cpp)). When the base
  the author merged in touched a file the pull request also changes, both
  blobs differ, and the file returns as unread and unaccepted though its
  change is line for line the one I reviewed.
- A receipt does not say who made it. `file_receipt` holds the file, the
  material, the read state, Accepted and Excluded, and nothing about an
  automatic origin. Marking a presented file Seen is already automatic and
  is stored exactly as a press is.
- The parts that tell an uninteresting update from an interesting one
  exist separately: the cause of a new epoch and whether its material is
  the same (`epoch_cause`,
  [epoch_model.hpp](../../src/core/include/bpr/core/epoch_model.hpp));
  which commits only merge the base (`merges_base`, used by What changed
  since my review,
  [RFC-BPR-0116](RFC-BPR-0116-a-returning-pull-request-says-what-changed-and-whether-a-comment-was-addressed.md));
  which files are set aside as generated
  ([RFC-BPR-0089](RFC-BPR-0089-commit-scoped-review-and-generated-files.md));
  and my whitespace setting. Nothing joins them, and none of them runs
  until I open the pull request.

The product contract lists "automatically changing review disposition"
among its non-goals. This RFC changes no disposition: no verdict, no defect
and nothing on GitHub.

## Proposed behavior and boundaries

### Babysitting a pull request I reviewed

An open pull request on which I have submitted a review offers **Babysit**
where [the first RFC](RFC-BPR-0138-babysit-a-pull-request-from-home.md)
puts it for one I authored, under the same limit, pause and log. A setting,
off by default, babysits every pull request from the moment I submit a
review on it.

For a reviewed pull request, babysitting does one thing: when the head
moves, it decides which of the update's files are uninteresting, before I
open anything. Its only raise is Not watched.

### What makes a file uninteresting

The **update** is the change from my returning point, which RFC-BPR-0116
defines as the later of my last submitted review and my last Seen, to the
new head. Core decides each file the pull request changes at either end. A
file is **uninteresting** when one of these holds:

- **Same shown change.** Under my own diff options, the lines the file
  removes and adds, in order, are the same at the returning point and at
  the new head. This covers a file nothing touched, a merge of the base or
  a clean rebase that moved the code around my change, and whitespace my
  setting already ignores. With whitespace compared exactly, a whitespace
  edit is a different change.
- **Set aside as generated**, at the new head, by RFC-BPR-0089's rule.
- **Excluded** by me.
- **No longer in the pull request.**

Every other file is **interesting**, and so is every file when the answer
cannot be computed: the returning point's material cannot be read, as after
a rewritten branch whose earlier commits are gone, or the update changes
more than 300 files. Nothing is guessed, and no agent takes part.

The decision is deterministic: the same two heads, base and diff options
give the same answer for every file.

### What happens to an uninteresting file

It keeps the receipt it had: its read state and its Accepted, attached to
the new material. The receipt records its **origin**: that babysitting
carried it, and for which of the four reasons. In the review the file shows
that origin where its progress is shown, and **Show as new** returns it to
unread and unaccepted. An interesting file is reopened exactly as today.

For a babysat pull request this is decided for every file when the new head
is observed, by reading the two heads into the existing Git cache in the
background. It does not wait for a file to be presented.

### What happens to the row

- **Every changed file is uninteresting.** BPR marks the new head Seen for
  me. This is the row's local Seen for commits only: an automatic Seen
  never marks a comment read. The row leaves Needs me as it does after a
  press, and says why and that it was automatic: "Up to date: 3 new commits
  only merged main. Marked seen for you." **Show as new** on the row undoes
  it.
- **Some are interesting.** The row is in Needs me as today, and its
  sentence says how much is new: "4 of 11 changed files are new to you."
  Opened, the review's progress shows only those four as unread.
- **GitHub dismissed my approval, or my review was requested again.** The
  row stays in Needs me whatever the files are, because Approve again is
  mine to press. Its sentence still says when the update was uninteresting.
- New comments keep their own bucket and are untouched.

Each of these is one entry in the activity log.

### Boundaries

- Babysitting never submits, approves, dismisses or comments, and never
  marks GitHub's Viewed checkbox. Seen and receipts are local, as they are
  today.
- An agent never marks anything seen and never decides what is
  uninteresting. What an agent may add is a prepared summary of the
  interesting part
  ([the preparation RFC](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md)).
- A pull request that is not babysat behaves exactly as today, including
  `carry_over`.
- This extends RFC-BPR-0007's rule for a receipt surviving a new head, for
  babysat pull requests only, as the [amendments](assets/babysit-pr-v1/AMENDMENTS.md) state.

The owner settled that a carried receipt keeps Accepted: "keep it" (D06,
[note 5](assets/babysit-pr-v1/SOURCE_NOTES.md)). The rest are proposals on the owner's
suggestion, not confirmed: P10, P12 and P13 in the
[decision record](assets/babysit-pr-v1/DECISIONS.md#decisions).

## Acceptance criteria

- **AC01:** A reviewed pull request offers Babysit and one I neither authored nor reviewed does not; with the setting on, submitting a review starts babysitting that pull request; with it off, it does not.
- **AC02:** For an update that only merges the base, a file the base also touched and whose removed and added lines are unchanged is uninteresting, and a file whose change differs by one line is interesting; the same inputs give the same answer with no clock, request or Qt.
- **AC03:** A whitespace-only edit is uninteresting under a whitespace setting that ignores it and interesting under exact comparison; a file set aside as generated, an Excluded file and a file no longer in the pull request are uninteresting.
- **AC04:** When the returning point's material cannot be read, or the update changes more than 300 files, every file is interesting and nothing is marked Seen.
- **AC05:** An uninteresting file keeps its read state and Accepted on the new material with an origin naming babysitting and the reason; Show as new returns it to unread and unaccepted; and an interesting file is reopened as today.
- **AC06:** With every changed file uninteresting, the new head is marked Seen without a press, the row leaves Needs me and says the Seen was automatic and why, no comment is marked read, and Show as new returns the row to Needs me.
- **AC07:** With some files interesting the row is in Needs me and states how many are new, and the opened review shows exactly those as unread without any file having been presented first.
- **AC08:** With my approval dismissed or my review requested again, the row stays in Needs me although every file is uninteresting; nothing is submitted to GitHub on any path of this RFC; and a pull request that is not babysat is reopened file by file exactly as before.
- **AC09:** On a frozen build serving a reviewed, babysat pull request whose update merges the base and changes one file, the owner accepts the row, the carried files' origin and Show as new.

## Proposed delivery

[Classification and receipt origin](../issues/30-in-progress/BPR-2558-uninteresting-updates-classification-and-receipt-origin.md),
[the automatic Seen on Home and in the review](../issues/10-backlog/BPR-2559-automatic-seen-on-home-and-in-the-review.md)
and [closeout](../issues/10-backlog/BPR-2560-close-rfc-0140.md) form the
third [milestone](plans/babysit-pr-v1/milestone-plan.json).
