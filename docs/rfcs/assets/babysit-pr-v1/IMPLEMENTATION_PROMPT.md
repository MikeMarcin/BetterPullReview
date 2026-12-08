# Implement this pack

Import this pack, then implement only subsequently authorized scope from the
eight RFCs listed in the [overview](README.md), using the
[authored milestone plan](milestone-plan.json). Its
[milestone view](MILESTONES.md) is generated; do not edit it independently.
The pack is a draft with provisional IDs: allocate live RFC and card IDs,
write the live RFCs and Backlog cards, adopt the plan and record the import
through implement-rfc before product work.

Read the consumer instructions, the [decision record](DECISIONS.md), the
owner's [source notes](SOURCE_NOTES.md), the [glossary](GLOSSARY.md) and the
[proposed amendments](AMENDMENTS.md). Reconcile live source drift against
the inspected revisions on `main`: `9054d41629d9adf489dcc04a8e2904d8cebe9ce7`,
and `1469e64e152b56018158513599ce24921b7406b2` for RFC-DRAFT-0008 and
amendment A8. The proposed cards are in [cards/](cards/).

Eleven rows of the decision record are the owner's (D01 to D11). The rest
are proposals (P01 to P28) whose texts the owner has not seen. RFC-DRAFT-0005
is Deferred by the owner: import it as Deferred, with no cards and in no
milestone. Before building, put this to the owner as its own question:

- **P19**, before DRAFT-0013: that the check tools the owner names may be
  used by a run that starts with nobody present.

RFC-DRAFT-0008 is not a babysitting RFC. It proposes an amendment (A8) to
the adopted RFC-BPR-0122, 0123 and 0124 and to their plan
`address-review-feedback-v1`, whose cards BPR-2106 to BPR-2114 are in
Backlog. Publish that amendment, with the owner's confirmation of P21, P22
and P24 to P27, before claiming any of those cards or any card of
`address-feedback`; it changes exits, so it is an explicit plan amendment.
Whether DRAFT-0023 to DRAFT-0026 become cards of their own or are folded
into the amended BPR cards is decided at import.

`watch-and-raise` needs no answer and comes first. `mechanical-acts` and
`uninteresting-updates` both follow it and are independent of each other.
`check-tools` depends on none of them but changes how RFC-BPR-0119's
question is launched, so it is built with or after BPR-2080.
`prepared-answers` follows `uninteresting-updates` and `check-tools`, and
its card for a pull request of mine also waits on BPR-2080 and BPR-2108,
which are not built. `one-write-buttons` follows `mechanical-acts`.
`address-feedback` depends on no milestone of this pack and may be built
first; it stands on operations that are not built yet: change runs
(BPR-2068), Push (BPR-2066), feedback items (BPR-2106), evaluation, the fix
run and reply drafts (BPR-2108 to BPR-2110) and Publish response
(BPR-2112). Its first card is a design round the owner judges.
`raise-to-decision` follows `one-write-buttons`, `prepared-answers` and
`address-feedback`.

Establish, do not assume: which fields say a check is required for a
pull request, and the cheapest read of the base head's checks; which
provider request reruns a check's failed jobs and how permission to use it
is read; whether a repository's rule to dismiss approvals on push can be
read by the signed-in account; whether the row's Seen can be separated from
the comments' read marks; which agents report a cost; and how each agent's
launch is limited to named servers or tools of its own configuration
without BPR reading their definitions, including through the owner's
launcher wrapper, which can drop or replace arguments; whether an
evaluation can take a further turn, or Iterate… must brief a fresh run
with the last proposal and my words; and how the files a workflow's runs
changed are told from my other uncommitted changes when the commit is
made.

Load frontend-design before any Qt surface work and say so in the report.
Use offscreen verification and frozen builds; never the owner's live
desktop. Every look runs the fixture agent, never an installed one. Live
GitHub goes only to `MikeMarcin/BPR-Test`, with the test account as the
other party, checking `X-RateLimit-Remaining` before and during, and
without changing that repository's settings.
