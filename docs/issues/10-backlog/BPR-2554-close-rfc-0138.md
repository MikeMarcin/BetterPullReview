---
schema: "implement-rfc.card.v1"
id: "BPR-2554"
title: "Verify and close RFC-BPR-0138"
status: "Backlog"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
closeout_for: ["RFC-BPR-0138"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0004-close-babysit-a-pull-request-from-home.md","draft_title":"Close Babysit a pull request from Home"}
---

# BPR-2554: Verify and close RFC-BPR-0138

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`.

Acceptance assessment for babysitting's watch, decision, raises, log and Home surface.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` with the test account as the reviewer: a failing required check, a review round and an approval, each raised or kept quiet as the table says.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Babysit and Stop babysitting are on the Home row menu and the Pull Request menu of an open pull request I authored and on no other; starting sends nothing to GitHub and starts no agent; the state survives a restart; and a ninth babysat pull request is refused with the reason. | Pending | Pending | Not implemented |
| **AC02:** For each row of the decision table, a fixture with exactly those remembered and observed facts yields that decision from the core with no clock, request or Qt, and replaying the same observations yields the same decisions. | `ctest --preset core-only -R core_babysitting` (a test per table row, precedence, replay) | Pass ([[BPR-2551]]) | `1e023b49c` |
| **AC03:** A failed check that is not required, and a required check that also fails on the base branch's head, leave a babysat row's move unchanged and raise nothing, while the same facts on a pull request that is not babysat still read Failing; with requirements unknown, every failed check raises. | `core_babysitting` test_better_facts_for_the_next_move and the quiet-failure tests | Pass in core ([[BPR-2551]]); the Home row path is [[BPR-2553]]\'s | `1e023b49c` |
| **AC04:** A raise produces one notification in the Babysat pull requests category without source or comment text, whose activation opens that pull request; the same standing reason does not notify again; and six comments in one round raise once. | Pending | Pending | Not implemented |
| **AC05:** With several babysat pull requests the host sends one batched request per account per cycle, at 60 seconds while a check runs and 300 seconds otherwise; with the remaining rate limit under 500 it sends none until reset and the row says so; and Pause babysitting stops every babysat read. | Pending | Pending | Not implemented |
| **AC06:** After the application was not running while a check failed and a review arrived, the first read raises each once and the log says how long nothing was watched. | Pending | Pending | Not implemented |
| **AC07:** A merged or closed pull request stops being babysat, a merge is said once, and its log remains readable for 14 days. | Pending | Pending | Not implemented |
| **AC08:** The activity log lists observations, quiet notes and raises newest first with a line at my last look, holds no source or comment text, and never exceeds 200 entries. | Pending | Pending | Not implemented |
| **AC09:** A babysat row keeps its section and RFC-BPR-0098 order, carries the mark, and its sentence gives the newest entry I have not seen; the Babysat filter shows exactly the babysat rows. | Pending | Pending | Not implemented |
| **AC10:** On a frozen build serving authored pull requests of which some are babysat, with a log that holds quiet notes and raises, the owner accepts the controls, the row, the log and the label. | Pending | Pending | Not implemented |
