---
schema: "implement-rfc.card.v1"
id: "BPR-2568"
title: "A raise hands the response to Address feedback"
status: "Done"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2563", "BPR-2567", "BPR-2574"]
metadata: {"criteria":["AC04","AC05","AC06","AC07","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0020-a-raise-hands-the-response-to-address-feedback.md"}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Status and Home open the right proposal or result. Fix the failure reaches feedback. Open the conflict highlights the local merge control without invoking it. The application courses counted no new GitHub mutation."}},{"criterion":"AC05","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Core and host tests distinguish a viewed pull request from an unattended one. The desktop course opened the raised stage once and counted two files and four replies only after delivery completed."}},{"criterion":"AC06","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Only a press can start implementation, iteration or publication. Waiting after a published response raises nothing. Checked in the core, host and desktop response courses."}},{"criterion":"AC07","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"The application course covers the one-time folder offer without a local draft. Check now and the three GitHub actions need no local worktree."}},{"criterion":"AC09","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"observation","detail":"Owner accepted the proposal and ready result in 6fabe88333ae6bddd8d6c3b90a0f2644. The earlier status and row button are on BPR-2567."}}]
---

# A raise hands the response to Address feedback

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC04`, `AC05`, `AC06`, `AC07`, `AC09`.

What babysitting adds to the Address feedback workflow and nothing of the workflow itself. Address feedback and Fix the failure on a raise open the workflow at its current stage, onto a prepared evaluation where there is one; Open the conflict opens the local draft at Merge target in. The status reads the workflow's stage. A run of the workflow that ends on a babysat pull request while I am not looking at it is a raise that says what is ready and opens that stage. Babysitting starts no Implement, Iterate or publication. Turning Babysit on for a pull request with no associated local draft offers the folder once. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the raise on a run's end and its absence while the pull request is in front. Host tests with the fixture agent that no stage advances without a press. Qt tests for each button's destination. The owner's look (AC09) is an attended review on a frozen tests-on build that serves a babysat changes-requested pull request with a matching worktree and a prepared evaluation; it runs the fixture agent.

## Implementation and verification on 2026-12-13

At `791cd4578` the Status and Home actions open the matching pull
request and its current feedback stage. The folder offer is optional.
Open the conflict highlights Merge target in without invoking it.
A run finishing away from the pull request raises a decision once.
The result waits for reply delivery before counting the drafts.
The example says two files changed and four replies drafted.
The separate review summary belongs to the pull request comment.

I used `frontend-design:frontend-design` for the Qt work. The nine
focused core, host, widget and desktop tests passed, including the
proposal, result, conflict and folder cases. Architecture, composition
source, public path wait and frozen launcher contracts also passed.
The desktop checks used the fixture agent and a local Git remote.
Neither opening started another model turn or published anything.

At handoff AC09 still needed the two judgments on `raise-proposal` and
`raise-result`. The owner already reviewed the status and the row
button on [[BPR-2567]]. The frozen build passed both launcher checks.

Session `6fabe88333ae6bddd8d6c3b90a0f2644` opened at sequence 6.
Its external state is `/Users/jaeger/.attended-review-state/bpr-handoff-20261213.tQ6eu4qC/handoff/state`.

## Additional local checks on 2026-12-13

`application_babysitting_public_path` and
`application_feedback_response_desktop_public_path`
passed at `0cc4db059` with jitter seed 2568, time scale 3, two
contenders and font stretch 125. The first run changed revision while
testing. The repeat kept the same inputs throughout. The original decisions are recorded below.

## Owner decisions on 2026-12-13

The owner accepted the following on `791cd4578` in session
`6fabe88333ae6bddd8d6c3b90a0f2644`. I verified the decisions against the
reviewed content and fingerprints at sequence 11. Review ended
at sequence 12. The server stopped and the protected paths were
released.

- `raise-proposal` accepted in `3fa8ff9c-8dd8-4b65-a8e5-1cd9eb5e54c9`.
- `raise-result` accepted in `ebfa5bb2-51fe-4f3b-b2a2-156af0560db2`.

The earlier status and raised-row decisions on [[BPR-2567]] and
these two accepted stages complete AC09. The review used a frozen
Fixture-agent build. No live model or remote write was required to
open either stage.
