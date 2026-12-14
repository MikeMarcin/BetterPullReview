---
schema: "implement-rfc.card.v1"
id: "BPR-2574"
title: "Push and post replies"
status: "Done"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2572", "BPR-2573", "BPR-2066", "BPR-2112"]
metadata: {"criteria":["AC08","AC09","AC11","AC12","AC16"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0026-push-and-post-replies.md"}
acceptance: [{"criterion":"AC08","outcome":"pass","revision":"e010ef9738f8c35cf78c09a8865442aa65accc41","evidence":{"kind":"command","detail":"The worktree and desktop courses track observed changes through Iterate and exclude reverted and falsely claimed files. A same-size change after consent refused staging."}},{"criterion":"AC09","outcome":"pass","revision":"e010ef9738f8c35cf78c09a8865442aa65accc41","evidence":{"kind":"command","detail":"The response contract and desktop courses cover a refused hook and push, a failed reply, resumption, head drift, a held reply and preserving unrelated staged work."}},{"criterion":"AC11","outcome":"pass","revision":"e010ef9738f8c35cf78c09a8865442aa65accc41","evidence":{"kind":"command","detail":"From Home the composed path took three presses, posted four replies, re-requested one review, resolved nothing and asked no questions with prior grants."}},{"criterion":"AC12","outcome":"pass","revision":"e010ef9738f8c35cf78c09a8865442aa65accc41","evidence":{"kind":"command","detail":"The no-agent course selected only parser.cpp by hand and left staged private.txt untouched with real Git and fixture GitHub."}},{"criterion":"AC16","outcome":"pass","revision":"e010ef9738f8c35cf78c09a8865442aa65accc41","evidence":{"kind":"observation","detail":"Owner accepted proposal and result after Iterate and the Replies view in b99ec5594aa1e9f0f2a4303cd67889cb. Completed publication was accepted in e629a9306d3517d2bc107e158228a843. The additional colour check passed for all four code blocks at 5dc636ca1."}}]
---

# Push and post replies

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC08`, `AC09`, `AC11`, `AC12`, `AC16`.

The result page as the exact plan, and the one press that carries it out: the commit of exactly the files the workflow's runs changed and I did not revert, through the author's own Git with the editable drafted message; the push without force; the observation of the hosted head; each reply not held back, with the commit named on replies to fixed items; ticked resolutions; Re-request review, ticked by default for reviewers who requested changes. A change after the press needs a new press. Failure, resumption and never sending twice as RFC-BPR-0124 defines. The no-agent path through the same press. Builds on Push (BPR-2066) and Publish response (BPR-2112) as amendment A8 changes it. Establish, do not assume: how the files the runs changed are told from my other uncommitted changes when the commit is made. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests with a fixture GitHub and a fixture repository for the order, a refused hook, a refused push, a failed reply and resumption, a moved head, a held-back reply, and other uncommitted changes left untouched. A composed course that counts the presses from Home to a published response. The owner's look (AC16) is an attended review on a frozen tests-on build serving a changes-requested pull request with a matching worktree; it runs the fixture agent.

## Implementation and direct checks on 2026-12-13

Revision `e010ef9738f8c35cf78c09a8865442aa65accc41`. Used `frontend-design:frontend-design` before the Qt work.

- AC08 and AC09. An agent's list alone cannot put a file into the commit.
  The host observes the run's changes. The saved set follows the worktree
  head across Iterate, excludes successful reverts, and starts empty for an
  older record with no observation. The desktop case excluded a file the
  agent falsely claimed and included one it changed without reporting.
  The local Git case changed bytes without changing file length after
  consent. The host refused to stage or commit that plan. An external writer
  could still race Git after the final read.
- AC11. The first test from the Home row caught a missing refresh after
  Implement. With a current evaluation, associated worktree and existing
  grants, three actual button presses, zero questions and no modal window
  led to a changed hosted head, four posted replies, one re-request and no
  resolutions. The initial Git grant for a new draft still applies.
- AC12. With no agent, hand-picked dispositions and a hand-written reply,
  file choices started clear. Explicitly selecting `src/parser.cpp` sent
  only that change. The unrelated staged `private.txt` stayed staged.
  This used real Git, a temporary bare remote and a fixture GitHub host.
  [[BPR-2575]] owns the separate live course.

All twelve checks passed. They cover local changes, the feedback workflow,
fix, result and response in core, then the address, evaluation, fix, result,
response, response contract and cross-window application paths. The
additional workspace and response pair, five integration checks and frozen
launcher tests passed. The refusal and resume cases include the hook, push,
reply, new head and held reply.

## Owner review

AC16's completed publication was accepted under [[BPR-2112]] in
`e629a9306d3517d2bc107e158228a843`. The remaining three decisions cover
the proposal after Iterate, the result after Iterate and the replies view.
Each has its own frozen launcher and criterion. The Fixture agent uses a
temporary repository. All launchers passed their offscreen checks.

Session `b99ec5594aa1e9f0f2a4303cd67889cb` is ready and protected at event 9.
State directory `/Users/jaeger/.attended-review-state/bpr-feedback-rounds-20261213.vAPPGcPj/rounds/state`.
Frozen revision `e010ef9738f8c35cf78c09a8865442aa65accc41`.

## Returned decisions on 2026-12-13

Session `b99ec5594aa1e9f0f2a4303cd67889cb` returned through event 21.
The reviewed revision was `e010ef9738f8c35cf78c09a8865442aa65accc41`.

- Accepted `proposal-iterated` (`f68a6e55-9fe7-468b-ba49-7ca2422106ba`).
- Accepted `response-replies` (`9c2e4bbd-0962-4e97-9173-ede2f85b9f95`).
- Accepted `result-iterated` (`afc0ec25-37a3-43a2-88de-9ba499fe3fbd`).

I verified the decisions against the original fingerprints. The session
released its candidates at event 22 and the host stopped.

The owner also asked for syntax highlighting in the code blocks on the
reply step. Verify that separately from the accepted publication actions.

## Reply code colours on 2026-12-13

The app already requests syntax spans. The sample constructed a separate
window and omitted the highlighter. It now uses the packaged definitions
and the same Markdown syntax host. The offscreen check counted 7, 3, 4
and 7 coloured tokens in the four C++ excerpts, including the held reply.
I checked the render and reran the response and Replies public paths.
Both passed. The owner accepted the publication actions separately.
