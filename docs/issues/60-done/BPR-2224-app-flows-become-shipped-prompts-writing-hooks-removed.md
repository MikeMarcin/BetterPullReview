---
schema: "implement-rfc.card.v1"
id: "BPR-2224"
title: "Every app flow is a shipped flow.* prompt; the hooks editor and review-skill panel removed, edits saved then dropped, the next Profile Settings version"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2222", "BPR-2223", "BPR-2227"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M2","milestone_acceptance":"AC03, AC04, AC10, AC11, AC12","reconciled":"2026-12-07: hook list brought to the 18 of today (BPR-2274, BPR-2357, BPR-2379); exchange version brought to Profile Settings 5; owner decided Q7 on 2026-12-13","owner_question":"RFC-BPR-0129 Q7","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
acceptance: [{"criterion":"AC03","outcome":"pass","revision":"cd135b2de4e1ae7c94d5b96e6032de838901f5b6","evidence":{"kind":"command","detail":"Fixture agent process and production decoders checked one-sentence guidance. Both desktop self-review and feedback checks passed after attaching the fixed contract at composition."}},{"criterion":"AC04","outcome":"pass","revision":"cd135b2de4e1ae7c94d5b96e6032de838901f5b6","evidence":{"kind":"command","detail":"application_agent_launch_policy compared framed payloads, guidance, contracts and grants for four families, five protocols and four grant combinations. qt_settings_window checked each preview."}},{"criterion":"AC10","outcome":"pass","revision":"cd135b2de4e1ae7c94d5b96e6032de838901f5b6","evidence":{"kind":"command","detail":"The Settings and desktop tests exercised the 26 flow prompts, reversion during a save, and turn admission interleaved with presentation updates. Both failed regressions passed after their fixes."}},{"criterion":"AC11","outcome":"pass","revision":"b82c847dc62883476498a5835d65f7e4cf3ed664","evidence":{"kind":"command","detail":"SQLite and startup recovery exercised cancellation, failed writes, retry and notice acknowledgement. The frozen Fixture-agent startup showed the three saved copies."}},{"criterion":"AC12","outcome":"pass","revision":"b82c847dc62883476498a5835d65f7e4cf3ed664","evidence":{"kind":"command","detail":"core_agent_configuration, core_prompt_pack, core_workflow, sqlite_agent_configuration_storage, sqlite_prompt_pack_storage and qt_agent_configuration_dialogs passed for Profile Settings 6 and supported legacy imports."}}]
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
  `feature.*` IDs. Read versions 3–5 as decided below.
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

## Profile Settings compatibility (RFC-BPR-0129 Q7)

Read versions 3–5. Import supported items as before. Preserve retired
writing hook and review skill edits in Downloads and name each saved file
in the notice. The new export uses the next Profile Settings version.

## Owner review on 2026-12-13

Session `193f6a840e3007b35ce8b35d83ebcf53` returned through event 40.
The reviewed revision was `7681e73692ef90e38658b47cf2dca3ea3909312c`.

- Selected “Read versions 3–5 and preserve retired edits separately” for `older-settings-import` (`ec2f07ee-ea6a-4bf7-b701-fda2752bbc64`).

## Acceptance

RFC-BPR-0129 AC03 (the flow Results), AC04 (for every flow), AC10, AC11, AC12 as amended by Q7.

## Recovery and exchange, 2026-12-13

`ec5a8b458` introduced stable flow IDs and profile storage. `b82c847dc`
added Profile Settings 6 and the recovery path. Six focused checks passed,
including the older imports, cancellation, a SQLite write failure, retry,
and reload. The offscreen startup course reached the notice after saving
three edits. The frozen launcher passed its own check.

The notice awaits owner review in session `d56428e671a942d171fafc2ead71ffd0`
at `/Users/jaeger/.attended-review-state/bpr-saved-prompts-20261213.8vIrbD8a/notice/state`. The reviewed build is `b82c847dc62883476498a5835d65f7e4cf3ed664`.
The session served its protected candidate at event 3. The decision below
covers the saved-edits notice.

## Returned decisions on 2026-12-13

Session `d56428e671a942d171fafc2ead71ffd0` returned through event 6.
The reviewed revision was `b82c847dc62883476498a5835d65f7e4cf3ed664`.

- Accepted `saved-prompt-edits` (`bd075a67-9a78-4421-9a24-85cf57792915`).

I verified the decisions against the original fingerprints. The session
released its candidates at event 7 and the host stopped.

This accepts the saved-edits notice for AC09. The remaining surface
checks are tracked on [[BPR-2226]].

## Delivery verification on 2026-12-13

At `cd135b2de` the editor and request builders use the same 26 shipped
prompts. Guidance, Result contracts and editable Features are separate.
The old hooks list and separate review skill editor are gone. RFC-BPR-0092,
RFC-BPR-0107, RFC-BPR-0118 and RFC-BPR-0128 record the changes.

- AC03. The Fixture agent course replaced guidance with one sentence
  and parsed the replies through the production readers. Desktop checks
  covered findings, feedback, report tabs, thread claims, workshops,
  local checks, tour writing and suggested changes. Two callers lost the
  fixed format on direct sends. Attaching it when composing self-review
  and feedback requests fixed both desktop failures.
- AC04. The launch policy test compared the route, instructions and
  framed payload for four families, five protocols and four combinations
  of the folder and build permissions. It checked all 19 supported
  combinations and 61 refusals. Settings checks covered fixed Results,
  the editable words and the read-only instructions.
- AC10. Fourteen focused checks passed on macOS. The stress run at 125%
  font stretch with two contenders, time scale 3 and seed 2224 passed
  11 of 12. A quiet update could consume a declaration before the turn
  began. The new interleaving check failed before the fix. It and the
  failing Feature desktop course both passed under the same stress after
  the fix. All five architecture and composition checks passed. So did
  the four tour CLI checks. The tracked pr-tour package passed separately.
  The local MASK installation differs from that package and the package
  equality test also failed on the earlier revision.
- AC11 and AC12. See the recovery and exchange record above. The Q7
  decision and the notice decision are recorded separately.

The board and documentation checks passed with all 88 documentation
tests. Clang-format 22 checked 348 C++ paths changed in the round.
