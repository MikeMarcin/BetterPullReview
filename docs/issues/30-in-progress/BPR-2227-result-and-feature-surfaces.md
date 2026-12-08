---
schema: "implement-rfc.card.v1"
id: "BPR-2227"
title: "Feature surfaces and flow controls with several prompts"
status: "In Progress"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2227--BPR-2227--f1dcd66966f6.json","milestone":"M1","milestone_acceptance":"AC03, AC07, AC09, AC14, AC15","reconciled":"2026-12-07: scope unchanged; the editable Features have no output surface and are out of it"}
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
