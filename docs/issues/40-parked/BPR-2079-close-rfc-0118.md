---
schema: "implement-rfc.card.v1"
id: "BPR-2079"
title: "Verify and close RFC-BPR-0118"
status: "Parked"
rfcs: ["RFC-BPR-0118"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0007-close-suggest-the-change.md","draft_title":"Close Suggest the change"}
depends_on: ["BPR-2078"]
closeout_for: ["RFC-BPR-0118"]
parked_on: "human-review"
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

Both macOS Suggest the change application courses passed again. The remaining exercise uses an installed agent to try the replacement, Keep, Undo and refusal after an isolated prompt edit.

The installed-agent exercise can spend provider usage. The guide uses
a separate live profile at `06ef6b826` and disposable test data. Its
launcher passed the self-test and offscreen startup check. No installed
agent was asked. The guide is active as `3a2fd1a6-47fb-4ec7-ac06-ce8224b35a03`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/installed/state`. Enter no credentials in the guide.
