---
schema: "implement-rfc.card.v1"
id: "BPR-2113"
title: "Home reads Waiting after a response"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: ["BPR-2112"]
metadata: {"criteria":["AC07"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0009-home-reads-waiting-after-a-response.md"}
acceptance: [{"criterion":"AC07","outcome":"pass","revision":"ba013ab7cd281a14967b1e07f0170750855b9ee3","evidence":{"kind":"command","detail":"Eight checks passed including core_home_next_move, github_paged_read, application_home_next_move_public_path and both Waiting public paths. Home names the reviewers, requires a strictly later individual request for each and gives an outstanding thread precedence. Owner adopted P09 in decision f5924261-0fb3-4a99-a647-c8189bf6a178."}}]
---

# Home reads Waiting after a response

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0124](../../rfcs/RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md), criteria `AC07`.

The one change to RFC-BPR-0098's next move: a changes-requested pull request reads Waiting when every reviewer who requested changes has been asked again since their review and no conversation awaits the author; the row's sentence; and the bounded facts Home needs to decide it. Reconciles RFC-BPR-0098's live text under the pack's amendment.

## Intended verification

Core tests in the shape of `core_review_queue_attention`: asked again, asked before the review, one of two reviewers asked, and a conversation still awaiting the author.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Ask before building

This card builds P09 of the pack's
[decision record](../../rfcs/assets/address-review-feedback-v1/DECISIONS.md#decisions),
which changes an adopted rule of RFC-BPR-0098 (amendment A1 in
[AMENDMENTS.md](../../rfcs/assets/address-review-feedback-v1/AMENDMENTS.md)).
The owner has not seen it. Put it to the owner as an Accept or Reject
question before the card is readied; the import did not apply the amendment.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Stands. Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Decision pending, 2026-12-13

The earlier publication review covered the plan, completion and refused
push. It did not decide P09. A local prototype was tested prematurely and
set aside outside the checkout. The adopted Home rule is unchanged.
The separate Accept or Reject decision on P09 is ready in session
`bdc52da759d481d39e93843a3a8ad85d`, at
`/Users/jaeger/.attended-review-state/bpr-home-rule-20261213.anyderpk/state`.
No implementation or acceptance credit until the decision returns.

## Returned decisions on 2026-12-13

Session `bdc52da759d481d39e93843a3a8ad85d` returned through event 6.
The reviewed revision was `5028718258411facca974deaa03e7747b83326b1`.

- Accepted `after-request` (`f5924261-0fb3-4a99-a647-c8189bf6a178`).

I verified the decisions against the original fingerprints. The session
released its candidates at event 7 and the host stopped.

The owner adopted P09. Apply the rule to individual reviewers whose
latest changes request predates a new request for their review. A thread
that still needs an answer takes precedence.

## Verification after adoption

The authored Home query reads up to 50 dated requests alongside the
threads. Home requires a strictly later request for each reviewer with a
standing request for changes. A missing date, a tie, a request for a
team, incomplete facts or an outstanding conversation cannot establish
Waiting. A fresh read decides the row without local publication history.

The eight tests for Home, the queue, feedback, the GitHub reader and
the Qt row passed. They include the named sentence, a second reviewer,
an earlier request and a reply still owed. Both native and CLI waiting
paths passed. The five composition, boundaries, waits and isolation
checks passed, as did the documentation gate.
