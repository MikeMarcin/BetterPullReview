---
schema: "implement-rfc.card.v1"
id: "BPR-2223"
title: "Features in the / picker, and the prompt editor's Result field and read-only contracts and addenda"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M1","milestone_acceptance":"AC01, AC02, AC04, AC05, AC09","reconciled":"2026-12-07: the picker part named as its own slice; the Features list in Settings › Prompts already exists (BPR-2264)","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"ee49e5fc3d3d2326cd28d152bbf561d9f9453420","evidence":{"kind":"command","detail":"qt_prompts_page exercises the named Result field and read-only appended parts. application_review_report_public_path checks the report disclosure."}},{"criterion":"AC02","outcome":"pass","revision":"3920cecb428c6491572497417226327b91456de3","evidence":{"kind":"command","detail":"core_prompt_editor checks fixed and incompatible Results. qt_prompts_page verifies the refused edit and saving the corrected text."}},{"criterion":"AC04","outcome":"pass","revision":"ee49e5fc3d3d2326cd28d152bbf561d9f9453420","evidence":{"kind":"command","detail":"qt_prompts_page checks the sent text, bounds, conditions and material by field."}},{"criterion":"AC05","outcome":"pass","revision":"ee49e5fc3d3d2326cd28d152bbf561d9f9453420","evidence":{"kind":"command","detail":"core_prompt_results, qt_skill_completion_keys and application_agent_launch_policy cover narrowing, unavailable choices, completion and contract delivery."}},{"criterion":"AC09","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"observation","detail":"The owner accepted unknown-feature-refused on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card. qt_prompts_page verifies the accessible warning and recovery."}}]
---

# Features in the / picker, and the prompt editor's Result field and read-only contracts and addenda

RFC-BPR-0129 milestone M1, the editor half ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md)).

## Already delivered

[[BPR-2264]] and [[BPR-2270]] list the two editable Features under a
Features heading in Settings › Prompts (`writing_hooks_panel.cpp`) and edit
them there. `/bpr:<name>` is never offered or noted as a skill. The `/`
picker (`skill_completer`, used by `chat_composer`, the Agent tab, the item
and tour side chats and the hooks panel) lists only skills: no Feature row.

## Scope

- **Features in `/` (first slice).** `skill_completer` lists every Feature
  of the core registry beside the personal and repository skills, each row
  marked BetterPullReview, personal or repository; `/bpr:` narrows to
  Features. In the prompt editor and every composer with `/` completion,
  including a typed chat question (owner, Q6). A Feature the Result cannot
  carry is listed disabled, its reason as tooltip and accessible
  description; in a tour chat every Feature is disabled. The list and the
  disabled reasons come from core ([[BPR-2222]]); Qt only shows them.
- **Settings › Prompts.** The Result field replaces *Ask as*, read-only for a
  shipped flow prompt (owner, Q3). Classes 2 to 7 read-only, verbatim, from
  [[BPR-2222]]'s assembled value: the family contract; the Result's and each
  Feature's contract; the skills directive and each inlined skill; the agent
  addenda under each agent kind; the grant addenda with their conditions.
  Class 8 listed by field name; the assembled size against both bounds.
- **Unknown names.** An unknown `/bpr:<name>` is marked in the editor and
  saving is refused, naming it; a repeated reference is marked. In a
  composer it is sent as typed text, as today.
