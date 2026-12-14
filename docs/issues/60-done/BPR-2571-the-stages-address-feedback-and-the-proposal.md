---
schema: "implement-rfc.card.v1"
id: "BPR-2571"
title: "The stages, Address feedback and the proposal"
status: "Done"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2570", "BPR-2106", "BPR-2108"]
metadata: {"criteria":["AC01","AC02","AC03","AC10","AC13"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0023-the-stages-address-feedback-and-the-proposal.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"24c1749d66b1f075ce9133563b655ba8b1fc618c","evidence":{"kind":"command","detail":"core_feedback_workflow (stage, currency, press decision); application_feedback_evaluation_desktop_public_path: strip marks The feedback, Address feedback drawn as an agent control, Without an Agent starts no run, the press starts one read-only Evaluate feedback run, an evaluation already made reopens on the proposal with no run."}},{"criterion":"AC02","outcome":"pass","revision":"24c1749d66b1f075ce9133563b655ba8b1fc618c","evidence":{"kind":"command","detail":"application_feedback_evaluation_desktop_public_path: at The proposal the only stage buttons are Implement and Iterate…; an item proposed Needs your answer shows an inline answer field and the answer is kept with the evaluation."}},{"criterion":"AC03","outcome":"pass","revision":"24c1749d66b1f075ce9133563b655ba8b1fc618c","evidence":{"kind":"command","detail":"core_feedback_evaluation (rounds, Before, Words, Answers, iteration brief); application_feedback_evaluation_desktop_public_path: Iterate… is a field, not a dialog, about a selected card; a further turn with the same path, grant, folder and instructions; my words are the question and the reviewers' text, last proposal, earlier words and answers are quoted data; the revision replaces the proposal, marks Changed and keeps every disposition I set."}},{"criterion":"AC10","outcome":"pass","revision":"24c1749d66b1f075ce9133563b655ba8b1fc618c","evidence":{"kind":"command","detail":"core_feedback_workflow (fix_the_failure, words); application_feedback_evaluation_desktop_public_path: a failed required check alone is Fix the failure with Fix and Not from this change."}},{"criterion":"AC13","outcome":"pass","revision":"24c1749d66b1f075ce9133563b655ba8b1fc618c","evidence":{"kind":"command","detail":"application_feedback_evaluation_desktop_public_path: no run starts without a press (reading or re-reading items, reopening the tab, Without an Agent); every run is a read-only evaluation."}}]
---

