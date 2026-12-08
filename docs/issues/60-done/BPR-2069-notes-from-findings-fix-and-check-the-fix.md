---
schema: "implement-rfc.card.v1"
id: "BPR-2069"
title: "Self-review with its own prompt, notes from findings, Fix, and Check the fix"
status: "Done"
rfcs: ["RFC-BPR-0115"]
metadata: {"criteria":["AC01","AC05","AC06","AC13"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0008-notes-from-findings-fix-and-check-the-fix.md"}
depends_on: ["BPR-2068", "BPR-2016"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"f37d0c345","evidence":{"kind":"command","detail":"Fix on a selected Local comment and Fix on a finding card each start a change run in the worktree through the BPR-2068 change host (one-time grant question answered by the course), briefed with the comment or the finding verbatim; only Fix wears the agent accent; a pull request review's chat, given no finding dispatch, shows no cards. Ask for a change and the grant line were BPR-2068's","command":"ctest --preset dev -R '^(application_local_draft_self_review_desktop_public_path|qt_local_finding_cards|core_local_draft_self_review)$'"}},{"criterion":"AC05","outcome":"pass","revision":"f37d0c345","evidence":{"kind":"command","detail":"Keep local (RFC-BPR-0127 Q8) keeps a finding's suggested change at its file and lines as a Local comment of agent origin that starts no run and reaches no description, tour or preview; Keep all local (N) counts, skips what is kept or being kept and reports through Draft all's core plan, and one Undo removes only that press's comments; a kept finding is kept once; the stored form round-trips","command":"ctest --preset dev -R '^(application_local_draft_self_review_desktop_public_path|qt_local_finding_cards|core_local_draft_self_review|core_local_draft)$'"}},{"criterion":"AC06","outcome":"pass","revision":"f37d0c345","evidence":{"kind":"command","detail":"A Fix on a comment is recorded on it; the next captured candidate holds it; Check the fix is unavailable before (with its reason) and then asks a read-only evaluate_proposed_fix question about the comment on that candidate; the fixture agent's Addressed is recorded and shown as the agent's claim with the candidate; the comment stays unresolved until the author's Resolve, which Reopen undoes","command":"ctest --preset dev -R '^(application_local_draft_self_review_desktop_public_path|core_local_draft_self_review)$'"}},{"criterion":"AC13","outcome":"pass","revision":"f37d0c345","evidence":{"kind":"command","detail":"Review my change asks one read-only question under the Self-review prompt and not the discussion's, carrying the candidate's files, and the author's turn names the prompt and version; local-draft.self-review has its own default, version local-self-review-v1, editor entry Self-review under Local drafts and Reset; editing it changes no other prompt and edits to Suggested comments and discussion leave it; it exports and imports as its own item; schema 42 migrates a version-41 file","command":"ctest --preset dev -R '^(application_local_draft_self_review_desktop_public_path|application_agent_launch_policy|application_writing_delivery|qt_settings_window|sqlite_workbench_settings_storage|sqlite_agent_configuration_storage)$'"}}]
---

# Self-review with its own prompt, notes from findings, Fix, and Check the fix

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0115](../../rfcs/RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md), criteria `AC01`, `AC05`, `AC06`, `AC13`.

Review my change as a read-only run on the candidate, briefed by the Self-review built-in prompt: its own entry in Settings › Agents & context › Built-in prompts with editor, default, version and Reset, the stable purpose `local-draft.self-review`, and its own item in the sharing format. Keep local and Keep all local (N) on a local draft's finding cards (RFC-BPR-0127, Q8: the draft's notes are called Local comments; their record is unchanged); Fix on a Local comment and on a finding card; the Local comment's record of the run and resulting candidate; and Check the fix through the existing `evaluate_proposed_fix` entry point on the successor candidate. Load `frontend-design:frontend-design` before the Qt work.

## Intended verification

Prompt tests in the shape of the existing writing-hook ones: an edit reaches the next self-review brief and no other prompt, edits to the review skill, Suggested comments and whole-change discussion prompts leave it alone, Reset restores the default, and it round-trips through export and import. The Draft all tests' shapes applied to Keep all local; the composed path from a fixture agent's findings to Local comments, a Fix run, a kept change, a successor candidate and a Check the fix answer shown as a claim.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/local-draft-authoring-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. RFC-BPR-0115 is not built: agent_grant.hpp:65 says the change run's 'Edits this worktree' level comes 'later'. RFC-BPR-0115 already marks its RFC-BPR-0109 evidence mentions void.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Implementation record

