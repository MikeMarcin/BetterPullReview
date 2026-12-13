---
schema: "implement-rfc.card.v1"
id: "BPR-2224"
title: "Every app flow is a shipped flow.* prompt; the hooks editor and review-skill panel removed, edits saved then dropped, the next Profile Settings version"
status: "Backlog"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222", "BPR-2223", "BPR-2227"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M2","milestone_acceptance":"AC03, AC04, AC10, AC11, AC12","reconciled":"2026-12-07: hook list brought to the 18 of today (BPR-2274, BPR-2357, BPR-2379); exchange version brought to Profile Settings 5; owner question Q7 open","owner_question":"RFC-BPR-0129 Q7","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
---

# Every app flow is a shipped flow.* prompt; the hooks editor and review-skill panel removed, edits saved then dropped, the next Profile Settings version

RFC-BPR-0129 milestone M2 ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md), "Every prompt, by ID").

## Today

`core::writing_hook` has 18 hooks, edited in `writing_hooks_panel.cpp`
(Settings › Prompts, System filter): `tour.outline`, `tour.stop-comment`,
`review.feedback`, `enhance.tour-stop`, `enhance.writing`,
`review.suggested-comment`, `local.description`, `local.discussion`,
`local.commit-message`, `review.latest-upload`, `review.proposed-fix`,
`review.explain-file`, `review.suggest-change`, `local-draft.run-check`,
`review.update-from-target` ([[BPR-2357]]), `agent.reconcile-move`
([[BPR-2379]]), and the editable Features `feature.writing-style` and
`feature.comment-labels`. `tour.problem` and `tour.solution` were retired
by [[BPR-2274]]. Profile Settings is version 5, which reads versions 3 and 4
([[BPR-2301]], [[BPR-2486]]).

## Scope

- **Shipped prompts.** Every row of the RFC's per-ID table marked fixed
  becomes a `flow.*` shipped prompt with its fixed Result, including the two
  rows added on 2026-12-07 (`flow.review.update-from-target`,
  `flow.agent.reconcile-move`, both Answer), the Typed question, Draft tour
  (`bpr.tour-draft.v2`), the tour chats, the workshop prompts and the local
  discussion. Guidance moves into each prompt's editable text, format rules
  into contracts. `report-templates.md` and `review.suggested-comment` are
  split as the RFC says. The workshop's label helper keeps choosing its own
  guidance; `comment-labels` is separate ([[BPR-2270]], narrowing O3).
- **The editable Features stay.** `writing-style` and `comment-labels` are
  not flow prompts: keep their storage, their Features heading and their
  `feature.*` exchange IDs, and move that heading into whatever replaces the
  hooks panel.
- **Removed.** The hooks panel and its System list as the flows' editor,
  `writing_hook_settings.Overrides` for the flow hooks, the review skill's
  panel, and `bpr tour hooks` entries for flow hooks that no longer exist.
- **Dropped edits.** Save each flow-hook override and any edited review
  skill copy to a file in Downloads and store their names first (owner, O4);
  then delete them and show the one-time notice. If saving fails, nothing is
  deleted. Load `frontend-design:frontend-design` for the notice, and file an
  owner look at it.
- **Exchange.** The next Profile Settings version (6 at this writing), with
  flow prompts under `flow.*` IDs and the editable Features under their
  `feature.*` IDs. How it treats older files waits on Q7 below.
- **Amendments.** Record the RFC-BPR-0092, 0107, 0118 and 0128 amendments.
- **Carried from [[BPR-2222]] (2026-12-07).** The catalog
  (`core/prompt_results.hpp`) names each flow Result and its contract; the
  Writing contract is already split per Result
  (`application::writing_application_contract(hook)`). While the review
  skill is still whole, the Findings report and Report contracts ride
  `brief.ReportFormat` (`report-templates.md`) and the Agent tab family
  contract (`core::agent_tab_contract`) repeats rules the skill also states:
  split them here. AC03 for the flow Results (a flow prompt whose text is one
  sentence with no format guidance) and AC04's captured request for every
  family, agent kind and grant need the flows as prompts, so they are
  verified here.

## Owner question (RFC-BPR-0129 Q7, open)

The 2026-11-16 decision ("tick the version and dont support older builds. We
havent even released prompt export properly yet") assumed export was
unreleased. Profile Settings has since shipped, and version 5 still reads
versions 3 and 4. When flow prompts move to `flow.*` IDs in the next
version, should the new build **refuse** every older file, as decided, or
**read** versions 3 to 5, dropping their writing-hook and review skill items
with the same save-to-Downloads and notice as other dropped edits (O4) and
importing everything else as today?

The exchange slice waits on the answer; the rest of the card does not.

Asked as `older-settings-import` in the protected session `193f6a840e3007b35ce8b35d83ebcf53` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/editor/state`
on 2026-12-13. The decision is pending.

## Acceptance

RFC-BPR-0129 AC03 (the flow Results), AC04 (for every flow), AC10, AC11, AC12 (its version number read
as the next Profile Settings version, and its refusal of older files as Q7
decides).