# The stages, Address feedback and the proposal

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC01`, `AC02`, `AC03`, `AC10`, `AC13`.

Core's decision of the stage from what exists (an evaluation, changes not pushed, draft replies not sent), and of whether an evaluation is current for an item. Address feedback opening at that stage; starting Evaluate feedback when none is current and an agent is set up, drawn as an agent control; Without an agent. The proposal shown whole, with a place to answer each item that needs my answer. Iterate… on the proposal as a further read-only turn, with what changed since marked and hand-set dispositions kept. The failed-check item with its two dispositions, and Fix the failure. Builds on feedback items (BPR-2106) and evaluation (BPR-2108) as amendment A8 changes them; stays in Backlog until they exist. Establish, do not assume: whether an evaluation can take a further turn, or Iterate… must brief a fresh run with the last proposal and my words. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for the stage and for currency, replayed with no clock or Qt. Host tests with the fixture agent for a start from the press, Without an agent, a prepared evaluation and two rounds of Iterate…, asserting reviewers' text and my earlier rounds are carried as marked quoted data. Qt tests through the composed window.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Milestone checkpoint (2026-12-10): the operations inventory

Milestone `address-feedback`, run `babysit-pr-v1-r1`, segment
`address-feedback-s1`, mandate `2026-12-07-import-mandate`, bound at source
8bf8b2ca8 ([checkpoint](../../rfcs/plans/babysit-pr-v1/checkpoint-address-feedback-s1.json),
plan lookup pinned to `docs/rfcs/plans/babysit-pr-v1/milestone-plan.json`:
unpinned lookup fails on the drifted `agent-assistance-v1` view and on
four other plans with unknown fields).

What the workflow stands on, and its state:

| Operation | Card | State |
|---|---|---|
| Change runs (RFC-BPR-0115) | BPR-2068 | Done |
| Push (RFC-BPR-0114) | BPR-2066 | Built; parked only on its AC08 look |
| Feedback items (RFC-BPR-0122) | BPR-2106 | Done |
| Evaluate feedback (RFC-BPR-0123) | BPR-2108 | Unbuilt, unowned |
| Fix accepted items in one run | BPR-2109 | Unbuilt, unowned |
| Draft replies and the commit check | BPR-2110 | Unbuilt, unowned |
| Publish response (RFC-BPR-0124, as A8 amends it) | BPR-2112 | Unbuilt, unowned |
| Replies view (RFC-BPR-0145) | BPR-2573 | Done |

No worktree or session claims BPR-2107 to BPR-2114. Order: BPR-2108 (it
also unblocks BPR-2563), then BPR-2571; BPR-2109 and BPR-2110, then
BPR-2572; BPR-2112, then BPR-2574; the closeouts BPR-2107, BPR-2111,
BPR-2114 and BPR-2575 last. BPR-2113 is outside this milestone and still
needs the owner's Accept or Reject on P09 before it is readied. Four
unbuilt operations make this several rounds; reported to the coordinator
before claiming.

## Implementation (2026-12-10)

Established, as the card asked: an evaluation can take a further turn.
It is a turn on the draft's `feedback` conversation, resumed by handle with
a replay fallback (the A8 finding on BPR-2108), so Iterate… sends a further
read-only turn of the same session rather than briefing a fresh run.

- Core. `feedback_workflow.hpp` decides the stage from what exists
  (`decide_feedback_stage`: unpushed changes or unsent replies, else a
  current evaluation, else The feedback; Published waits for BPR-2574),
  whether an evaluation is current for some item (`evaluation_current`),
  what a press does (`decide_feedback_press`: evaluate only with no current
  evaluation, an agent set up, items to answer and not Without an agent), and
  the decision's name (`Fix the failure` when every item is a failed
  required check). `feedback_evaluation` keeps my words per round, the round
  before's proposals (`Before`, which marks Changed) and my answers to items
  proposed Needs your answer (`set_feedback_answer`).
  `brief_feedback_iteration` makes my words the question and quotes the last
  proposal, my earlier words and answers, the dispositions I set and the
  selected items in a `bpr-feedback-rounds` block after the reviewers'
  `bpr-feedback-items`. Tests: `core_feedback_workflow`,
  `core_feedback_evaluation`.
- Qt. The Feedback tab's strip of four stages, the current one bold and the
  ones behind ticked; the stage's decision under it at the right: Address
  feedback (a menu button, agent accent when it starts Evaluate feedback,
  menu item Without an Agent), Iterate… and Implement on the proposal
  (Implement disabled until BPR-2109), Stop while the agent works.
  Iterate… opens a one-line field, never a dialog; a click or Space on a
  card selects it for the words. Needs your answer has an inline answer
  field; a revised proposal shows Changed. Pull Request › Address Feedback
  Without an Agent; a press from Home, the header or the menu is decided
  once the items are read. The Evaluate feedback button of BPR-2108 is
  replaced by the strip's decision.
- Course: `application_feedback_evaluation_desktop_public_path` now also
  covers AC01 (the strip, Address feedback as an agent control, Without an
  agent starting nothing, a prepared evaluation reopening on the proposal
  with no run), AC02 (only Implement and Iterate…, the answer field), AC03
  (Iterate… about a selected item as a further read-only turn with the same
  path, grant, folder and instructions; my words the question, the
  reviewers' text and my earlier rounds and answers quoted data; the
  revision replacing the proposal with Changed marked and every disposition
  kept; a turn with no block and a turn with no answer), AC10 (Fix the
  failure with its two dispositions) and AC13 (no run without a press).
- Not covered by a course: the header and Home presses reach the same
  decision through `FeedbackPressWaiting`; the signed-out course shows no
  pull request, so those two entries are exercised only by their code path.
