---
schema: "implement-rfc.card.v1"
id: "BPR-2562"
title: "Prepared answers for a pull request I reviewed"
status: "Done"
rfcs: ["RFC-BPR-0141"]
depends_on: ["BPR-2559", "BPR-2561"]
metadata: {"criteria":["AC04","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0012-prepared-answers-for-a-pull-request-i-reviewed.md"}
acceptance: [{"criterion":"AC04","outcome":"pass","revision":"ac405d439","evidence":{"kind":"command","detail":"`core_babysitting_preparation` (`test_a_reviewed_update_asks_on_its_conditions_and_no_other`): an all-uninteresting update asks nothing, What changed once otherwise, Was this addressed for unresolved changed conversations I commented in, a sixth not asked; `application_babysat_preparation_public_path`: a decided update of returning-review-v1 starts What changed and Was this addressed for its two changed conversations, each answered by the stub as the pressed question (`system=1 changes=1`, `system=2 conversation=1`), with nothing written to GitHub and nothing marked Seen or read (dev, macOS)"}},{"criterion":"AC08","outcome":"pass","revision":"ac405d439","evidence":{"kind":"command","detail":"For a pull request I reviewed: the answer appears in the pull request when it arrives, whatever the raise did (`application_babysat_preparation_public_path`: the answers wait in the Agent tab with the prepared mark, the claims on their conversations, Discard removes one; `application_babysitting_preparation_host`: the answer is kept with its run). A reviewed pull request raises only Not watched, which holds for no answer; the held raise led by an answer's word is Why the check failed's, BPR-2563 and the closeout's"}}]
---

# Prepared answers for a pull request I reviewed

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0141](../../rfcs/RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md), criteria `AC04`, `AC08`.

What changed and Was this addressed as preparation runs: their starting conditions from the uninteresting-updates decision, the limit of 5 conversations per update, the brief about the interesting files, where each answer waits, and the held raise with the answer's leading word. Uses RFC-BPR-0116's runs as built.

## Intended verification

Host and Qt tests with the fixture agent through the composed window: an update with no interesting file starts nothing; six changed conversations start five runs; the answers wait in the Agent tab and on their conversations.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Carried from BPR-2561

BPR-2561 AC02 moved here on 2026-12-09: a preparation run uses the same brief, built-in prompt, read-only grants and quoted data as the pressed control. It needs a production preparation port that launches a real run, which this card's briefs make possible. Set the Insights "started by babysitting" flag from that port.

## Checkpoint, 2026-12-10

Delivered on `claude/rfc-implementation-amendments-d304ae`:

- Core: `babysat_update_preparations` decides what a decided update asks
  for. It asks What changed once, unless every file is uninteresting. It
  asks Was this addressed for each unresolved conversation I commented in
  on a changed file, at most 5, in a stable order. The answer is kept with
  its run (`Answer`, persisted in `babysitting.sqlite3` version 6) and
  `babysat_prepared_answers` lists the ones waiting.
- Host and app: `babysat_preparation_runner` is the production
  preparation port. Each run reads its pull request under the accepted
  session and builds the pressed question's material: the change since my
  returning point less the uninteresting files, or one conversation with
  its lines then and now. It launches that as the press's fresh, tool-free
  first answer. `apply_first_answer_launch` is shared with the window's
  `launch_returning`, so the two cannot differ. The run uses a review
  agent stack of its own, lent through the new
  `github_application_host::lend_background_review_authority`.
  `Prepared` is set on the invocation, so Insights does not count the run
  as one I started. The update reader reports the conversations, and the
  profile asks for the runs after `decide_update`.
- Qt: the answers wait in the Agent tab (`prepared_answers_view`). Each
  wears the prepared mark (commit, time, head moved, Discard) and offers
  Ask more. Was this addressed's claim is shown on its conversation's chip;
  a pressed claim on the same thread stands over a prepared one. With no
  agent added, the installed agent the setup found is the one babysitting
  uses. The frontend-design skill was loaded before the Qt work.
- Amendment A6 is reconciled in RFC-BPR-0116, RFC-BPR-0119, RFC-BPR-0123
  and `agent_entry_point`'s comment.

Verified (dev, macOS):

- `application_babysat_preparation_public_path` (new). With the stub as
  the installed Claude, an update starts What changed plus Was this
  addressed for the two changed conversations I commented in. Each run
  answers with its own system prompt and material (`system=1 changes=1`,
  `system=2 conversation=1`) about the update's head. No window launch is
  made, nothing reaches GitHub, and nothing is marked Seen or read. The
  answers wait in the Agent tab with their marks, the claims are on their
  conversations, and Discard removes one.
- `core_babysitting_preparation`: an all-uninteresting update starts
  nothing, and six changed conversations ask five.
- `application_github_host`: a background read is lent, and a window's
  read is not lent that way.
- Also passing: `sqlite_babysitting_store`, the babysitting and babysat
  host, Qt and public-path tests, `application_returning_review_*`,
  `architecture_boundaries`, `application_composition_source_contract`
  and `application_review_round_trip_composition_contract` (resealed),
  `coding-format-check`, clang-tidy on the new translation units, and the
  documentation gate.

AC08's held raise belongs to Why the check failed (BPR-2563): babysitting
a reviewed pull request raises only Not watched, which holds for no
answer. Here AC08 is that a late answer appears in the pull request.