Implementation commit `f37d0c345`. Frontend-design guidance was loaded before
the Qt work. RFC-BPR-0127's AC10 amendment ("no agent surface offers Keep
local") was read before planning Keep local: it governs a pull request's agent
surfaces, where Draft is the keep action. A local draft has no pull request to
draft on, and RFC-BPR-0127's Q8 table names this card's Keep local and Keep
all local (N), so its cards keep that action and offer no draft comment.

- **Core** (`local_draft_self_review.hpp/.cpp`, `local_draft.hpp/.cpp`): a
  Local comment gains its lines, the finding it was kept from, its Fix (runs,
  and the candidate holding the last one, stamped by the next captured
  candidate), its last Check the fix (candidate and claim) and the author's
  Resolved, each stored only when present, so earlier drafts encode unchanged;
  `note_origin::agent`. Keep local and its Undo (`keep_local_comments`,
  `unkeep_local_comments`, a finding kept once), `record_note_fix`,
  `record_note_check`, `resolve_note`. Keep all local plans and counts
  through Draft all's core (`keep_all_candidate`, `keep_all_local_words`).
  `decide_check_fix` asks on the latest candidate once it holds the Fix, with
  an `evaluate_proposed_fix` intent, quoting the comment and asking for a
  claim, never a resolution. A local draft's reply splits its findings block
  off (`chat_local_findings` attachment); an author's turn keeps its run
  details (`brief`). The publication's Local comments count leaves agent
  comments with the author's.
- **Prompt**: `writing_hook::local_self_review`, purpose
  `local-draft.self-review`, version `local-self-review-v1`, a findings
  report; settings schema 42 (`writing_local_self_review`) and the agent setup
  hook bound widened to 19.
- **Application**: `local_draft_workbench` keeps and removes Local comments,
  records a Fix with the change run's turns in one write, records Check the
  fix's claim with its answer, and resolves; a question carries its brief.
- **Qt**: Review my change (agent accent) in a local draft's whole-change
  chat only; `local_finding_cards` (place, claim, what to change, Keep local,
  Fix in the accent, Keep all local (N) with its sentence and Undo); the
  Local comments list shows lines and state, with Fix and Check the fix
  (accent) and Resolve or Reopen for the selected comment in a wrapping row;
  Self-review under Local drafts in Built-in prompts.
- **Composition**: the desktop wires Review my change with the Self-review
  prompt (its source and version as the turn's details), Keep and Undo, Fix on
  a card (`fix_finding`) and on a comment (`fix_note`), Check the fix and
  Resolve. The fixture agent answers Review my change with three findings and
  Check the fix with Addressed.

## Verification at `f37d0c345`

Full `dev` tree built. Passing: `core_local_draft_self_review` (new),
`qt_local_finding_cards` (new), `application_local_draft_self_review_desktop_public_path`
(new; also `scripts/run_test_suite.py --tests-regex
'^application_local_draft_self_review_desktop_public_path$' --jitter-seed 2069
--time-scale 3 --contend 2 --font-stretch 125`, recorded `stress.jitter_seed`
2069), every `core_local_*`, `local_*`, `qt_local_*`, `application_local_draft_*`
row, `qt_tour_side_chat_width_scale_{100,125,200}`, `qt_settings_window*`,
`qt_drawer_surfaces_fit_scale_{100,125,200}`, `application_agent_launch*`,
`application_writing_delivery`, `sqlite_workbench_settings_storage`,
`sqlite_agent_configuration_storage`, `core_check_failure`,
`test_network_isolation_manifest`, `test_waits_contract`,
`architecture_boundaries`, `application_review_round_trip_composition_contract`,
`coding-format-check`, clang-tidy (`_coding-standard/scripts/tidy.py --warnings-as-errors`) on the 21 changed translation units, and the documentation gate.

Not done here: RFC-BPR-0115's history runs and the owner's look (AC12) are
BPR-2070's; the closeout is BPR-2071's.
