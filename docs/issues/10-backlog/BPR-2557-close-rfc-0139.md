---
schema: "implement-rfc.card.v1"
id: "BPR-2557"
title: "Verify and close RFC-BPR-0139"
status: "Backlog"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2555", "BPR-2556"]
closeout_for: ["RFC-BPR-0139"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0007-close-babysitting-acts.md","draft_title":"Close babysitting's two acts"}
---

# BPR-2557: Verify and close RFC-BPR-0139

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`.

Acceptance assessment for the babysitting grant, Rerun checks and Merge the base in, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A2, A3).

## Intended verification

Judge every criterion on the composed application. AC11 is live on `MikeMarcin/BPR-Test` only, observed through an independent read. Establish first whether that repository runs a workflow that can time out or be cancelled and has a rule requiring the branch to be current; the repository's settings are not changed to make it so, and a missing precondition is parked for the owner as a wizard, not worked around. The owner's look (AC12) is an attended review on a frozen build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Both acts are off for a newly babysat pull request; turning one on shows the grant's words; and with babysitting stopped, paused, ended or the account changed, no act is sent. | Pending | Pending | Not implemented |
| **AC02:** With Checks that did not finish, a required check that timed out is rerun once and not raised while the rerun runs; a required check that failed with a failing conclusion is raised and not rerun; and with Never, nothing is rerun. | Pending | Pending | Not implemented |
| **AC03:** A check that fails again after its rerun is raised as having failed again and is not rerun a second time on that commit; a check also failing on the base branch's head is never rerun. | Pending | Pending | Not implemented |
| **AC04:** Where the host offers no rerun for a check or refuses the account, nothing is sent for it, the reason is recorded, and the failure is raised. | Pending | Pending | Not implemented |
| **AC05:** Merge the base in is sent only when every listed condition holds on a read made immediately before; with any one missing (a conflict, a pending or failed required check, no approval, a draft, approvals dismissed on push or that rule unreadable, unpushed local commits) nothing is sent and the reason is raised or noted. | Pending | Pending | Not implemented |
| **AC06:** The update is a merge that names the expected head; a head that moved between the read and the request leaves the branch unchanged; and no request that rebases or forces exists on this path. | Pending | Pending | Not implemented |
| **AC07:** A second base head merges in once more; the same base head never twice; and a seventh update within 24 hours is not sent and raises Blocked. | Pending | Pending | Not implemented |
| **AC08:** After a lost answer for either act, GitHub is read before anything is sent, and neither act is sent twice. | Pending | Pending | Not implemented |
| **AC09:** Every act appears in the activity log with what was done and why, and as one Standard diagnostic event with no names, branches or logins. | Pending | Pending | Not implemented |
| **AC10:** No code path of babysitting can send any operation in the never list; the review-mutation host refuses one presented under a babysitting grant. | Pending | Pending | Not implemented |
| **AC11:** On `MikeMarcin/BPR-Test`, a babysat pull request with a check that timed out is rerun once, and an approved, green pull request behind its base is updated by a merge, each observed on GitHub through an independent read. | Pending | Pending | Not implemented |
| **AC12:** On a frozen build, the owner accepts Babysitting options…, the grant's words and a log holding one rerun and one merge of the base. | Pending | Pending | Not implemented |
