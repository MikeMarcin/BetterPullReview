---
schema: "implement-rfc.card.v1"
id: "BPR-2323"
title: "A finding's side chat and its updated suggested comment are not stored, the report shows the update as an extra block, an existing draft keeps the old text, and a suggestion outside the diff can be drafted but never published"
status: "Done"
rfcs: []
depends_on: ["BPR-2322"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-11-20, build 71 on macOS, a GitHub Enterprise pull request: from a report's finding the owner asked a follow-up, used Update suggested comment, drafted the comment and published. GitHub refused the line, the app's advice led to a second refusal, and after a restart the follow-up and the update were gone. A second follow-up the same morning showed the same: nothing of it is stored","reconciled_with":"BPR-2322 (owner, 2026-11-20: \"You're going to have to reconcile this one with what we've actually decided to do with follow-ups\")","reservation":"docs/issues/_reservations/BPR-2323--BPR-2323--bbd90ddef505.json","related_cards":["BPR-1084","BPR-1706","BPR-1735","BPR-1736","BPR-2232","BPR-2286","BPR-2322","BPR-2352","BPR-2376","BPR-2414","BPR-2454","BPR-2465"],"rescoped_20261208":"A-C delivered by BPR-2376, BPR-2414 and BPR-2465 (Undo/Redo and the round chip superseded); D and the Discard line done here; Verbose content, key and agent, Update draft and Restore lines remain","second_pass_20261210":"key and agent on every side chat line, Update draft and Restore lines, the policy-refused publish line and AC4 drafting done; parked on the owner's decision about recording side chat words at Verbose","related_rfcs":["RFC-BPR-0127","RFC-BPR-0128"]}
---

# BPR-2323: A finding's side chat and its updated suggested comment are not stored, the report shows the update as an extra block, an existing draft keeps the old text, and a suggestion outside the diff can be drafted but never published

[[BPR-2286]] added **Ask follow-up** on a finding and **Update suggested
comment**. [[BPR-2322]] replaced its follow-up window with the item's side
chat: a column beside the report (or the code), built from the Tour tab's
side chat, holding one conversation per item. This card is written against
that design. On the owner's first real use (before BPR-2322), every part of
the path let them down, and BPR-2322 changed only where the conversation is
shown, not any of these:

- **A.** The conversation and the update are lost on restart.
- **B.** The update is not an edit of the report. It is a flat block added
  under the unchanged finding.
- **C.** The update does not reach a draft that already exists.
- **D.** The finding's suggestion sat on lines outside the diff. It was
  drafted as a suggestion GitHub can never take, and the app's advice after
  the refusal could not work either.
- **E.** None of it is in the diagnostic log.

## Judged against BPR-2465 and main (2026-12-08)

Read against main at `db4f478c0`. Most of this card was delivered by later
cards; what was left of D and part of E is done here. The second pass
(2026-12-10) finished D and E but for the words at Verbose, which wait on
the owner's decision below.

| Part | Where it stands | By |
|---|---|---|
| A. Stored side chat | Done otherwise. An item's chat keeps sessions under its own native scope, and History reopens their rounds after a restart ([[BPR-2414]]); a used update of a report's finding is an edit record in `agent_finding_edits` and survives a restart ([[BPR-2465]]). The "Follow-up (3 rounds)" chip is superseded by History. | BPR-2414, BPR-2465 |
| B. Update edits the report | Done otherwise. No "Suggested comment, updated:" block: the finding is drawn revised, its Suggested change moved with it ([[BPR-2376]]), and an edit says "Edited by you." with Restore original ([[BPR-2465]]). Undo and Redo of the report are superseded by Restore original (BPR-2465's decision, made for the owner). | BPR-2376, BPR-2465 |
| C. The draft follows | Done otherwise. An unchanged draft follows the update in one revisioned edit; a changed one is kept and the finding offers Update draft ([[BPR-2376]]); a moved finding moves its draft ([[BPR-2465]]). | BPR-2376, BPR-2465 |
| D. A suggestion outside the diff | Partly otherwise: the agent writes no suggestion on unchanged lines ([[BPR-2352]]), and a draft GitHub cannot attach shows the warning with Move, Place nearby and Post on file instead of a silent publish ([[BPR-2454]]). **Left, done here:** Post on file of a suggestion was still refused (`incompatible_body`), and the advice after `off_hunk_refused` still said "Publish as file comment?". **Second pass:** a finding off the diff is drafted with its suggestion as a code block. | this lane, done |
| E. Logging | Partly otherwise: `agent.side_chat` Standard lines for a question, a proposal and a Use or Apply, with refusals and lengths ([[BPR-2322]], [[BPR-2465]]). **Done here:** Discard; second pass: the agent and the finding's subject on every line, Update draft, Restore original and the policy-refused publish. **Waiting:** the words at Verbose, an owner decision (see Remaining). | this lane, parked |

### Done here

- Core `suggestion_as_code_block` (`pull_request_suggestion.hpp`): every fence
  `classify_review_body` reads as a suggestion names the file's language
  instead (its extension when GitHub's Markdown knows it, `text` otherwise);
  the result is always portable.
- The unattachable warning (`unattachable_notice_of`, new `aSuggestion`) says,
  where Post on file is offered for a suggestion, "On the file, its suggested
  change becomes a code block, without Commit suggestion." and Post's tip says
  it is made one first.
- Post on file of a suggestion, in the drawer and from Finish your review,
  first makes the field's suggestion a code block as one edit of the field,
  then publishes once that edit is kept (`make_shown_suggestion_code`,
  `publish_when_ready`); with a review in progress the file comment the
  review carries takes the converted words (`post_draft_on_file_in_review`).
- After `off_hunk_refused` a suggestion is told "A suggested change can't go
  on the file as it is: Post on file sends it as a code block, without Commit
  suggestion."; after `incompatible_body` it is told to move it to a changed
  line or choose Post on file.
- `side_chat_discard`: Discard of a proposal or of a proposed finding edit is
  one Standard `agent.side_chat` line with the apply action it was for and
  its lengths, no words.

### Verification of what was done here

macOS arm64, dev preset (Debug), Fixture agent only, over main `db4f478c0`.

| Check | Result |
|---|---|
| `core_pull_request_suggestion` (`test_a_suggestion_becomes_a_code_block_for_the_file`: the fence takes the extension, case folded; backtick and tilde fences, spaces kept; no known language is `text`; a two-backtick run is no fence; the result always portable; a portable body unchanged) | pass |
| `core_operation_diagnosis` (a `side_chat_discard` line reads back, names its action, refused without one) | pass |
| `application_follow_up_host` (a Discard of a proposal and of a proposed finding edit is one line with its action and length; a stale Discard writes none; no line holds a word) | pass (first run failed on the course's own line count, which the two new lines moved; recounted) |
| `qt_unattachable_notice_view` (the suggestion sentence where Post on file is offered, Post's tip, nothing said where it is not offered) | pass |
| `application_unattachable_comment_public_path`, new last step: a `suggestion` on head line 86 of review.cpp, opened afresh; the warning says "without Commit suggestion", Post's tip says "code block"; Post posts one file comment linking line 86 whose words are the comment with a `cpp` fence | pass (the first run failed at writing the comment straight after the previous Post, on the same line; the step now reopens the pull request first) |
| `qt_review_draft_editor`, `qt_review_submission_editor_scale_100`, `application_label_authoring_contract` (the `incompatible_body` words still lead), `application_follow_up_public_path`, `application_finding_edit_public_path` | pass |
| `application_review_round_trip_composition_contract`: production manifest digest resealed `18646ef4…` to `bc00ed55…`; full-application and mutation-branch pins unchanged | pass |
| `architecture_boundaries`; `format_check.py` (clang-format 22.1.8) on the 17 changed C++ files; `scripts/verify_test_waits.py` | pass |
| `tidy.py` on the changed sources and tests | one finding, `workbench_window_comments_and_threads.cpp:1682` (`TrayTourCount` null), in code this change does not touch |
| `python3 scripts/verify_documentation.py --root .` | `DOCUMENTATION_OK` |

Not run: a failing-before run of the new course step (the words it checks are
new; without the change Post on file of a suggestion ends in the policy's
`incompatible_body`, as `review_publication_policy.cpp`'s `fallback` and the
card's step 6 show), and the in-review Post on file of a suggestion through
a course (`post_draft_on_file_in_review`; covered by reading only).

### Done here, second pass (2026-12-10, over main `86775024c`)

- **The agent and the finding on every side chat line.** A side chat line's
  trace ends `agent=PROTOCOL` (`core::side_chat_trace::Agent`, the
  protocol's stable name, or `none`); a line written before it still reads
  back. `follow_up_host` remembers the protocol each item's chat last ran
  with (`follow_up_agent::Protocol`, which the window fills from the
  picker's entry). Every side chat line's request identity is
  `application::side_chat_subject(key)`: a SHA-256 prefix of the item's key
  with the top bit set, never zero and never the key. The logger writes it
  only under Include locally; an anonymized line keeps only its session's
  `request_label`, so the lines about one finding read as one and none says
  which.
- **Update draft and Restore original.** New actions
  `side_chat_update_draft` (Update draft on a report's finding or a finding
  card, logged once the draft edit is kept, or refused with
  `target_changed` when the draft changed meanwhile, with the draft's
  length before and after) and `side_chat_restore` (Restore original:
  `update_suggestion` or `edit_finding` for what it undid, and the
  comment's length before and after). The window writes them through
  `follow_up_host::note`, which adds the held chat's rounds and agent.
- **A publish the policy refuses.** The review mutation decorator writes a
  started and a failed `publish_comment` line with
  `failure=incompatible_body written=0` for a publish the provider's
  publication policy refuses before any request.
- **AC4's first half.** `core::finding_draft_for_route`: where a comment
  goes as a file comment or as an attempt GitHub may refuse
  (`takes_suggestion` false: `off_hunk_file`, `off_hunk_unknown`,
  `refused`), a finding's suggestion is drafted as a code block in the
  file's language. Draft comment on a finding does this on the whole pull
  request's diff once GitHub's diff of the file is read, and the card says
  "Lines 14055–14056 are not in this pull request's changes, so its
  suggested change was drafted as a code block: Post on file posts it,
  without Commit suggestion." On a filtered comparison, or before GitHub's
  diff is read, the draft keeps the agent's words and BPR-2454's warning
  still guards the publish.

### Verification, second pass

macOS arm64, dev preset (Debug), Fixture agent only.

| Check | Result |
|---|---|
| `core_operation_diagnosis` (agent named and read back for every protocol; a line without it reads back with none; an unknown or repeated agent refused; `side_chat_update_draft` and `side_chat_restore` read back, refused and named; earlier actions keep their families) | pass |
| `core_off_hunk_fact` (`finding_draft_for_route`: outside the diff with the fact unknown or unsupported, and a range across the hunk's edge, a suggestion becomes a code block, portable; inside a hunk, where GitHub took such a comment, or with nothing known, as written; a plain comment unchanged) | pass |
| `application_follow_up_host` (every line about a finding carries its subject and the agent, never the key; `note` writes Restore with the held chat's rounds and agent, and a refused Update draft of an unheld item as failed with no agent) | pass (first run failed on the course's own line count, which the two new lines moved; recounted) |
| `application_operation_diagnostics` (a publish refused before any request: a started and a failed `publish_comment` line, `incompatible_body`, `written=0`, nothing private) | pass |
| `application_release_maintenance` (the new lines export under either policy; an agent named by anything else loses its detail) | pass |
| `application_follow_up_public_path`, Verbose on: the report's Update draft is `side_chat_update_draft failure=none ... apply=update_draft refusal=none`; every answered question names an agent other than `none`; no line holds `finding:` or `report:` | pass |
| `application_finding_edit_public_path`: Draft comment on renderer.h line 3 drafts the fixture finding's suggestion as a ```` ```h ```` block with no ```` ```suggestion ````, and the finding says "Line 3 is not in this pull request's changes, so its suggested change was drafted as a code block"; Restore original writes `side_chat_restore failure=none` naming `edit_finding`, and no key | pass |
| `application_review_round_trip_composition_contract`: production manifest resealed `17a14ee0…` to `6bdc11ca…`; full-application and mutation-branch pins unchanged | pass |
| `architecture_boundaries` (with the MASK `cpp-architecture-rules` payload linked in for the run and removed after); `format_check.py` (clang-format 22.1.8) on the 19 changed C++ files; `tidy.py` on the changed core and application sources; `scripts/verify_test_waits.py` | pass |

Not run: `qt_item_side_chat` (no Qt source changed); a course where
GitHub's diff of the file is not yet read when Draft comment is pressed
(the draft then keeps the agent's words, and BPR-2454's warning guards
the publish).

### Remaining: an owner decision (parked on human review)

Change 5's Verbose content, and AC5's second half and AC7 with it: the
question, answer, proposed text, finding title, path and lines written to
the local log at Verbose. Not built, because it reverses a promise the
product makes in writing: `docs/development/storage-and-diagnostics.md`
says "Names, paths and review text are never recorded", the corporate
security packet says diagnostics hold "only codes and counts", and the
logger admits printable ASCII enums and counts only. Recording it means a
content field the logger writes, the recent-context ring retains (it keeps
Verbose events even at Standard), the anonymized export strips and the
identifying export must decide about, and both documents change.

The question for the owner, Accept or Reject: "Record side chat words
(question, answer, proposed text, finding title and path) in this
computer's diagnostic log when Detail is Verbose, never in an anonymized
export, and change the privacy statement that review text is never
recorded?" Accept: a follow-up card builds the content channel and the AC7
marker test. Reject: AC5 and AC7 close with lengths only, as now.

## Observed (build 71, before BPR-2322)

The owner, 2026-11-20, build 71 on macOS. A Claude stream-JSON agent's
review of a GitHub Enterprise pull request. Its report had one Must fix
finding. The finding was about lines 14055–14056 of a 20,432-line C++ file
that the pull request **does not change**: a second site of the same bug,
which the pull request missed. The pull request's only hunk in that file is
lines 3628–3643. The finding carried a `suggestion` block.

What the owner did, and what happened:

1. **Ask follow-up** on the finding (then a window; since BPR-2322 the
   side chat): "Can this be a cpp block instead of a
   suggestion?" The agent agreed and explained the trade-off.
2. **Update suggested comment**, then **Use this**. The window (now the
   side chat) said
   "Suggested comment updated. Draft comment drafts it from now on; nothing
   is posted." Under the finding, the report kept its "Suggested change"
   diff and added a line, "Suggested comment, updated:", followed by the new
   comment as one run of plain text, with the code fence's backticks shown
   literally.
3. The finding read **Drafted**: it had been drafted before the update. The
   owner published. GitHub answered:

   ```text
   422 Validation Failed: pull_request_review_thread.line must be part of the diff
   ```

   The app logged `off_hunk_refused` and said "GitHub refused a line comment
   here. Publish as file comment?"
4. The owner published again, as advised. The log has no further
   `publish_comment` event in that session: nothing was sent, and nothing
   said so.
5. The owner restarted the app. The follow-up and the updated comment were
   gone. The draft still held the original `suggestion` text.
6. A later publish was refused locally (`incompatible_body`): "This comment
   needs a supported inline line anchor. Your draft text is kept."
7. A second follow-up on the same finding, the same morning, ran and
   answered. After it finished, a search of every store under the profile's
   `state/v1/` found neither its question nor the updated comment. The same
   search found the report, the draft and the earlier review's turns.

## Cause

### A. Nothing of a side chat is stored

- [[BPR-2286]] kept the updated suggested comment out of the stored answer,
  and listed under **Not done**: "An updated suggested comment is not
  persisted past the window." [[BPR-2322]] kept that: the record is still
  `FollowUpRevisions`, an in-memory map in the application
  (`src/app/src/github_application/window_follow_up.cpp`).
- The rounds and proposals live only in `application::follow_up_host`, in
  memory, one `core::follow_up_state` per item. Closing the side chat keeps
  them; quitting the app does not. The review's conversation in
  `native_agent_turns` holds only the review's own turn, and no agent
  session file is written for a side chat round.

### B. The report shows the update as an extra paragraph

- `report_page.cpp` (around lines 184–189) renders "Suggested comment,
  updated:" and the new text, `toHtmlEscaped`, in one `<p>` under the
  finding's actions. The finding's body, its code and its "Suggested change"
  diff are unchanged above it.
- The new text is not rendered as Markdown, so its code block loses its
  layout and shows its fences.

### C. An existing draft is left with the old text

- `use_follow_up`'s `update_suggestion` case (`window_follow_up.cpp`, around
  lines 287–297) updates the record, the Agent tab card and the report. It
  does nothing to a draft already made from the finding.
- The same file already has the right operation: `update_draft` replaces a
  draft's text "as one undoable edit, only if the field still holds the text
  the proposal was made from". It is offered only from the draft's own Ask
  about this, not from a finding whose draft exists.

### D. A suggestion outside the diff

- A comment with a `suggestion` block needs a line inside a hunk. GitHub
  refuses it elsewhere, and it cannot go as a file comment.
- The app knows the file's hunks when it drafts, but drafted the finding's
  `suggestion` on lines 14055–14056 as a line comment anyway.
- After GitHub's refusal, `review_draft_editor.cpp` (around lines 1142–1147,
  [[BPR-1736]]) offers "Publish as file comment?" without looking at the
  body. The publication policy then refuses that representation for a body
  that `requires_line_subject` (`src/core/src/review_publication_policy.cpp`,
  `fallback`, around lines 30–35): the `incompatible_body` above.
- Step 4's publish reached no `publish_comment` at all. Whether the policy
  refused it before the mutation started, or the press was lost, is
  unconfirmed. Either way the reviewer was told nothing.

### E. Not in the diagnostic log

- The review run is logged (`agent.run.started` and `agent.run.succeeded`).
  Neither follow-up wrote any event at Standard detail: no run, no apply,
  no refusal.

## Change

### 1. Store an item's side chat with the review it is about

- Each finding's side chat is stored with its review, keyed by the
  finding's key (its card's delivery and place, or the report's turn and
  row, as `window_follow_up.cpp` keys it today): its rounds (question,
  answer, outcome, time) and each proposal with its state (shown, used,
  discarded).
- Reopening the report, or the app, shows the finding's **Ask follow-up**
  chip as "Follow-up (3 rounds)". It opens the stored conversation in the
  item side chat column, and a new question carries the stored rounds, as
  the side chat does within one session.

### 2. Use edits the finding in the report, with undo and redo

- **Use this** in the side chat replaces the finding's suggested comment in
  the report: its body, its code block and its suggested change,
  re-rendered as the report renders any finding. No "Suggested comment,
  updated:" block is added under it.
- The report records the edit as a revision of the stored report, so it
  survives a restart. The original stays reachable: "Edited from the
  follow-up · Show original".
- **Undo** and **Redo** work on the report like any edit: Edit › Undo and
  ⌘Z / ⇧⌘Z while the report has focus, and an Undo link in the side chat's
  status line right after Use. Undoing restores the original text and its
  rendering. Redo applies the update again.
- A finding's card on the Agent tab shows the same text, and undoes and
  redoes with it.

### 3. Offer Update the draft too

- When the finding is already drafted, **Use this** in the side chat says
  so and offers **Update the draft too**: the side chat's existing
  `update_draft` apply, as one undoable edit of the draft, refused if the
  draft's text has changed since it was made from the finding.
- Without that, the finding keeps saying "Drafted (old text)", and **Go to
  draft** opens the draft with a note that the report's comment has changed.

### 4. Draft only what GitHub can take

- When drafting a finding whose lines are not in the diff, a `suggestion`
  block becomes a fenced code block in the file's language, and the draft
  goes as a file comment that links to the lines. The draft says so before
  it is published: "Lines 14055–14056 are not in this pull request's
  changes. This will post as a file comment, without Commit suggestion."
- After an `off_hunk_refused`, the advice looks at the body. For a body
  with a `suggestion`, offer **Make it a code block and publish as a file
  comment** (one undoable edit, then the file comment), not plain "Publish
  as file comment?".
- A publish that sends nothing always says why, in the status line and the
  log.

### 5. Log it

Owner, 2026-11-20: "Make sure that we can see things like these follow-up
questions being asked in the logs and being applied", and "make sure that
the actual content of messages and agent responses don't show up in any
anonymized exports". Content is logged at Verbose only, because it can be
large.

- **Already in [[BPR-2322]]** (`agent.side_chat`, Standard): a question
  asked (started and ended), a proposal asked for and shown, and a Use
  applied or refused, each with the item's kind, the round, the apply
  action (which says where it goes: report finding, draft or reply
  composer), the outcome or the core's refusal, the duration, and the
  lengths in characters (question, answer or proposed text, and before and
  after for a proposal or Use). No words, title, path or key.
- **Standard, added here**, still with no content: Discard, Update the
  draft too applied or refused, Undo and Redo of an applied update, and
  every remaining refusal with its reason; the finding's key and the agent
  on every line, in a form the anonymizer already treats as an identifier.
- **Verbose, added here**: the content itself, the question, the answer,
  the proposed text, the finding's title and its path and lines, on the
  same events, in fields the anonymized export recognises as content.
- **Anonymized export, at any detail**: the content fields are stripped
  (lengths stay). The stored side chat rounds of Change 1 are never part of
  an anonymized export or report bundle.
- A publish refused by the policy before any request writes a
  `review_mutation.failed` with its reason.

### 6. Tests

- Application: a finding's side chat rounds and a used update survive a
  restart of the host. Reopening the report shows the updated comment, the
  chip says how many rounds there are, and the side chat opens with them.
- Qt report: Use replaces the finding's rendered comment (no extra
  paragraph). Undo restores the original rendering and Redo the update, by
  ⌘Z and ⇧⌘Z and by Edit › Undo and Redo.
- Qt side chat: Use on a drafted finding offers Update the draft too.
  Accepting it changes the draft in one undoable edit, and it is refused
  over a draft changed since.
- Core policy: drafting a `suggestion` on lines outside every hunk yields a
  file comment with a fenced code block. A refused off-hunk `suggestion`
  draft is offered the conversion, never the plain file comment.
- Log: a side chat round, a Discard, Update the draft too, Undo and Redo
  each write one Standard event with lengths and no content, and a
  policy-refused publish writes one with its reason. With Verbose on, the
  same events carry their content.
- Export: with Verbose on, a side chat round whose question and answer hold
  distinctive marker strings (and a proposal, title and path that do too)
  is logged, the log is exported anonymized, and no marker appears in the
  export, nor in any stored round an anonymized bundle carries.

## Acceptance

- AC1. A finding's side chat and its used update are still there after the
  app restarts: the chip counts the rounds and the column shows them.
- AC2. Use updates the report's finding in place, rendered like any finding,
  and Undo and Redo take it back and forth.
- AC3. Updating a finding that is already drafted offers to update the
  draft, as one undoable edit. Otherwise the reviewer is told the draft has
  the old text.
- AC4. A finding on lines outside the diff is never drafted as a `suggestion`
  GitHub must refuse. After a refusal, the advice given can succeed.
- AC5. Every side chat question, proposal shown, Use, Discard, Update the
  draft too, Undo, Redo and refusal is a Standard diagnostic event with its
  kind, finding key, round, agent, duration, outcome and lengths, and no
  content; every refused publish is one too. At Verbose the events carry
  the question, answer, proposed text, finding title and path and lines.
- AC6. The tests above, BPR-2322's `qt_item_side_chat` and
  `application_follow_up_public_path`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.
- AC7. No anonymized export, at any detail, holds a side chat's content or
  its stored rounds: the marker test above passes with Verbose on.

## Out of scope

- Whether the agent should report findings outside the diff at all. It was
  right to: the pull request missed a site.
- Seen in the same session, to be confirmed with a Verbose log and carded
  separately:
  - A comparison's historical acquisition timed out after 61 s
    (`mode=complete_closure source=host linked_clone=0`), although the
    linked clone held both commits.
  - Next and previous comment misbehave once they reach the draft.
    Double-clicking the draft in Threads opens the file but not the comment.
    Vertical scroll gestures over the drawer reach the agent pane.
- Reconciliation (2026-11-20): the owner's draft named the follow-up
  window, which [[BPR-2322]] deleted. Changes 1 to 3 now land in the item
  side chat; Changes 4 and 5 and these out-of-scope items are as the owner
  wrote them.


Owner decision, attended review e1af33f949adb4a57c620481ac3cc65a, 2026-12-10: Reject recording side chat words at Verbose. AC5 and AC7 close with lengths only, as the app records today; the privacy statement stands.