- **The frame.** Document class 9 once in
  `docs/architecture/ai-agent-boundary.md`, beside the Writing style and
  Comment labels notes already there. Done by [[BPR-2222]] ("Results,
  Features and the request's classes"); keep it current. The editor renders
  `core::assemble_prompt_request` / `core::render_prompt_request`, and the
  picker's disabled reason is `core::feature_refusal_text`.
- **Design.** The workflow is the designer's call (owner decision 8). Load
  `frontend-design:frontend-design` first and say so in the report.
- **The owner's look.** A frozen Fixture-agent build that opens on a
  fixture pull request with a review prompt, in a fresh short
  attended-review session, with one Accept/Reject for each criterion. The
  look is filed, not waited on.

## Acceptance

RFC-BPR-0129 AC01 (in the editor, picker and Settings), AC02 (as the editor
presents it), AC04 (the editor half), AC05, AC09 (the editor's surfaces).

## Delivered (2026-12-08)

Design: `frontend-design:frontend-design` loaded first. The surfaces keep
the page's own grammar (inherited palette, no QSS, the accepted
review-report-v001 treatment for read-only text).

- **Features in `/`.** `core::complete_feature_references(prefix, result)`
  lists every Feature in registry order; any start of `bpr:` lists them all
  and a `repo:`/`personal:` prefix none; `skill_completion_at` accepts
  `bpr:`. `skill_completer` shows them after the skills, marked
  BetterPullReview ("Feature: <label>" and its description), and takes the
  field's Result (`set_result`): a Feature the Result cannot carry is a
  disabled row whose tooltip and accessible description are
  `core::feature_refusal_text`; Up and Down pass over it, it cannot be
  inserted, and a list of only disabled rows closes on Return or Tab with
  the text as typed. Every composer gets it: the Agent tab's typed question
  and the item chat answer Answers; a tour chat answers a Tour reply, so
  every Feature is disabled; the system prompts' editor uses its prompt's
  Result; the Prompts editor's text gains its own completer, fed the same
  skills (`writing_hooks_panel::on_skills`).
- **Result field.** *Answer as* is gone: a Result combo
  (`promptsResult`) lists `core::prompt_result_choices` (the Results that
  open where the prompt asks), each with its description.
  `core::set_prompt_result` refuses a Result a current placement cannot
  open (`prompt_edit_refusal::result_not_for_placements`) and the page
  names those placements; an action row's Result is shown, disabled, as its
  flow's. `placement_refusal::result_not_for_surface` keeps a prompt off a
  surface its Result cannot open on (Add to shows the reason); a placement
  kept from before is named in the editor
  (`core::prompt_coerced_placements`). A system prompt shows its flow's
  Result read-only (`core::result_of_hook`, `writingHookResult`).
- **Classes 2 to 7.** `application::preview_prompt_request` assembles a
  suggested prompt's request through `core::assemble_prompt_request`: the
  family contract (Agent tab, or the tour guide), the Result's contract (the
  Findings report's report format), each declared Feature once, Comment
  labels and the Writing style, the skills directive and each named skill,
  Codex's helpers sentence (`codex_foreground_helpers_instruction`, now
  public) and the two grant addenda with placeholder paths. The editor's
  "Also sent with this prompt" disclosure (closed by default) shows each part
  verbatim and read-only under a heading naming its identity and revision,
  agent kind or condition; each skill by name with its text behind a
  disclosure; class 8 by field name; class 9 pointing at
  `docs/architecture/ai-agent-boundary.md`; and the text, the instructions
  and the request against their bounds (8 KiB, 24 KiB, 8 MiB).
- **Unknown names.** `core::feature_reference_marks` marks each unknown
  name, each repeat and each Feature the Result cannot carry;
  `validate_prompt_macro` reports them (`unknown_feature` blocks;
  `repeated_feature` and `feature_not_carried` are advice; a pack naming an
  unknown Feature is `unsupported`). The editor underlines each mark and says
  it under the text; while any prompt names an unknown Feature
  `next_prompt_save` sends nothing (`prompt_edit_notice::unknown_feature`),
  the status names each and the edits wait. A composer sends it as typed
  text, unchanged.
- **The frame.** `docs/architecture/ai-agent-boundary.md` records what the
  editor shows and the picker decides.

## Evidence

Implementation revision ee49e5fc3. Commands from the worktree, build `dev`:

