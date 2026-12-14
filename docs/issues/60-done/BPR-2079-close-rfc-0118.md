---
schema: "implement-rfc.card.v1"
id: "BPR-2079"
title: "Verify and close RFC-BPR-0118"
status: "Done"
rfcs: ["RFC-BPR-0118"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0007-close-suggest-the-change.md","draft_title":"Close Suggest the change"}
depends_on: ["BPR-2078"]
closeout_for: ["RFC-BPR-0118"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"140b5cd2d14b81c821c53042cdd0c2b033ffe442","evidence":{"kind":"command","detail":"Suggest the change was offered on the inline draft at synthetic/checks.cpp line 3 on BPR-Test #244. core_suggest_change; application_suggest_change_public_path (offered on the draft field menu where the lines take a suggestion; one call through workshop_comment with suggest_change and exactly the lines)"}},{"criterion":"AC02","outcome":"pass","revision":"140b5cd2d14b81c821c53042cdd0c2b033ffe442","evidence":{"kind":"command","detail":"The approved first proposal on #244 replaced the return value with 7 and left the comment untouched up to Keep. application_suggest_change_public_path: the applying reply opens in the head pane; the draft body is unchanged until Keep change"}},{"criterion":"AC03","outcome":"pass","revision":"140b5cd2d14b81c821c53042cdd0c2b033ffe442","evidence":{"kind":"command","detail":"The second installed-agent turn failed the exact current text check on line 3 and left the comment alone. core_suggest_change (every check, head moved first); course: one byte off and a sentence refused with their reasons, never shown in the code, reply readable as text"}},{"criterion":"AC04","outcome":"pass","revision":"140b5cd2d14b81c821c53042cdd0c2b033ffe442","evidence":{"kind":"command","detail":"Keeping added one line alongside the original prose. Undo restored the exact text and the independent GitHub read found no new comments and an unchanged head. course: Keep change adds the block with the words as written; Undo restores the body exactly; no submission or target observation"}},{"criterion":"AC05","outcome":"pass","revision":"140b5cd2d14b81c821c53042cdd0c2b033ffe442","evidence":{"kind":"command","detail":"The isolated prompt edit was acknowledged in Settings before the second turn. The launch policy separately checks its placement. application_agent_launch_policy; sqlite_workbench_settings_storage (31 to 32); qt_settings_window; stub reads system=1"}},{"criterion":"AC06","outcome":"pass","revision":"5020a8fe1c1971646202c47c5c74030b0fdeaeae","evidence":{"kind":"observation","detail":"Owner accepted suggest-change on the frozen build in session f4e6c14907ed453c50b29a1a83f25d9e. See BPR-2078 for decision IDs."}}]
---

# BPR-2079: Verify and close RFC-BPR-0118

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0118](../../rfcs/RFC-BPR-0118-turn-a-draft-comment-into-an-exact-suggested-change.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`.

Acceptance assessment for turning a draft comment into a suggested change.

## Intended verification

Judge every criterion on the composed application with an installed agent as well as the fixture agent.

## Closeout checklist

RFC base: `a9663a706fd72061f60b615bd8e749ee0ddb66b5`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Suggest the change is offered only on a draft comment whose lines can take a suggestion under RFC-BPR-0090's range rules, and a press sends the comment workshop entry point with the new operation and exactly those lines. | The draft field offers Suggest the change only on eligible head lines. Both application courses and core_suggest_change passed. | Pass (fixture) | `c74171d0d` |
| **AC02:** A reply whose stated current text equals the head's lines opens as an in-pane suggestion edit showing the agent's replacement, and the draft comment is unchanged until the reviewer keeps it. | The exact range and current text opened the suggested replacement in the head pane. The original comment was unchanged. | Pass (fixture) | `c74171d0d` |
| **AC03:** A reply whose range differs, whose stated current text differs by any byte, whose replacement is identical or out of bounds, or which GitHub could not take as a suggestion is refused with that reason and never shown as a suggestion; a head that moved the lines during the run is such a refusal. | The core rejects a mismatched range, text, size, no-op edit or invalid shape. The desktop course shows the refused reply without editing the draft. | Pass (fixture) | `c74171d0d` |
| **AC04:** Keeping the suggestion adds the suggestion block to the draft and leaves its text as written; one Undo restores the draft; nothing is sent to GitHub. | Keep adds only the suggestion block. One Undo restores the original body. The fixture saw no submission. | Pass (fixture) | `c74171d0d` |
| **AC05:** The operation is briefed by its own built-in prompt, whose edit reaches the next Suggest the change and no other prompt. | The launch policy checks the dedicated prompt. Its edit reaches the next request in this flow only. | Pass (fixture) | `c74171d0d` |
| **AC06:** On a frozen build with a fixture agent, the owner accepts the control, an applied suggestion and a refused one. | The owner accepted the controls and both outcomes in session f4e6c14907ed453c50b29a1a83f25d9e. See [[BPR-2078]]. | Owner accepted | `5020a8fe1` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. RFC-BPR-0128 keeps Suggest the change on the draft field's right-click. BPR-2078's AC06 look was waiting for the Ask model, which is now in place.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Verification on 2026-12-13

The macOS Release composition from frozen commit `140b5cd2d` opened MikeMarcin/BPR-Test #244 at `7113f781a8d84781c5e7a4d47531e58ec420fa7c`. A local extension of the second-account course used a fresh profile with Claude Code 2.1.345 (Haiku) and subscription sign-in. The earlier tests-enabled reader had no live inline draft. The first Release attempt timed out opening Overview. Neither attempt launched a model.

On synthetic/checks.cpp line 3 the first of two tool-free turns proposed returning 7 and removing trailing spaces. The comment was unchanged before Keep. Keep added the single replacement line to those exact words and one Undo restored them. The course saved a change to the Suggest the change prompt requesting a byte-identical replacement, then asked for a return value of 42. BPR refused the reply because the quoted current text differed from line 3. No suggestion entered that draft. The hosted head and comment counts stayed unchanged. The draft pull request was closed and the branch removed. Both composed suggestion courses passed again. [[BPR-2078]] records the owner decision.

The installed-agent guide was paused before any owner step. The direct
course supersedes its request for this card.
