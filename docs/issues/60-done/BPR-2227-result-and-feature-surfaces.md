---
schema: "implement-rfc.card.v1"
id: "BPR-2227"
title: "Feature surfaces and flow controls with several prompts"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2227--BPR-2227--f1dcd66966f6.json","milestone":"M1","milestone_acceptance":"AC03, AC07, AC09, AC14, AC15","reconciled":"2026-12-07: scope unchanged; the editable Features have no output surface and are out of it","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
acceptance: [{"criterion":"AC03","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"command","detail":"core_prompt_results, application_agent_launch_policy and application_feature_block_surfaces_public_path verify the Agent tab contracts. The Thread claims path is recorded above."}},{"criterion":"AC07","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"command","detail":"application_feature_block_surfaces_public_path covers the three boxes, their actions, highlighted suggestions, and missing and malformed blocks."}},{"criterion":"AC09","outcome":"pass","revision":"c699398bdfffc341a9d878146f4ba2fbb498d8f4","evidence":{"kind":"observation","detail":"The owner accepted missing-and-malformed-note, proposed-fix-box on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card. The composed macOS course also reads names and explanations from QAccessible."}},{"criterion":"AC14","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"command","detail":"qt_enhance_control, core_prompt_results and application_enhance_comment_note_public_path verified prompt eligibility, order and replacement on Use suggestion."}},{"criterion":"AC15","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"command","detail":"application_feature_block_surfaces_public_path leaves an undeclared block as plain code with no action."}}]
---

# Feature surfaces and flow controls with several prompts

RFC-BPR-0129 milestone M1, the output surfaces ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md)).

None of this exists yet. The two editable Features ([[BPR-2264]],
[[BPR-2270]]) shape wording and labels and unlock no block, so they have no
surface here. Draft comment on a whole answer, a report item and Draft all
([[BPR-2219]], [[BPR-2258]]) stay as they are; the Suggested comment block
adds a Draft comment beside them.

## Scope

- **Suggested comment.** A Draft comment on the block itself, beside the
  answer's own keep action (RFC-BPR-0127). The draft's body is the block's
  text, at the block's place, read through `read_agent_comment_suggestion`
  like every other draft, so its label is the agent's ([[BPR-2270]]).
- **Suggested change.** A suggestion block, kept as a draft comment's
  suggestion at its lines.
- **Proposed fix.** A diff that can be copied, with Apply disabled and
  naming its reason until RFC-BPR-0115 exists (Q4).
- **Missing blocks.** An omitted or malformed declared block is noted on
  its item; the rest of the Result presents.
- **Flow controls.** A control whose flow has several prompts (the Enhance
  menu first) offers each by name, the shipped one first (owner, Q5).
  Placements follow the Result: a person's Rewrite text prompt appears in
  the Enhance menu and in no chat.
- **Design.** Load `frontend-design:frontend-design` first and say so in
  the report.
- **The owner's look.** A frozen Fixture-agent build whose fixture answer
  carries each Feature block, plus a person's second Rewrite text prompt, in
  a fresh short session with one Accept/Reject for each criterion. The look
  is filed, not waited on.
