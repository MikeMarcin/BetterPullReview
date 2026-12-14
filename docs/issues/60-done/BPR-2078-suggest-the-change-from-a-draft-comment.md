---
schema: "implement-rfc.card.v1"
id: "BPR-2078"
title: "Suggest the change from a draft comment"
status: "Done"
rfcs: ["RFC-BPR-0118"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0006-suggest-the-change-from-a-draft-comment.md"}
depends_on: []
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"c74171d0d","evidence":{"kind":"command","detail":"core_suggest_change; application_suggest_change_public_path (offered on the draft field menu where the lines take a suggestion; one call through workshop_comment with suggest_change and exactly the lines)"}},{"criterion":"AC02","outcome":"pass","revision":"c74171d0d","evidence":{"kind":"command","detail":"application_suggest_change_public_path: the applying reply opens in the head pane; the draft body is unchanged until Keep change"}},{"criterion":"AC03","outcome":"pass","revision":"c74171d0d","evidence":{"kind":"command","detail":"core_suggest_change (every check, head moved first); course: one byte off and a sentence refused with their reasons, never shown in the code, reply readable as text"}},{"criterion":"AC04","outcome":"pass","revision":"c74171d0d","evidence":{"kind":"command","detail":"course: Keep change adds the block with the words as written; Undo restores the body exactly; no submission or target observation"}},{"criterion":"AC05","outcome":"pass","revision":"c74171d0d","evidence":{"kind":"command","detail":"application_agent_launch_policy; sqlite_workbench_settings_storage (31 to 32); qt_settings_window; stub reads system=1"}},{"criterion":"AC06","outcome":"pass","revision":"5020a8fe1c1971646202c47c5c74030b0fdeaeae","evidence":{"kind":"observation","detail":"Owner accepted suggest-change on the frozen build in session f4e6c14907ed453c50b29a1a83f25d9e. See BPR-2078 for decision IDs."}}]
---

# Suggest the change from a draft comment

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0118](../../rfcs/RFC-BPR-0118-turn-a-draft-comment-into-an-exact-suggested-change.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`.

The control on an eligible draft comment; the seventh comment-workshop operation; the structured reply and core's acceptance checks; the hand-over into RFC-BPR-0090's in-pane suggestion edit; the refusal and its reason; Undo; and its own built-in prompt, `review.suggest-change`. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests over every acceptance check: a differing range, one differing byte in the stated current text, an identical replacement, an out-of-bounds one and a change GitHub cannot take. A fixture agent producing an applying reply, a refused one and a reply that arrives after the head moved. The owner's look (AC06) is an attended review on a frozen build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/agent-assistance-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Built (right-click entry; RFC-BPR-0118 ledger). AC06's look waited only for the Ask model, and RFC-BPR-0128 (Auto-Verified) keeps the entry as it is, so the look can be filed now.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Parked on human-review (2026-12-07)

AC01 to AC05 pass. AC06 waited only for the Ask model, and RFC-BPR-0128
(Auto-Verified) kept the entry as it is, so the look can be filed: a frozen
tests-on build with the fixture agent, opened on a fixture whose draft
comment sits on lines that take a suggestion. One question:

> In the frozen build, right-click a draft comment and choose Suggest the
> change. Do the control, an applied suggestion (Keep change, then Undo) and a
> refused one with its reason all look and behave right? Accept, or Reject
> with what to change.

## Direct verification and owner review, 2026-12-12

The previous Fixture agent could answer only in prose. The new
`application_suggest_change_fixture_public_path` first reproduced that
refusal and then passed with a matching change to line 6 of renderer.cpp,
Keep change, Undo, a one-byte mismatch and an unstructured reply. The draft
survived both refusals. No submission or target observation occurred.
The original scoped writing course also passed. Two repeats with jitter
seed 3141874376 and time scale 3 passed. The frozen build opens the draft
on the added line after the Fixture agent is ready.

The `suggest-change` review is ready in
session `f4e6c14907ed453c50b29a1a83f25d9e`, through event 15.
The state lives at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/state`.
The frozen build at `/Users/jaeger/.attended-review-state/bpr-checks-20261212.Ez4DWUDw/review-samples-v001.nq6oa2o0` uses
`check-failure-v1` from `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.
No installed agent started. The decisions below supersede the initial review status.

## Owner review on 2026-12-13

Session `f4e6c14907ed453c50b29a1a83f25d9e` returned through event 52.
The reviewed revision was `5020a8fe1c1971646202c47c5c74030b0fdeaeae`.

- Accepted `suggest-change` (`61ae0cc9-d2dc-4acc-82a8-742cd6be8452`).
