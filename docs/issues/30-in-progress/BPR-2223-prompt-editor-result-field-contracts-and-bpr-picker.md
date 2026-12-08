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
