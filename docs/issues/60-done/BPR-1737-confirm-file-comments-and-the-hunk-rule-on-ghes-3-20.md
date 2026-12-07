---
schema: "implement-rfc.card.v1"
id: "BPR-1737"
title: "Confirm on GitHub Enterprise Server 3.20 that a file comment is taken and the three-line rule holds"
status: "Done"
rfcs: ["RFC-BPR-0022"]
depends_on: ["BPR-1735"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1737--BPR-1737--b0d2bd329c00.json","kind":"verification","origin":"BPR-1735 (owner decision 2026-10-22): the remaining GHES assumptions of RFC-BPR-0022 amendment r5","related_cards":["BPR-1735","BPR-1716","BPR-1715","BPR-1706"],"needs":"the owner's GitHub Enterprise Server 3.20.8 host; no designated target serves GHES","triage_20261207":{"date":"2026-12-07","disposition":"wont-qualify","reason":"Owner decision: GHES qualification is dropped; GHES product support and code stay.","owner_quote":"GHES runs are never going to be qualified on this public repo so there's no point in waiting for them. We just fix bugs as they are reported."}}
---

# BPR-1737: Confirm on GitHub Enterprise Server 3.20 that a file comment is taken and the three-line rule holds

[[BPR-1735]] rests the off-hunk file comment on two facts measured on
GitHub.com (BPR-Test #116 to #119 and #124) and never observed on the owner's
GitHub Enterprise Server 3.20.8:

1. `POST /repos/{o}/{r}/pulls/{n}/comments` with `subject_type: file`,
   `commit_id` the head and the head's path creates a file comment. GitHub.com
   added it to REST in 2023; GHES 3.20 is newer than that, so it is very likely.
   If GHES refuses it, the refusal is a fully received 4xx: the file child is
   rejected, the draft kept and the reason shown, and nothing is published
   twice.
2. A line comment resolves only within three lines of a change of the merge
   base to the head on its side, as GitHub.com does. If GHES resolves fewer
   lines, a comment the core placed in a hunk is refused (a review is refused
   whole and settled by BPR-1715; a single comment is rejected and kept); if it
   resolves more, a placeable line goes as a file comment, which is honest.

## Acceptance

- AC1: On the owner's GHES 3.20 host, the BPR-1735 build publishes a held
  off-hunk comment of a review as a file comment, and GitHub's answer has
  `subject_type: file`.
- AC2: On the same host a line comment three lines from a change is taken and
  one four lines away is refused with 422, as on GitHub.com.

Only the owner can reach that host. The owner's own course on the new build
(the review refused on 2026-10-21: publish its held comment as a file comment,
then submit the other eight) answers AC1; the diagnostics export of that run
records the file child's status class.

## Owner probe — 2026-11-09

AC2 is answered by the owner-supplied probe imported with [[BPR-1979]]. On
GitHub Enterprise Server **3.20.8**, the owner created pending reviews at the
pull request's exact head, deleted each immediately, and submitted none. If
`L` is the hunk's first changed line, `L` and `L-3` returned 200; `L-4` and
`L-13` returned 422. Both refusals said that the review-thread line must be
part of the diff and the diff hunk cannot be blank. The response reported
`X-GitHub-Enterprise-Version: 3.20.8`.

This is the owner's observed REST pending-line boundary, not a newly executed
agent course. It grants no broader off-hunk capability. **AC1 remains open:**
file-comment creation was not probed, because it cannot be staged as a private
pending item on that route. The card remains Backlog and no GHES file-comment
or application-build acceptance is inferred.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. AC1 (a file comment on GHES 3.20) has not been probed and needs the owner's GHES.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closed: GHES qualification dropped by the owner (2026-12-07)

The owner, 2026-12-07: "GHES runs are never going to be qualified on this public repo so there's no point in waiting for them. We just fix bugs as they are reported."

This card closes in Done without being delivered: its remaining work is a
GHES qualification run that will not happen, and nothing here passed. No
criterion is marked passing and no evidence is inferred. GHES product support
and its code stay as they are; a GHES defect reported later gets its own
card and is fixed like any other bug.

AC2 stays answered by the owner's 2026-11-09 probe (above). AC1, a file comment on GHES 3.20, is dropped unprobed. [RFC-BPR-0022](../../rfcs/RFC-BPR-0022-semantic-source-line-comments-off-hunk-publication.md#owner-amendment-r5-measured-placement-evidence-2026-10-22) records the drop under amendment r5.
