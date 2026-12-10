---
schema: "implement-rfc.card.v1"
id: "BPR-2560"
title: "Verify and close RFC-BPR-0140"
status: "In Progress"
rfcs: ["RFC-BPR-0140"]
depends_on: ["BPR-2558", "BPR-2559"]
closeout_for: ["RFC-BPR-0140"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0010-close-uninteresting-updates.md","draft_title":"Close uninteresting updates"}
---

# BPR-2560: Verify and close RFC-BPR-0140

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0140](../../rfcs/RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for uninteresting updates, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A4, A5).

## Intended verification

Judge every criterion on the composed application, and once on `MikeMarcin/BPR-Test`: a pull request reviewed by the owner's account, into which the test account merges the base, then pushes one real change.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A reviewed pull request offers Babysit and one I neither authored nor reviewed does not; with the setting on, submitting a review starts babysitting that pull request; with it off, it does not. | Pending | Pending | Not implemented |
| **AC02:** For an update that only merges the base, a file the base also touched and whose removed and added lines are unchanged is uninteresting, and a file whose change differs by one line is interesting; the same inputs give the same answer with no clock, request or Qt. | Pending | Pending | Not implemented |
| **AC03:** A whitespace-only edit is uninteresting under a whitespace setting that ignores it and interesting under exact comparison; a file set aside as generated, an Excluded file and a file no longer in the pull request are uninteresting. | Pending | Pending | Not implemented |
| **AC04:** When the returning point's material cannot be read, or the update changes more than 300 files, every file is interesting and nothing is marked Seen. | Pending | Pending | Not implemented |
| **AC05:** An uninteresting file keeps its read state and Accepted on the new material with an origin naming babysitting and the reason; Show as new returns it to unread and unaccepted; and an interesting file is reopened as today. | Pending | Pending | Not implemented |
| **AC06:** With every changed file uninteresting, the new head is marked Seen without a press, the row leaves Needs me and says the Seen was automatic and why, no comment is marked read, and Show as new returns the row to Needs me. | Pending | Pending | Not implemented |
| **AC07:** With some files interesting the row is in Needs me and states how many are new, and the opened review shows exactly those as unread without any file having been presented first. | Pending | Pending | Not implemented |
| **AC08:** With my approval dismissed or my review requested again, the row stays in Needs me although every file is uninteresting; nothing is submitted to GitHub on any path of this RFC; and a pull request that is not babysat is reopened file by file exactly as before. | Pending | Pending | Not implemented |
| **AC09:** On a frozen build serving a reviewed, babysat pull request whose update merges the base and changes one file, the owner accepts the row, the carried files' origin and Show as new. | Pending | Pending | Not implemented |
