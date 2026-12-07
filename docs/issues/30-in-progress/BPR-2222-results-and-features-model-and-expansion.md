---
schema: "implement-rfc.card.v1"
id: "BPR-2222"
title: "Results and Features: the Result catalog, the immutable Features' contracts, family contracts, assembly, block trust and migration"
status: "In Progress"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2219", "BPR-2264", "BPR-2270"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M1","milestone_acceptance":"AC01-AC06, AC08, AC15-AC17","reconciled":"2026-12-07: rewritten to the work BPR-2264 and BPR-2270 left; every dependency is done"}
---

# Results and Features: the Result catalog, the immutable Features' contracts, family contracts, assembly, block trust and migration

RFC-BPR-0129 milestone M1, the model half ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md),
"Progress and reconciliation (2026-12-07)").

## Already delivered (build on it, do not rebuild)

- [[BPR-2219]]: the Findings report's read-only report-format contract.
- [[BPR-2264]]: the Feature registry `core/prompt_features.hpp`
  (`prompt_feature`, `prompt_features`, `find_prompt_feature`,
  `feature_of_hook`, `referenced_features`); `bpr:` reserved in
  `core/skill_references.hpp` (`find_feature_references`), never a skill and
  never counted toward the four; a repeated reference sent once; substituted
  pull request values never read for references;
  `application::writing_style_for` and its placement last on every route in
  `build_agent_launch`.
- [[BPR-2270]]: `comment-labels` and `application::prompt_features_for`,
  which attaches editable Features by audience.

## Scope

- **Result catalog (core).** The fourteen Results of the RFC's catalog table,
  each with its contract identity, revision and family. Use the current
  contracts: Tour draft is `bpr.tour-draft.v2` (stops only, [[BPR-2274]]);
  Tour reply is `bpr.tour-ask.v2` and `bpr.tour-revise.v2`. Which placements
  each Result allows, and which Features each Result carries (none for the
  JSON Results and the tour chats).
- **The three immutable Features.** Add `suggested-comment`,
  `suggested-change` and `proposed-fix` to the existing registry, immutable,
  each with its block contract. Extend `prompt_feature` with what the
  catalog needs (contract text and revision, and how it is attached:
  referenced, as these three are, or by audience, as the two editable ones
  are). `writing-style` and `comment-labels` keep their behaviour and their
  `feature.*` IDs.
- **Family contracts.** The Agent tab contract split from `bpr-pr-review`
  (owner, O2): the boundary, the `brief.*` legend, the conversation rule,
  "always answer in words" and no publishing. The Writing contract,
  `application-contract.md`, reworded per Result. Tour: `tour_agent_guide`
  (`bpr.tour-guide.v3`). Local draft: the rules from `local_draft_tour.cpp`
  and `local_draft_check.cpp`.
- **Request assembly.** One core value holding classes 1 to 7 of a request,
  which the editor ([[BPR-2223]]) renders and the host routes. The existing
  Feature placement (after every other instruction) becomes class 4. The
  RFC's Sizes section applies.
- **Block trust and actions.** Parse each declared block and decide its
  action; a block whose Feature the request did not declare is plain code
  with no action (AC15, the half [[BPR-2264]] did not need). The host
  performs Draft comment, Keep local and Apply (disabled with its reason,
  Q4); the surfaces are [[BPR-2227]]'s.
- **Migration.** `prompt_ask` becomes the Result; stored macros (including
  `agent-tab.draft-description`, Answer), repository layers and the queued
  encoding (`core/agent_queue.cpp`, a new version after `p1;`/`p2;`) map as
  the RFC says. Coerced placements are kept and named.
- **Amendments.** Record the RFC-BPR-0125 and RFC-BPR-0126 amendments; if
  [[BPR-2150]] has closed RFC-BPR-0125, as a post-closure amendment.
- **Fixture agent.** For every Result, an answer with no format guidance;
  with and without each Feature's block; with a malformed block; with an
  undeclared block.

## Acceptance

RFC-BPR-0129 AC01 (the model's names), AC02 (core decision), AC03, AC04,
AC05 (the typed question carries the contract), AC06, AC08, AC15, AC16, AC17.

## Intended verification

- Core tests of the catalog, placements, the registry's five Features,
  assembly classes, block parsing and trust, and migration.
- Captured requests for each family, agent kind and grant;
  `application_writing_delivery` and `application_agent_launch_policy` still
  pass for the two editable Features.
- A composed Fixture-agent course for AC03, AC15 and AC16.