| Criterion | Check | Result |
|---|---|---|
| AC05 (core) | `ctest --preset dev -R '^core_prompt_results$'` (`test_picker_and_marks`: rows, `/bpr:` narrowing, refusals, every Feature disabled for a Tour reply, `/bpr:` lists no skill, marks, problems, `result_of_hook`) | Passed |
| AC02 (core) | `ctest --preset dev -R '^core_prompt_editor$'` (`test_results_and_unknown_features`: choices, refusal by placement, an action's Result fixed, `result_not_for_surface`, coerced placement named, an unknown Feature holds the save and the edits wait) | Passed |
| AC05 (picker, typed question) | `ctest --preset dev -R '^qt_skill_completion_keys$'` (`test_features_in_the_picker`: the Agent tab's field in a workbench window, platform keys; Features beside skills marked BetterPullReview; `/bpr:` Features only; Return inserts; a Tour reply disables every row with its reason as tooltip and accessible description; Down passes over a disabled row; Tab on all-disabled closes with the text as typed) | Passed |
| AC01, AC02, AC04 (editor half), AC09 (named, reachable) | `ctest --preset dev -R '^qt_prompts_page$'` (`test_result_and_sent`: the Result field replaces Answer as, named; a Result its placements refuse is refused naming them and nothing saves; every appended part shown verbatim and read-only under its agent kind or condition; material by field name; the frame; both bounds; a repeat and an unknown name marked; the save refused naming `/bpr:nope`; it saves once removed) | Passed |
| AC05 (a typed question carries the contract) | `ctest --preset dev -R '^application_agent_launch_policy$'` (BPR-2222's `test_an_agent_tab_turn_carries_its_contracts_on_every_route`, unchanged) | Passed |
| Composed public path | `ctest --preset dev -R '^application_review_report_public_path$'` (Settings › Prompts in the composed window: the review prompt's report format read-only under its disclosure) | Passed |
| Regression | `core_(skill_references|prompt_surfaces|prompt_macro|prompt_pack|prompt_headers_together|quick_ask|agent_queue)`, `application_(writing_delivery|prompt_macros_public_path|prompt_facts_public_path|agent_queue_restart_public_path)`, `qt_(item_side_chat|settings_window*|side_chat_panel|side_chat_tab_and_send*|prompt_macro_chips|tour_agent_session_view|tour_side_chat*|tour_chat_in_tab|chat_composer|settings_effect_boundary)` | Passed |
| Boundaries | `core_dependency_boundary`, `core_boundary_contract`, `architecture_boundaries`, `architecture_boundary_contract` | Passed |
| Gates | `_coding-standard/scripts/format.py --dry-run` on every touched C++ file, `scripts/verify_test_waits.py`, `scripts/verify_documentation.py --root .` | Clean |

AC09's owner acceptance waits on the look below.

## Owner review opened 2026-12-13

Frozen `7681e73692ef90e38658b47cf2dca3ea3909312c` runs the Fixture agent
on `nested-folders-v1` with `--attended-feature-blocks`. The launcher
passed its offline check. Executable SHA-256
`59b2270c7e748222823fa537179388b507c690771a4e1a45e0f8ff47c2d85e85`.

Launch with `python3 /Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/prompts-v002.3lk3jgvx/launch.py`.

The session `193f6a840e3007b35ce8b35d83ebcf53` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/editor/state`
has ended. Each judgment has its own protected candidate.

The same session has separate decisions on [[BPR-2150]]'s preview and
[[BPR-2224]]'s import policy. These decisions do not count as editor approvals.

1. `result-field` (AC02, AC09): Settings › Prompts › Review this pull
   request. The Result field where Answer as was; Thread claims is absent from this
   prompt’s choices. Incompatible stored values still fail validation.
2. `also-sent-section` (AC04 editor half, AC09): the "Also sent with this
   prompt" disclosure under the text, closed by default; opened, each
   contract, Feature, agent addendum and grant addendum read-only under its
   heading, the material by field name and the sizes against both bounds.
3. `features-in-picker` (AC05, AC01, AC09): type `/` in the prompt's text and
   in the Agent tab's question: Features beside the skills, marked
   BetterPullReview; `/bpr:` lists only Features; in a tour chat every
   Feature is listed disabled with its reason.
4. `unknown-feature-refused` (AC09): type `/bpr:nope` in a prompt's text:
   underlined, said under the text, the page says Not saved naming it;
   removing it saves.
5. `system-prompt-result` (AC02): Settings › Prompts › System › Enhance
   writing: its Result (Rewrite text) shown read-only above its text.

## Owner review on 2026-12-13

Session `193f6a840e3007b35ce8b35d83ebcf53` returned through event 40.
The reviewed revision was `7681e73692ef90e38658b47cf2dca3ea3909312c`.

- Accepted `also-sent-section` (`f60c70d9-eaf8-4f82-af45-6d1e560cbc5b`).
- Accepted `features-in-picker` (`99ee200b-472e-4b28-b9b7-99c9680e2a86`).
- Accepted `result-field` (`280a4872-07a0-46a1-9e64-5d9ee40ac667`).
- Accepted `system-prompt-result` (`348e8cd4-06cf-4569-bc84-99b50fed82d4`).
- Rejected `unknown-feature-refused` (`a87abe1f-9348-4dfe-9165-a89be2cac85f`).

The original review closed. The owner found the unknown-name notice
too easy to miss. An unsaved edit now carries a high-contrast warning
directly below Text. It names the unknown Feature and explains how to fix
it. The underline stays. Correcting the name clears the warning and
allows saving. The second review covered only the revised warning.

The new warning check failed before the editor change. It passed in
`qt_prompts_page` after the change, including a single accessibility
announcement and saving the corrected edit. The offscreen Mac image
shows the message at the field.

## Follow-up on 2026-12-13

The owner’s earlier acceptances stand. The revised question is
`unknown-feature-refused` in session `5c54016c917eb50098a2852a42518985`
at `/Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/returned/state`.
All six questions were ready and protected at event 18.
The launcher’s offscreen check passed at `2092ff1f4349d5394a6a3affd835e89dcf614708`.
This is a Fixture agent build. No installed agent ran.

`python3 /Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/changes-v003.i0c3156l/launch.py`

## Revised decisions on 2026-12-13

Session `5c54016c917eb50098a2852a42518985` returned through event 31.
The reviewed revision was `2092ff1f4349d5394a6a3affd835e89dcf614708`.

- Accepted `unknown-feature-refused` (`89dc37cd-ec71-4883-b38a-44112d54056c`).

The handback at event 31 matches the frozen revision and each candidate fingerprint. The session ended and released the reviewed files at event 32.
