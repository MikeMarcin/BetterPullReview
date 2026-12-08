---
schema: "implement-rfc.card.v1"
id: "BPR-2223"
title: "Features in the / picker, and the prompt editor's Result field and read-only contracts and addenda"
status: "In Progress"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M1","milestone_acceptance":"AC01, AC02, AC04, AC05, AC09","reconciled":"2026-12-07: the picker part named as its own slice; the Features list in Settings › Prompts already exists (BPR-2264)"}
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
