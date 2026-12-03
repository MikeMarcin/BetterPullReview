---
schema: "implement-rfc.card.v1"
id: "BPR-2454"
title: "A comment GitHub cannot attach to its line is a warning with its corrective actions"
status: "Done"
rfcs: []
depends_on: ["BPR-1706", "BPR-1732", "BPR-1735", "BPR-1736", "BPR-2172"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"6e385857a","origin":"owner, 2026-12-01: the 'GitHub can't attach a comment to this line' warning when starting a review from a draft is not clearly a warning, needs a different backdrop, and should carry its corrective actions (move to the nearest relevant line, agentic and indigo where it can fail, or publish as a single comment)","reservation":"docs/issues/_reservations/BPR-2454--BPR-2454--6e3f514b2367.json","related":["BPR-1716","BPR-2078"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"6e385857a","evidence":{"kind":"command","detail":"core_unattachable_comment: inside and outside hunks, near (Move within eight lines, the earlier at a tie, lines holding another comment passed over) and far (Ask the agent when ready, else Post only), a deleted file's base lines attachable, outdated (not_on_commit) and base-changed lines offer Post only, a range has no file comment, a converted file comment and pending lines say nothing; the agent's LINE: answer is read, and a line outside the hunks, the comment's own line, an occupied line or no line is refused."}},{"criterion":"AC2","outcome":"pass","revision":"6e385857a","evidence":{"kind":"command","detail":"qt_unattachable_notice_view and qt_review_submission_editor_scale_100/125/200: the block's words for each reason, its actions in the core's order, Ask in the agent accent (agent_run_control) and disabled while it runs with an outcome line, a plain failure, the warning mark drawn, every part inside a 280 px drawer; the Finish your review held row shows the same block in place of the old reason and Publish as file comment, each action reports its comment, Submit waits."}},{"criterion":"AC3","outcome":"pass","revision":"6e385857a","evidence":{"kind":"command","detail":"application_unattachable_comment_public_path with the Fixture agent on review-repository#17: a held review comment is moved from Finish your review and stays in the review; a drawer draft near a hunk shows the warning with Move and Post and no Add single comment or Start a review, Publish disabled, and Move writes it on the nearest free changed line; a far draft's Ask sends one turn and the core-checked line takes it; a second Ask the agent cannot place says so and leaves it; Post posts one file comment linking head line 86; the review is submitted with the three moved comments at their new lines and no other file comment."}},{"criterion":"AC4","outcome":"pass","revision":"6e385857a","evidence":{"kind":"command","detail":"application_review_submission_composition_public_path updated: the BPR-1735/1736 courses now press the warning's Post on the held row and in the drawer instead of a silent Publish, with the same file-comment bodies and native-attempt counts."}},{"criterion":"AC5","outcome":"pass","revision":"6e385857a","evidence":{"kind":"observation","detail":"Cocoa BPR_NATIVE_LOOK renders, Light and Dark, before (the reported plain refusal under Add review comment; the held row's Publish as file comment) and after (drawer near, far, agent found no line; Finish your review held row), outside the repository in the task scratch folder unattachable-renders."}}]
---

# BPR-2454: A comment GitHub cannot attach to its line is a warning with its corrective actions

The owner, 2026-12-01: "the whole 'GitHub can't attach a comment to this line'
warning when trying to start a review from a draft comment is not clearly a
warning, it needs at least a different backdrop from the normal draft text.
Further it should include the corrective actions with it. I dunno what those
are, probably it's try to move the draft comment to the nearest relevant line
in the diff if one is close (this is probably agentic and indigo colored since
it can fail if there's no suitable place) or publish to the PR as a single
comment which appears to be the current fallback it's just unclear and
inconsistent."

## What was inconsistent

A draft on a line outside every hunk of GitHub's diff ([[BPR-1735]]) was said
four ways and sent a fifth:

- The drawer folded "…so GitHub can't attach a comment to it. Publish adds a
  comment on the file instead…" into the warning mark ([[BPR-2172]]) and kept
  Add single comment and Start a review offered.
- Start a review then refused with "GitHub can't attach a comment to this
  line, so it goes on the file and is published on its own, not in a review.
  Use Publish." in the same small text as the draft, naming a Publish button
  the composer does not have.
- Add single comment (and ⌘⇧↩) quietly posted a file comment with a permalink
  ([[BPR-1706]]), or with nothing learned tried the line first
  ([[BPR-1736]]).
- A comment already in the review was held on Finish your review as "GitHub
  shows no change near line N, so it can't place this comment in a review"
  with Publish as file comment; the comment itself said the same in the
  composer's plain notice.

## What it is now

The core (`core/unattachable_comment`) decides from the placement it already
made and GitHub's own hunks why the line takes no comment and what is offered:
Move to the nearest changed line within eight lines that holds no other
comment of the reviewer's; Ask the agent to place it when no line is near, a
line GitHub takes exists and an agent is ready; Post on the file, linking the
line, for a single line. It checks an agent's `LINE: n` answer the same way
before anything moves.

The drawer and Finish your review draw the same block: the attention amber
backdrop and warning mark, the reason in plain words, and the actions, Ask in
the agent accent with its outcome under it. Add single comment and Start a
review give way to it; Publish, the keys and Start a review send nothing until
the reviewer chooses. Move writes the words on the new line, joins the review
the comment was in and deletes the old draft. Post on the file is the drawer's
own Publish, chosen.

Not covered: a move on an earlier commit's side of a filtered diff (its
document is not GitHub's, so only Post is offered there).

## Acceptance

- AC1. The core decides the reason, the nearest line and the actions, and
  checks an agent's line.
- AC2. The block and the held row present them alike, in both themes, at the
  drawer's narrowest width.
- AC3. A public-path course exercises Move from the review and the drawer,
  Ask (placed and not), Post, and the submission.
- AC4. The existing review-submission course takes the explicit Post.
- AC5. Before and after renders.
