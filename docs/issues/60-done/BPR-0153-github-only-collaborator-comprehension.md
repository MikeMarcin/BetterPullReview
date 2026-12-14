---
schema: "implement-rfc.card.v1"
id: "BPR-0153"
title: "Confirm a GitHub-only collaborator understands a published defect"
status: "Done"
rfcs: []
depends_on: ["BPR-0149","BPR-0142"]
metadata: {"original_parked_on":"awaiting-owner-verdict","origin_rfc":"RFC-BPR-0009","mandate_revision":"r4","disposition":"Standalone follow-up closed by explicit owner acceptance of real-world use on 2026-12-13. The scripted check was superseded.","owner_answers":{"2026-10-09":{"bpr0153-reader":"not now","source":"wizard bpr-owner-inputs-20261009-v001, session 10567d12-3a30-44d5-ab84-ebbd3af1b500, revision 1"},"2026-12-13":{"source":"direct owner response","decision":"Yes, accept the real-world experience and close BPR-0153"}},"milestone_plan":{"id":"bpr-0153-github-only-collaboration","path":"docs/rfcs/plans/bpr-0153-github-only-collaboration/milestone-plan.json"}}
acceptance: [{"criterion":"Owner accepts real-world GitHub-only collaboration as sufficient for this standalone follow-up","outcome":"pass","revision":"58a3caa5d96bc108fb3d45e1dd35f37352265977","evidence":{"kind":"observation","detail":"On 2026-12-13 the owner reported successful use of BPR-authored pull requests including tours by several GitHub-only collaborators. The owner explicitly replaced the scripted defect and reply procedure and accepted closure. Both direct statements are preserved on the card. No specimen thread or independent reply trace is claimed."}}]
---

# Confirm a GitHub-only collaborator understands a published defect

## Owner acceptance on 2026-12-13

The owner reported actual collaboration on pull requests authored
with BetterPullReview.

> FYI several people with github only have used my PRs authored with BPR including tours and it's been fine

Asked whether this experience should replace the scripted defect and
reply check, the owner answered directly.

> Yes, accept the real-world experience and close BPR-0153

That decision satisfies the amended criterion for this standalone card.
The original exercise below was superseded. It did not supply a specimen
thread, a reader's interpretation or a reply traced back into the workbench.
No one was contacted and no private pull request was collected.
The RFC-0009 closeout scope and the separate checks on [[BPR-1222]]
are unchanged.

## Historical requirements and decisions

### Owner-deferred follow-up — 2026-09-21

Owner amendment r4 transfers this unobserved acceptance out of RFC-BPR-0009's
terminal scope. This card remains Parked for human review with the same ID,
path, dependencies and pending evidence. The
[amended RFC](../../rfcs/RFC-BPR-0009-defect-fix-verification-workflow.md#owner-amendment-r4--2026-09-21)
and [ledger](../../verification/RFC-BPR-0009.md#owner-amended-closeout-r4--2026-09-21)
retain its origin and discovery path. The amendment is not a collaborator
verdict, a publication result or a claim that the prose is sufficient.

Next: the owner identifies the unfamiliar collaborator, concrete defect and
disposable PR. Prepare the exact publication/reply course and attended packet
only after those inputs and bounded authority exist. No new token request,
GitHub action or contact with another person is authorized by this transfer.

RFC-BPR-0009's original acceptance requires that a collaborator who has never
used BetterPullReview can understand and respond to every published defect. That is a claim about
whether prose is *sufficient*, and no fixture can settle it: the fixture
contains the words this tool wrote, and the question is whether a person who
lacks all local context can act on them.

### Exactly what is missing

1. A concrete defect and disposable PR on which to publish it. BPR-0142 is
   Done, but its round-trip comment names BetterPullReview and is not a defect
   report suitable for this comprehension check. Existing MikeMarcin sign-in
   is retained; no new token request is needed.
2. **A person who has not used this tool**, reading the thread as an ordinary
   GitHub collaborator. The owner must identify that collaborator; an agent
   cannot supply their interpretation or acceptance.
3. A concrete publication/reply course after those inputs are known. Earlier
   source-comment/reply authority does not authorize a new defect publication
   or contacting another person.

### What must not be done instead

Do not answer this by reading the prose yourself. You know what severity and
category the defect carries and what the local lifecycle means, and you cannot
un-know it to judge whether the comment stands alone.

Do not answer it by adding a marker, footer, or legend to the published
comment. The RFC's non-goals forbid hidden BetterPullReview metadata, and a
comment that needs a legend has already failed this criterion.

### Required direct evidence

- A defect is published, and the thread is reproduced here in full as it
  appears to a collaborator.
- That collaborator states what corrective work is being asked for, without
  being told the local severity or category.
- They reply, and the reply returns to the workbench as an ordinary reply.
- Nothing in the published prose refers to BetterPullReview.

### Parked checkpoint — 2026-09-05

Both implementation dependencies are Done. The remaining evidence needs the
collaborator and defect/target above, so this card is parked awaiting the owner.
No result is inferred from the owner's earlier visual approval of BPR-0142.
Prepare the exact prose and attended packet once the target and collaborator
are identified, then collect their ordinary-GitHub interpretation and reply.

Standing owner CI constraint: do not dispatch Actions, push, or incur paid CI.
Before any future GitHub mutation, inspect the target's workflow triggers and
do not execute a test action that would trigger Actions. No mutation or message
to another person was performed while preparing this checkpoint.

### Owner session prepared, 2026-10-09 (main, Mac)

The owner question (who is the collaborator who has never used BetterPullReview) is the first step of wizard `bpr-owner-inputs-20261009-v001` (session `10567d12-3a30-44d5-ab84-ebbd3af1b500`, state `/Users/jaeger/.mask/wizard/bpr-owner-inputs-20261009-v001`). The answer is a GitHub login or 'not now'. Nothing is published and nobody is contacted until the owner has named them and the defect comment is prepared.

### Owner answer, 2026-10-09: not now

The owner answered the wizard's first step (`bpr0153-reader`, session
`10567d12-3a30-44d5-ab84-ebbd3af1b500`, event revision 1, actor human) with,
verbatim:

> not now

The card is owner-deferred and stays Parked on `human-review` with its
dependencies and pending evidence unchanged. No collaborator is named, so no
defect comment was prepared or published and nobody was contacted. Do not
ask again in an attended queue; prepare the packet only when the owner names
a reader.

### Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Owner-deferred ('not now', 2026-10-09). Do not ask again until the owner names a reader.
This is a read-only tracker audit: it changes no status, folder or metadata.
