---
schema: "implement-rfc.card.v1"
id: "BPR-1732"
title: "A converted suggestion can always become a file comment"
status: "Done"
rfcs: []
depends_on: ["BPR-1716"]
priority: "P3"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1726--BPR-1733--4ee9bc97752e.json","origin":"RFC-BPR-0090 adoption, 2026-10-21 (owner answers in session e5387830d18edd8d541b96e47ecbd9cb)","related_cards":["BPR-1723"],"frontend_design":"frontend-design:frontend-design loaded for RFC-BPR-0090's design frames v2","triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"Its dependency BPR-1716 is Done."},"frontend_design_20261128":"frontend-design:frontend-design loaded before the Convert and notice wording"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"025d17767f824304841e964c96cd3a3d0a7ee1a5","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_filtered_comment|core_review_pending|core_review_round_trip|application_comment_range_draft_store|application_review_mutation_application_host|github_review_comment_permalink|qt_workbench_line_draft|qt_review_submission_editor_scale_(100|125|200)|application_commit_filter_public_path|application_review_submission_composition_public_path|application_review_round_trip_composition_contract)$'","detail":"Fixture, shipped composition, offscreen (commit-filter-comment-v1, C3 hidden): a draft on C1's line 5, which a line comment would put outdated on C1, is converted; the editor then says 'This is a file comment now. Publish adds it on the file, linking to line 5 of commit 4613350.', and Publish writes one file comment at the head (commit_id C3, no line) whose body starts with the permalink to C1's src/notes.txt#L5, with no line comment on C1. Host: a converted line that would go to the head, on C1, or nowhere, and one on the Whole PR diff inside a hunk, all bind as the direct file comment (unresolvable_line) at the head; a range, a commit outside the chain and Start a review are refused. Storage: Convert of a pending draft stores version 5, takes it out of the review in one revision, and after a restart the draft is still a file comment whose proposal carries the subject; earlier records read as line comments. Negative control: with the host's file-subject branch disabled, the composed course and the host test fail. macOS; Windows and Linux unmeasured."}}]
---

# BPR-1732: A converted suggestion can always become a file comment

## Origin

RFC-BPR-0090's Q3 (owner, 2026-10-21): "Mark it and give the option to convert
it to a file comment say on the finalize review page or on the comment
itself?" Convert rewrites a suggestion GitHub cannot apply as text at the same
lines. Where the line is one GitHub resolves on no commit, that text is
BPR-1706's file comment. Where GitHub resolves it on a filtered diff's earlier
commit, the text is published there and GitHub shows it outdated, because a
draft carries no durable "file comment" subject that would make it a file
comment instead.

## Proposal

Give a draft a durable file-comment subject, set only by the reviewer's
Convert, so the host publishes it as RFC-BPR-0022's file comment with a
permalink to its lines wherever it is. This is BPR-1716's AC2 generalised
to ranges and earlier commits; it touches the draft record, the SQLite codec
and the GitHub file-comment path, so it is its own card.

## Acceptance criteria

- AC1: After Convert, the comment is published as a file comment with a
  permalink to its lines on every placement, and survives a restart.

## Triage, 2026-10-26

[[BPR-1716]] is Done, so the card moves to Ready.
It still needs frontend-design for any visible Convert wording.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix commit since it was filed.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Validity check, 2026-11-28

Still valid on main `910ed8636`. `workbench_window::suggestion_hold` offers
"Convert to a comment on `<commit>`" for `changed_after_commit`, and
`convert_suggestion_to_text` only rewrites the body: `review_comment_draft`
has no subject field, so the mutation host places the converted text by
`place_filtered_comment` on the diff's earlier commit, where GitHub shows it
outdated. Only `file_comment` placements (BPR-1706) become file comments.

## Change, 2026-11-28

- **Core.** `review_comment_draft::FileSubject`, set only by an edit carrying
  `revisioned_review_draft_command::ToFileSubject` (Convert's) and never
  cleared. The same revision takes the draft out of a review it was pending
  in; the core refuses the subject on a range or a reply (`invalid_range`) and
  on a draft a submitted review holds, and refuses a pending mark or a range
  on a file comment afterwards (`valid_file_subject`). `propose_publication`
  carries it. `place_file_subject_comment` makes any line placement (head,
  earlier commit, file comment, unread lines) a `file_comment` with reason
  `file_subject` naming the line at the diff's own commit; a diff outside the
  pull request stays refused.
- **Storage.** A private draft record with the subject is version 5: version
  4's optional range, mark and place, then the subject. Versions 1 to 4 keep
  their bytes and read as line comments; a version 5 record without the
  subject, or with a range, a mark or a reply, is refused as corrupt.
- **Host.** A `FileSubject` proposal skips the off-hunk route and is placed by
  `place_file_subject_comment`, so it is bound `unresolvable_line` at the
  head and the provider takes BPR-1706's direct file-comment path, journal,
  reconciliation and replay unchanged. `comment_destination` refuses it.
- **Composition and Qt.** The window presents the core's file-subject
  placement for the shown converted draft (filtered and Whole PR); the
  drawer says "This is a file comment now. Publish adds it on the file,
  linking to line n of commit `<short>`." Both Convert buttons read
  "Convert to file comment"; Start a review says a file comment is published
  on its own. `review_draft_editor::convert_to_file_comment` sends the words
  and the subject in one edit.
- **Composition contract.** The production manifest digest is resealed with
  a note.

## Scope notes

- A held suggestion is always one line (a range is refused on a diff whose
  right side is not the head, and a range outside GitHub's diff at the head
  has no Convert), so the subject is one line's. A range file comment would
  need a range permalink and its reconciliation; no gesture produces one.
- No live BPR-Test run: the wire request is exactly BPR-1706's measured file
  comment at the head with a permalink to an earlier commit's line (BPR-Test
  #121), so no owner rate limit was spent.
- Gates at `025d17767` (rebased onto main `a34a84961`): `coding-format-check` passed (clang-format 22.1.8);
  `coding-tidy` reports one violation, in
  `tests/end_to_end/composed_drawer_fit_public_path.cpp:1723`
  (`bugprone-suspicious-stringview-data-usage`), a file this card does not
  touch, as it stands on main since `c76744229`; every unit this card changed
  is clean. `verify_documentation.py` passed.
