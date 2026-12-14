# Address review feedback v1: live import

Imported 2026-11-11 at the owner's request, relayed by the authoring
session: "/author-rfc a pack for this and message the other session to add
it to it's work". This is an import, not a mandate to implement: every card
is Backlog and no milestone is started. RFC_BASE_SHA:
`91cce126bf211865298f58c79ba86e09bc2b077a`. Imported on lane
`claude/v0-5-0-prerelease-targets-52265d`, which holds the RFCs this pack
extends (RFC-BPR-0098, 0108 to 0115), and mirrored to `main`. The authored
branch `claude/address-review-feedback-v1` (`b1e5e6fdb`, the pack folder
only) was merged into the lane first (`881778d5b`). The original pack bytes
are kept under [address-review-feedback-v1](address-review-feedback-v1/README.md)
with their provisional IDs.

## Mapping

| Draft | Live |
|---|---|
| RFC-DRAFT-0001 | [RFC-BPR-0122](../RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md) |
| RFC-DRAFT-0002 | [RFC-BPR-0123](../RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md) |
| RFC-DRAFT-0003 | [RFC-BPR-0124](../RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md) |
| DRAFT-0001 | [BPR-2105](../../issues/60-done/BPR-2105-address-feedback-and-the-pull-request-association.md) |
| DRAFT-0002 | [BPR-2106](../../issues/60-done/BPR-2106-feedback-items-placement-and-dispositions.md) |
| DRAFT-0003 | [BPR-2107](../../issues/60-done/BPR-2107-close-rfc-0122.md) (closeout) |
| DRAFT-0004 | [BPR-2108](../../issues/60-done/BPR-2108-evaluate-feedback.md) |
| DRAFT-0005 | [BPR-2109](../../issues/60-done/BPR-2109-fix-accepted-items-in-one-run.md) |
| DRAFT-0006 | [BPR-2110](../../issues/60-done/BPR-2110-draft-replies-and-the-commit-reference-check.md) |
| DRAFT-0007 | [BPR-2111](../../issues/40-parked/BPR-2111-close-rfc-0123.md) (closeout) |
| DRAFT-0008 | [BPR-2112](../../issues/60-done/BPR-2112-publish-response-in-order.md) |
| DRAFT-0009 | [BPR-2113](../../issues/30-in-progress/BPR-2113-home-reads-waiting-after-a-response.md) |
| DRAFT-0010 | [BPR-2114](../../issues/10-backlog/BPR-2114-close-rfc-0124.md) (closeout) |

