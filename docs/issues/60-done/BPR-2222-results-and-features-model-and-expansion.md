---
schema: "implement-rfc.card.v1"
id: "BPR-2222"
title: "Results and Features: the Result catalog, the immutable Features' contracts, family contracts, assembly, block trust and migration"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2219", "BPR-2264", "BPR-2270"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M1","milestone_acceptance":"AC01-AC06, AC08, AC15-AC17","handed_on":"AC03 to BPR-2227 (Agent tab Results) and BPR-2224 (flow Results); AC04 per family to BPR-2224; AC15 presented half and AC08 Feature references to BPR-2227","reconciled":"2026-12-07: rewritten to the work BPR-2264 and BPR-2270 left; every dependency is done","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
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

## Delivered (2026-12-07)

- **Catalog.** `core/prompt_results.hpp`: `prompt_family`, the fourteen
  `prompt_result`s with stable names, labels, descriptions, family,
  contract identity and revision, JSON or words, and the Features each
  carries (all three for Answer, Findings report and Report; Suggested
  comment for Thread claims; none for the JSON Results and the tour chats);
  `prompt_result_allowed` / `coerced_prompt_result` for placements;
  `feature_refusal_for` / `feature_refusal_text` (the picker's disabled
  reason). Description's stable name is `local-description`, so it never
  reads as the retired `description` kind.
- **Features.** `prompt_feature` gains `Attachment` (audience or
  referenced), `Label`, `Description`, `Contract`, `Revision` and `Block`;
  the registry holds five: `writing-style` and `comment-labels` unchanged,
  and the immutable `suggested-comment` (`bpr-suggested-comment` fence),
  `suggested-change` (`suggestion`) and `proposed-fix` (`bpr-proposed-fix`,
  a unified diff).
- **Family contracts.** `core::agent_tab_contract()`
  (`bpr.family.agent-tab` rev 1: the brief legend, the conversation rule,
  "always answer in words" unless one JSON object is asked for, the boundary,
  no publishing) rides every Agent tab turn through
  `application::agent_tab_instructions` (window_agent_chat.cpp). The Writing
  contract is split: `application-contract.md` (shared) plus
  `application-contract-rewrite.md` or `-outline.md`, chosen by
  `writing_application_contract(hook)`. Tour (`bpr.tour-guide.v3`) and Local
  draft are named by `family_contract_identity`.
- **Assembly.** `core/prompt_request.hpp`: `assemble_prompt_request` gives
  classes 1 to 7 from own text and typed words only
  (`own_feature_references` skips substituted values; material is never
  read), names unknown and refused Features, and applies the Sizes bound;
  `appended_contracts` is classes 2 to 4, placed where the Writing style was
  placed, last on every route. Class 9 is documented in
  `docs/architecture/ai-agent-boundary.md`.
- **Block trust.** `core/feature_blocks.hpp`: `read_feature_blocks(answer,
  declared)` parses each block and its place and gives its action; an
  undeclared block has no action; malformed blocks and declared Features with
  no block are named. `feature_block_keep`, `proposed_fix_apply_refusal`
  (Q4).
- **Migration.** `prompt_ask` remains only as the legacy reading
  (`result_of_kind`, `stored_prompt_result`): `review` is a Findings report,
  `question` an Answer or, at a tour place, a Tour reply; an unchanged
  shipped prompt keeps its table Result. Stored macros and repository layers
  (SQLite `ask` column) now hold the Result's stable name; packs write the
  legacy name where one exists (exchange untouched, Q7). Queued prompts are
  `p3;` (Result by name); `p1;` and `p2;` decode. Shipped Agent tab prompts
  carry their table Results (what-changed, explain-file and
  what-could-break: Report; was-addressed: Thread claims; reviews: Findings
  report).
- **Amendments.** RFC-BPR-0125 (Result replaces Ask as) and RFC-BPR-0126
  (post-closure, the `p3;` queue) recorded.

## Handed on

- [[BPR-2227]]: the Fixture agent's block answers, AC03 for the Agent tab
  Results, AC15's presented half (plain code, no action), the shipped
  prompts' Feature references (AC08's last clause).
- [[BPR-2224]]: AC03 for the flow Results and AC04 per family, agent kind and
  grant (both need flows as prompts), and splitting the review skill (the
  Findings report and Report contracts ride `brief.ReportFormat` until then).
- [[BPR-2223]]: renders `assemble_prompt_request` in the editor and uses
  `feature_refusal_text` in the picker.

## Evidence

Implementation revision d10c3ce88. Commands from the
worktree, build `dev`:

| Criterion | Check | Result |
|---|---|---|
| AC01 (names), AC02 (core), AC17 | `ctest --preset dev -R '^core_prompt_results$'` (catalog, placements, refusals, Features, assembly classes, blocks) | Passed |
| AC05 (contract carried), AC06, AC16 | `ctest --preset dev -R '^application_agent_launch_policy$'` (`test_an_agent_tab_turn_carries_its_contracts_on_every_route`: Claude's system prompt equals Codex's developer instructions byte for byte, helpers only for Codex, App Server pastes; a writing request carries only its Result's rule) | Passed |
| AC08 | `core_agent_queue` (`p3;`, `p1;`/`p2;` decode), `core_prompt_results` (migration, shipped Results), `sqlite_agent_setup_storage` (earlier rows' kinds load as Results) | Passed |
| AC15 (core half) | `core_prompt_results` (a value's `/bpr:` declares nothing; an undeclared block has no action) | Passed |
| Editable Features unchanged | `application_writing_delivery`, `application_agent_launch_policy`, `core_skill_references` | Passed |
| Regression | 40 rows: `core_(skill_references|prompt_.*|quick_ask|agent_queue|agent_setup)`, `application_(agent_launch.*|agent_invocation_host|agent_setup_host|agent_queue_.*|review_agent_runtime|prompt_macro_host|writing_delivery)`, five `sqlite_*` storage rows, nine `qt_*` prompt and chat rows | 40/40 Passed |
| Boundaries | `architecture_boundaries`, `core_boundary_contract`, `application_review_round_trip_composition_contract` (resealed) | Passed |
| Gates | `coding-format` dry run on every touched file, `scripts/verify_test_waits.py`, `scripts/verify_documentation.py --root .` | Clean |
