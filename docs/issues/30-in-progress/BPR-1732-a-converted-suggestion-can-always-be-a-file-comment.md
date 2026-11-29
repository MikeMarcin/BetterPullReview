---
schema: "implement-rfc.card.v1"
id: "BPR-1732"
title: "A converted suggestion can always become a file comment"
status: "In Progress"
rfcs: []
depends_on: ["BPR-1716"]
priority: "P3"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1726--BPR-1733--4ee9bc97752e.json","origin":"RFC-BPR-0090 adoption, 2026-10-21 (owner answers in session e5387830d18edd8d541b96e47ecbd9cb)","related_cards":["BPR-1723"],"frontend_design":"frontend-design:frontend-design loaded for RFC-BPR-0090's design frames v2","triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"Its dependency BPR-1716 is Done."}}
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
