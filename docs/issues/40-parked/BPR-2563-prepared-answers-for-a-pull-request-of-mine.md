---
schema: "implement-rfc.card.v1"
id: "BPR-2563"
title: "Prepared answers for a pull request of mine"
status: "Parked"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2561", "BPR-2565", "BPR-2080", "BPR-2108"]
metadata: {"criteria":["AC04","AC08","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0013-prepared-answers-for-a-pull-request-of-mine.md"}
parked_on: "human-review"
---

# Prepared answers for a pull request of mine

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`, `AC11`, `AC12`.

Why the check failed and Evaluate feedback as preparation runs: started only for a failure that is raised and for a round that has ended on a pull request with an associated local draft; the held raise of at most 3 minutes and the closed set of words a notification may carry; proposals waiting unaccepted on their items; and the tool-free question required by the December 10 amendment. Needs RFC-BPR-0119's check question (BPR-2080) and RFC-BPR-0123's Evaluate feedback (BPR-2108) built first; until then this card stays in Backlog. The use of check tools by a run nobody is present for is put to the owner first (P19).

## Intended verification

Host and Qt tests with the fixture agent: a quiet failure starts nothing, a pull request with no local draft gets no evaluation, a late answer appears after its raise. The launch of a prepared check question without tools or MCP. The owner's look (AC12) is an attended review on a frozen tests-on build; it never runs an installed agent.

## Owner decision P19 (2026-12-07)

Accepted, asked as its own question: one Check tools list serves the pressed and the prepared check question, and naming a tool is the owner's statement that it is safe unattended ([import record](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#owner-answers)). This card's use of check tools no longer waits on the owner; it still waits on BPR-2080 and BPR-2108.

## Check tools withdrawn (2026-12-10, [[BPR-2606]])

The owner removed check tools (RFC-BPR-0143 is superseded; RFC-BPR-0141 AC11 is amended). A prepared Why the check failed launches with no tools at all, Babysitting options… names none, and the check-tools parts of the scope and verification above no longer apply.
## Implementation and verification on 2026-12-13

Revision `89eb57504b084190b5fc62e34b16021563c09ed4` uses the same failure material
and the same quoted feedback brief as the corresponding press. A check
waits from the time the host observed the raise. The deadline includes a
wait behind a user run. A late answer stays in the pull request. The
tool-free launch requires a qualified writing protocol. There is no
fallback to an agent with tools.

The profile remembers which candidate and item revisions the agent
read in babysitting store version 7. The draft receives a preview only.
A new candidate, a different association or a newer evaluation supersedes
it. An ambiguous association starts nothing. Accepting a disposition and
discarding the remaining proposals leaves the accepted decision intact.

- AC04 and AC08 passed. The provider fixture changed a passing baseline
  to a failing build-linux on the real timer. The captured notification
  contained only the failure, a fixed verdict and the repository. Host
  tests covered the three-minute deadline, queueing, failure, cancellation,
  stale results, quiet checks, the end of a round and an absent or late
  association.
- AC11 passed with the Fixture agent. A single raised check without tools,
  an outside build whose log was unavailable and an associated draft ran
  through the desktop composition. The first integration pass lost the
  reviewed preparation process to signal 9 during a concurrent relink.
  The next 20 checks passed after linking. The reviewed preparation course
  also passed separately. The three architecture and composition checks,
  nine core-only tests, launcher tests and documentation gate passed.
- The final prompt explicitly states the limit on external builds. The
  check, reviewed preparation and host tests passed on that change. The
  frozen launchers checked both surfaces offscreen, including acceptance
  of one proposal followed by discard.

## Owner review

The first-Babysit statement was accepted on [[BPR-2561]]. AC12 still
needs the notification wording, prepared explanation and Feedback proposals.
Session `50802095f1b8aafd9d4aaf695dcd9b68` at
`/Users/jaeger/.attended-review-state/bpr-prepared-20261213.GwEdMo6o/preparation/state` has three ready,
protected candidates at event 9. Each uses only the frozen Fixture agent.