The machine map is [address-review-feedback-v1.id-map.json](address-review-feedback-v1.id-map.json)
and [the plan's source record](../plans/address-review-feedback-v1/source.json).
Card IDs were allocated on `main` by `scripts/allocate_issue_id.py` in the
main checkout (counter BPR-2105 to BPR-2115), receipt
`docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json`, committed
there at once (`42fba4488`, together with BPR-2115 for the lane's session
naming card) and verified on `main` right after: only the two receipts and
the counter, no card or reservation in BPR-2105..2115 before. The lane took
main's counter and receipts (`91cce126b`). RFC numbers have no counter:
0122 to 0124 were free on every local and remote branch at import (highest
seen RFC-BPR-0121).

Closeout cards take the board's required name and title
(`BPR-NNNN-close-rfc-NNNN`, "Verify and close RFC-BPR-NNNN"); the draft
title is kept in card metadata as `draft_title`. Each closeout carries a
pending checklist with every canonical criterion. RFC acceptance sections are
renamed "Acceptance criteria" for the documentation gate; their text is
unchanged. Links and IDs in the live RFCs and cards are rewritten to live
paths; the retained pack keeps the draft ones.

## Lanes and plan

All ten cards are Backlog. The authored three-milestone grouping
(`feedback-items`, then `agent-feedback-work` and `publish-response`, each
independent of the other) is adopted without scope or exit changes under
[plans/address-review-feedback-v1](../plans/address-review-feedback-v1/MILESTONES.md)
(`milestone_plan.py adopt`). Every milestone waits on adopted work that is
not yet built: BPR-2021 and BPR-2030 (local draft shell and association),
BPR-2026 (local-draft sessions), BPR-2068 (change runs) and BPR-2066
(push).

## Amendments to adopted RFCs

The pack's [proposed amendments](address-review-feedback-v1/AMENDMENTS.md)
change one rule of RFC-BPR-0098 (A1, next move Waiting for a
changes-requested pull request once the reviewers have been asked again)
and extend RFC-BPR-0107, 0108, 0114 and 0115 without changing what they
require. None is applied at import, and no live RFC text outside the three
new RFCs changed. Each owning milestone reconciles its own; A1 belongs to
BPR-2113 and the `publish-response` exit "RFC-BPR-0098's live text is
reconciled with that change".

## Decisions carried

D01 and D02 of the pack's [decision record](address-review-feedback-v1/DECISIONS.md)
are the owner's. P01 through P09 were proposals at import. P03,
P07 and P08 were shown to the owner as defaults before the pack was
requested, without comment. The pack was not reviewed or grilled before
import.

On 2026-12-13 the owner adopted P09 in a separate decision on [[BPR-2113]].
RFC-BPR-0098 now gives Waiting priority when every standing request for
changes has a later review request for that person and no conversation
needs the author's reply.

## Drift

The pack inspected lane `b68e572fea0dac33c2164fdf2eea2be8e1fa8eb0`. Between
it and the baseline the lane changed RFC-BPR-0104's agent launch (the pull
request's own agent settings never load, `059e191fb`), its ledger and
amendment, RFC-BPR-0100's ledger, BPR-1995/1996 records, the counter and
reservations. None of it touches what the pack's RFCs read (Home's next
move, local drafts, publication, prompts).

## Exclusions

No credentials, logs, screenshots or build output were imported. Adoption is
not implementation acceptance.

## Amendment A8 (2026-12-07)

The [babysit-pr-v1 import](babysit-pr-v1.LIVE_IMPORT.md#amendment-a8)
published amendment A8 of that pack's
[proposed amendments](babysit-pr-v1/AMENDMENTS.md#a8-address-feedback-becomes-a-workflow-of-three-decisions)
to RFC-BPR-0122, 0123 and 0124 and to this plan, after the owner accepted
P21, P22 and P24 to P27 on 2026-12-07, one question each. Addressing
feedback becomes a workflow of three decisions defined by
[RFC-BPR-0145](../RFC-BPR-0145-addressing-feedback-is-three-decisions.md);
the operations this plan builds stay as tools inside its stages.

The plan amendment changes requirements, so it is explicit, not a
compatible refinement. `milestone_plan.py check-amendment` (reason
"Amendment A8 (RFC-BPR-0145): Address feedback is a workflow of three
decisions; changes exits of all three milestones") reported
`amendment-checked`, fingerprint
`sha256:fa5e7b314cf46d4633ab7d3b1b9e9c510051fc3083a40ac9ef8b253af4103db7` to
`sha256:79d2b4af8b739b3a1147ee16c07829a03fb4bbfca5fda7caace603f623dd2eb7`,
affected milestones `feedback-items`, `agent-feedback-work` and
`publish-response`. Every earlier exit and obligation is kept; added:

- `feedback-items`: a failed required check on the head is an item with Fix
  and Not from this change and no reply, and Address feedback opens the
  workflow at its stage, starting Evaluate feedback only when none is
  current and an agent is set up.
- `agent-feedback-work`: evaluation can take a further read-only turn from
  the author's words, and replies are drafted before any commit exists.
- `publish-response`: the one press commits exactly the files the
  workflow's runs changed and the author did not revert, through the
  author's own Git, before the push; Re-request review is ticked by
  default for reviewers who requested changes and a held-back reply is not
  posted; the three RFCs carry A8. Its boundary no longer says "No commit".

No card of this plan was claimed or in progress when it was published:
BPR-2105 is Done and stands, BPR-2106 to BPR-2114 are Backlog. BPR-2107 now
also waits on BPR-2571 and BPR-2114 on BPR-2574, where their amended
criteria are built.