- **Carried from [[BPR-2222]] (2026-12-07).** Core decides every block:
  `core::read_feature_blocks(answer, declared)` (place, action, the
  `undeclared`/`unclosed`/`empty`/`bad_place`/`no_place`/`not_a_patch`
  problems and the declared Features with no block),
  `core::feature_block_keep` and `core::proposed_fix_apply_refusal` (Q4);
  `application::declared_block_features(result, ownTexts)` gives the
  declared set for a turn. This card presents them. It also owns what
  BPR-2222 left until a surface exists: the Fixture agent's answers (for
  every Agent tab Result, one with no format guidance; with and without each
  Feature's block; a malformed block; an undeclared block), the composed
  Fixture-agent course for AC03 on the Agent tab Results (Answer, Findings
  report, Report, Thread claims) and AC15's presented half (an undeclared
  block is plain code with no action), and the shipped Agent tab prompts'
  Feature references from the per-ID table (AC08's last clause).

## Acceptance

RFC-BPR-0129 AC03 (the Agent tab Results), AC07, AC09 (these surfaces),
AC14, AC15 (an undeclared block presented as plain code).

## Delivered (2026-12-08)

Design: `frontend-design:frontend-design` loaded first. A block is dressed in
the answer's own framed code box rather than a new card: the box header
names the Feature in ink and its place in the muted role, and its one action
sits before Wrap and Copy as a quiet text button. A Proposed fix keeps the
diff colouring and offers Apply disabled. A missing or unreadable block is
one quiet line under the answer. Enhance shows a menu only when there is
more than one prompt.

- **Feature blocks on the Agent tab.** A turn fixes its Result and declared
  Features when it is sent (`application::agent_tab_turn_declaration_of`,
  `declared_block_features`; the host builds the request from the same
  declaration). On the answer, `core::read_feature_blocks` decides each block
  and `core::feature_blocks_by_fence` says which drawn fence is which
  (`markdown_body_view::set_code_block_dresser`,
  `markdown_code_block_dress`). A **Suggested comment** offers Draft comment
  at its place, or Keep local where `core::feature_block_keep` says no line
  takes a draft; a **Suggested change** offers Draft suggestion, which drafts
  a `suggestion` at its lines; a **Proposed fix** (`bpr-proposed-fix` now
  reads as a diff) offers Apply disabled with
  `core::proposed_fix_apply_refusal` as tooltip and accessible
  description, and Copy copies the patch. Each keep runs the host's own
  paths (`act_on_feature_block`: the finding draft path with the block's
  text, `draft_agent_answer`, `save_agent_note`); the button reads
  Drafting…, then Drafted or Kept, and a refusal is said under the answer.
  The answer's own Draft stays beside them.
- **Missing and malformed.** Under the answer (`agentTurnFeatureNote`):
  "The agent gave no Suggested comment." or "The agent's Proposed fix could
  not be used: …"; the block offers nothing and the rest presents.
- **Undeclared (AC15 presented).** A block whose Feature the turn did not
  declare is a plain code box with no action and no note.
- **Results (AC03).** A suggested prompt's Result rides the question
  (`agent_question::Result`, `macro_send::Result`); a Report or Thread claims
  prompt carries its Result's class 3 contract
  (`core::agent_tab_result_contract`, also in the editor's Also sent), so a
  prompt whose text says nothing of the form still answers in it.
- **Flow controls (AC14).** `core::flow_of_result` (Rewrite text is
  Enhance's), `core::prompt_result_authorable` (a person's own prompt may
  choose it; a shipped one keeps to its place's Results),
  `core::flow_prompt_choices` (the shipped Enhance first, then each own
  prompt turned on, once) and `prompt_unmet::in_flow` (never a chip).
  Enhance on a comment, reply or Local comment offers them by name
  (`enhancePromptMenu`); the chosen prompt's text runs in place of the
  Enhance writing hook, and a prompt gone or changed meanwhile is refused by
  name. Settings › Prompts says where such a prompt is offered.
- **Shipped prompts (AC08's last clause).** Review this pull request and
  Review {file} (and Review commits) end with their Suggested comment and
  Suggested change references (revision 3); What could this change break?
  names a Suggested change and Draft a reply a Suggested comment
  (revision 2).
- **Fixture agent.** The plain answer carries each declared block; "leave
  out the blocks", "malformed blocks" and "undeclared block" vary it; a
  Report or Thread claims contract gets an answer in that shape. Canned
  reports and reviews are unchanged.
- **Look seeding.** `--attended-feature-blocks` gives a fresh profile four
  chips (Every Feature block, A block left out, Malformed blocks, An
  undeclared block) and a second Rewrite text prompt, Make it formal.
- **Ending.** A turn's blocks are dressed, and its note said, when the turn
  ends, also when the whole answer arrived while it was still working (the
  hostile course found it, jitter seed 2227).

## Evidence

Implementation revisions 60e5b8deb, 97f2db7e4; pins resealed in 85dd1ee88.
Commands from the worktree, build `dev`:

| Criterion | Check | Result |
|---|---|---|
| AC03, AC07, AC15 (composed, Agent tab) | `ctest --preset dev -R '^application_feature_block_surfaces_public_path$'` (Fixture agent on nested-folders #21: a typed question naming three Features gets three boxes; Draft comment drafts at `renderer.cpp:12–13`, Draft suggestion drafts a suggestion, Apply is disabled naming its reason, the answer's Draft stays; a left-out and a malformed block are noted; an undeclared block is plain code; own Findings report and Report chips answer as a report with its verdict) | Passed |
| Same, hostile | `python3 scripts/run_test_suite.py --preset dev --tests-regex '^application_feature_block_surfaces_public_path$' --jitter-seed 2227 --time-scale 3 --contend 2 --font-stretch 125`, then `--jitter-seed 9041` | Passed (seed 2227 failed before 97f2db7e4) |
| AC03 (contracts) | `ctest --preset dev -R '^core_prompt_results$'` (`test_agent_tab_result_contracts`) and `application_agent_launch_policy` | Passed |
| AC03 (Thread claims) | `application_returning_review_addressed_public_path` (unchanged) with the core contract test | Passed |
| AC14 | `ctest --preset dev -R '^(qt_enhance_control|application_enhance_comment_note_public_path)$'` (several prompts offered by name, shipped first; Make it formal applies; never a chip) and `core_prompt_results` (flow, authorable, turned off) | Passed |
| Fixture agent | `ctest --preset dev -R '^fixture_agent_answers$'` | Passed |
| Regression | `core_(agent_question|markdown_code|prompt_surfaces|prompt_macro|prompt_editor|prompt_pack|quick_ask)`, `application_(prompt_macro_host|agent_keep_action_public_path|review_report_public_path|follow_up_public_path|writing_delivery|ask_menu_public_path|prompt_macros_public_path)`, `qt_(prompt_macro_chips|prompts_page|markdown_code_*|markdown_body_1_0|conversation_cards_view|agent_turn_fix|agent_finding_cards_retained|chat_transcript_view|agent_report_view|ask_menu)`, the workbench window tests | Passed |
| Composition and boundaries | `application_review_round_trip_composition_contract` (production manifest pin resealed), `architecture_boundaries`, `architecture_boundary_contract`, `core_boundary_contract`, `core_dependency_boundary` | Passed |
| Gates | `_coding-standard/scripts/format.py` on every touched C++ file, `scripts/verify_test_waits.py`, `scripts/verify_documentation.py --root .` | Clean |

AC09's owner acceptance waits on the look below.

## Owner review opened 2026-12-13

Frozen `7681e73692ef90e38658b47cf2dca3ea3909312c` runs the Fixture agent
on `nested-folders-v1` with `--attended-feature-blocks`. The launcher
passed its offline check. Executable SHA-256
`59b2270c7e748222823fa537179388b507c690771a4e1a45e0f8ff47c2d85e85`.

Launch with `python3 /Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/prompts-v002.3lk3jgvx/launch.py`.

The session `752a742e46431374ed82f4261d0058eb` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/answers/state`
has ended. Each judgment has its own protected candidate.
The separate wizard `cbd4045d-3dce-4fec-a70f-96dee1f002bc` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/speech/state`
is active for the spoken names and the reason Apply is unavailable.
[[BPR-2150]] uses the same build for the chips and sent turn.

1. `suggested-comment-box` (AC07, AC03): the Every Feature block chip. The
   Suggested comment is the answer's code box, headed with its Feature and
   place, offering Draft comment beside Wrap and Copy; pressing it drafts at
   `renderer.cpp:12–13` and reads Drafted.
2. `suggested-change-box` (AC07): the same answer's Suggested change offers
   Draft suggestion; the draft is a `suggestion` at its lines.
3. `proposed-fix-box` (AC07, Q4): the same answer's Proposed fix is a
   coloured diff with Apply disabled, its tooltip naming why; Copy copies the
   patch.
4. `missing-and-malformed-note` (AC07): the A block left out and Malformed
   blocks chips. One quiet line under the answer names the block that did
   not come or could not be used; the rest presents.
5. `undeclared-plain-code` (AC15): the An undeclared block chip. The block
   is a plain code box with no action and no note.
6. `enhance-prompt-menu` (AC14): Enhance on a comment draft opens a menu,
   the shipped prompt first, then Make it formal; choosing Make it formal
   rewrites with it; it is never a chip on the Agent tab.
7. `keyboard-and-names` (AC09): Tab reaches each available action and
   the Enhance menu. The VoiceOver check is in the wizard above.

## Owner review on 2026-12-13

Session `752a742e46431374ed82f4261d0058eb` returned through event 83.
The reviewed revision was `7681e73692ef90e38658b47cf2dca3ea3909312c`.

- Accepted `enhance-prompt-menu` (`e81c2b1f-2af7-46dd-94d7-9c4173b8335b`).
- Accepted `keyboard-and-names` (`b6b19034-d51c-46da-838e-21f1e6848a20`).
- Rejected `missing-and-malformed-note` (`ef4197f8-e3a9-45ea-ab54-29e328b1ef05`).
- Rejected `proposed-fix-box` (`256097b0-c95c-48fd-ac73-953b811ee80b`).
- Accepted `suggested-change-box` (`c9a652ea-2d68-4b83-b89b-fa486a453fd9`).
- Accepted `suggested-comment-box` (`5a589882-91a9-4676-a42d-8f0cd2ae6352`).
- Accepted `undeclared-plain-code` (`329802a8-5715-4992-9e76-ce5a3e1b0a30`).

The original review closed. The second review covered the revised
warnings. Missing and malformed answers have a short, colored disclosure.
The details are available on demand. A focusable warning triangle beside
disabled Apply gives its reason. Copy remains available.

The owner also requested two improvements on accepted items. Suggested
changes use the existing syntax renderer for their file. Enhance offers
Make it shorter after the default rewrite. This goes through the same
writing controls and waits for Use suggestion. A personal prompt is checked
again at dispatch. Reopening Enhance reuses its menu so a second choice
cannot pick up a hidden menu from an earlier edit.

On macOS, `application_feature_block_surfaces_public_path` checks the
warning disclosures, focus, reason, C++ format spans and the resulting
draft. `application_enhance_comment_note_public_path` initially failed
when the menu was dismissed and immediately triggered in one event.
After matching normal dismissal the test exposed a stale menu. With that
fixed it passed normally and with jitter seed 3141874376, time scale 3
and font stretch 125. The fixture saw one request and the original draft
remained until Use suggestion. The eight focused Mac checks passed.

The existing speech guide still uses the reviewed image for its original
spoken names. No VoiceOver result is inferred here.

## Follow-up on 2026-12-13

The owner’s earlier acceptances stand. The revised questions are
`missing-and-malformed-note`, `proposed-fix-box` in session `5c54016c917eb50098a2852a42518985`
at `/Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/returned/state`.
All six questions were ready and protected at event 18.
The launcher’s offscreen check passed at `2092ff1f4349d5394a6a3affd835e89dcf614708`.
This is a Fixture agent build. No installed agent ran.

`python3 /Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/changes-v003.i0c3156l/launch.py`

## Revised decisions on 2026-12-13

Session `5c54016c917eb50098a2852a42518985` returned through event 31.
The reviewed revision was `2092ff1f4349d5394a6a3affd835e89dcf614708`.

- Accepted `missing-and-malformed-note` (`46c632b9-2da2-4912-9f8b-5d7df76e7e04`).
- Accepted `proposed-fix-box` (`2baa3191-d830-45d0-9cdb-76c5f9dd70a4`).

The handback at event 31 matches the frozen revision and each candidate fingerprint. The session ended and released the reviewed files at event 32.


## Accessibility verification on 2026-12-13

The owner accepted keyboard access and naming, then both revised
warnings. The composed test reads the accessible objects through Qt.
Draft comment, Draft suggestion, the explanation beside Apply, and both
warning disclosures expose their names. The explanation and the missing
block disclosure expose the same details as the visible controls.
The course passed on macOS. These observations cover this card’s AC09.
They make no claim about speech. The separate VoiceOver guide remains
open, including the spoken result of moving a prompt in [[BPR-2150]].
