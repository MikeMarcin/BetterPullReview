---
schema: "implement-rfc.card.v1"
id: "BPR-2150"
title: "Verify and close RFC-BPR-0125"
status: "Parked"
rfcs: ["RFC-BPR-0125"]
depends_on: ["BPR-2144","BPR-2145","BPR-2146","BPR-2147","BPR-2148","BPR-2149","BPR-2223"]
closeout_for: ["RFC-BPR-0125"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2144--BPR-2150--17b3cd6e7b65.json","milestone_plan":{"id":"bpr-2150-suggested-prompts","path":"docs/rfcs/plans/bpr-2150-suggested-prompts/milestone-plan.json"}}
parked_on: "human-review"
---

# BPR-2150: Verify and close RFC-BPR-0125

RFC base: `4bdf03b330388cb36b07bdabad6d8d66168eddca`.

## Closeout checklist

| Criterion | Result | Revision |
|---|---|---|
| **AC01:** With the shipped set and nothing stored, for every row of the inventory above the core offers the same names in the same order under the same facts, and each expansion, subject and entry point equals what is sent today. | Pass: `core_prompt_macro` on the candidate; [[BPR-2144]] (core-only preset at 4bdf03b33) | 5c00be457 |
| **AC02:** The scan reads `{name}` and `{{`, leaves every other brace alone, and refuses an unknown name and a name of another place with its position. A value that contains `{file}` is inserted as written. A value with a line break arrives as one line. An expansion over 16 KiB makes the macro not offered, with that reason. | Pass: `core_prompt_macro` on the candidate; [[BPR-2144]] | 5c00be457 |
| **AC03:** For each fact, "is" and "is not" each hold exactly for their value and neither holds when the fact is unknown. A subject or variable's need withholds the macro without a condition row. A fifth condition, a ninth pattern and an unterminated bracket are refused. | Pass: `core_prompt_macro` on the candidate; [[BPR-2144]] | 5c00be457 |
| **AC04:** With seven macros matching, the first five in order are offered as chips and two as More; equal inputs give equal offers and reasons. The tests run without `QApplication` in the `core-only` preset, and both architecture-boundary tests pass. | Pass: `core_prompt_macro` (links Core only), `architecture_boundaries`, `architecture_boundary_contract` on the candidate; core-only preset at 4bdf03b33 ([[BPR-2144]]) | 5c00be457 |
| **AC05:** On the fixture pull request, the Agent tab, a conversation and each kind of tour chat show exactly today's chips, and a click on each built-in sends a request equal, byte for byte, to today's. Neither widget nor `tour_chat_prompts` builds a prompt's text any more. | Pass: `qt_prompt_macro_chips` on the candidate; [[BPR-2145]] | 5c00be457 |
| **AC06:** For a macro whose name differs from its template, a click sends the expansion and not the name; Shift-click puts the expansion in the field with the caret at its end, sending nothing; typed words survive as before; a macro with `{cursor}` is put in the field by a plain click, the caret at the mark. | Pass: `qt_prompt_macro_chips` on the candidate | 5c00be457 |
| **AC07:** A chip's tooltip and accessible description hold the expansion and how to send or edit it. The turn shows the sent text under the macro's name, folded past six lines, and shows the same after a restart. | Pass (function): `qt_prompt_macro_chips` on the candidate. The sent turn's look is AC21's | 5c00be457 |
| **AC08:** With more than five matching, five chips and More prompts (n)… show, and a menu item sends or drafts as a chip does. A refresh that changes no name leaves keyboard focus on its chip. | Pass: `qt_prompt_macro_chips` on the candidate | 5c00be457 |
| **AC09:** On a direct send, a title containing `/some-skill` brings in no skill, and an expansion beginning `/model` changes no model and is sent as text. | Pass: `qt_prompt_macro_chips` on the candidate | 5c00be457 |
| **AC10:** A macro drafted with Shift, edited and sent keeps its subject and kind and shows its chip in the field; with the chip removed the same text is sent as a typed question. | Pass: `qt_prompt_macro_chips` on the candidate | 5c00be457 |
| **AC11:** Settings › Agents & context lists every macro under its place with its name, its sentence and its state in words. Turning one off removes its chip from an open window without a restart; a new order, made by drag and by keyboard, reaches the chips; both survive a restart. | Pass: `application_prompt_macros_public_path` on the candidate (Settings › Prompts replaced the roster, [[BPR-2179]]) | 5c00be457 |
| **AC12:** A profile whose store lacks the tables shows the shipped set. An unreadable store leaves the shipped chips working and Settings says edits are unavailable. A write from an older revision is refused and changes nothing. A row from a newer version is kept, named as such and never offered. | Pass: `sqlite_agent_setup_storage`, `application_prompt_macros_public_path` on the candidate | 5c00be457 |
| **AC13:** The suggestions toggle still hides every chip. Remove every agent and set up again changes no macro. Restore built-ins… returns the built-ins to shipped text, order and On after confirmation and keeps the reviewer's own. | Pass: `application_prompt_macros_public_path` on the candidate | 5c00be457 |
| **AC14:** Add prompt… makes a macro in a chosen place. Name, template, About, Ask as and conditions can be edited and saved. Duplicate copies one. Delete removes one of the reviewer's own and Undo returns it. A built-in cannot be deleted or moved and offers Reset to built-in once changed. Cancel with changes asks first. | Pass as remapped to Settings › Prompts (owner, 2026-11-16, [[BPR-2147]] superseded). Add, edit, Duplicate, Delete with Undo, Reset and built-ins not deletable are built (`qt_prompts_page`); Cancel has no place (owner default: every prompt saves as typed); *Ask as* is now the Result field, delivered by [[BPR-2223]] and accepted on December 13. | `7681e7369` |
| **AC15:** Insert and a typed `{` offer exactly the place's variables. Each case of the message table produces its sentence, and Save is unavailable exactly where the table says. The byte count is shown. | Pass (remapped): Insert and the `{` list, the validation messages and the byte count against 8,192 bytes on Settings › Prompts (`qt_prompts_page` on the candidate) | 5c00be457 |
| **AC16:** Waived by the owner on 2026-12-13 in [[BPR-2150]]. Keep the current editor. Live expansion against a pull request or sample values and a Shows now preview are no longer required. This waiver covers only the editor preview. The conditions on actual chips still apply. | Waived by the owner in the editor review below. | `7681e7369` |
| **AC17:** A macro with a path condition of `*.cpp` is a chip while a `.cpp` file is open and is absent for a `.md` file, through the shipped composition; its roster sentence states the condition. | Pass: `application_prompt_macros_public_path` on the candidate (a `*.cpp` path prompt made in Settings › Prompts is a chip with `renderer.cpp` open, absent with `docs/guide.md`); the roster sentence is remapped to the editor's condition row | 5c00be457 |
| **AC18:** The roster and sheet are completed by keyboard alone; a screen reader hears each row's name, place, state and On, each condition picker's label and one announcement a change; the section fits a 760 by 480 Settings window without sideways scrolling and uses no QSS. | Keyboard, fit and announcements pass in `qt_prompts_page` and `qt_settings_window`. The VoiceOver check is pending. | 7681e7369 |
| **AC19:** On a frozen build the owner accepts the roster. | Pass (remapped): the owner accepted Settings › Prompts in looks prompts-v001 to v004 ([[BPR-2179]] AC03), which replaced the roster | 970ec071c |
| **AC20:** On the same build the owner accepts the sheet. | Pass (remapped): the same looks accepted the prompt editor that replaced the sheet ([[BPR-2179]] AC03); the Result field's look is [[BPR-2223]]'s | 970ec071c |
| **AC21:** On the same build the owner accepts the chips, the tooltip and the sent turn. | Accepted in `rfc0125-chips-tooltip-turn` on the same build as [[BPR-2227]]. | 7681e7369 |
| **AC22:** A chip's menu opens by mouse and by the Menu key. Edit this prompt… opens Settings on that macro's sheet. Turn off removes the chip and Undo returns it. | Pass: [[BPR-2148]]; `qt_prompt_macro_chips` (`test_ac22_chip_menu`) and `application_prompt_macros_public_path` on the candidate | 5c00be457 |
| **AC23:** Typing `/` and letters lists skills only, as before. Typing `/p ` and letters lists this place's matching macros. Choosing one replaces the typed `/p …` with the expansion and sends nothing. `/model`, `/effort`, a typed `/skill-name` and an unchosen `/p …` behave as before. | Pass, with RFC-BPR-0129's amendment (`/` lists skills and Features): [[BPR-2148]]; `core_quick_ask`, `qt_prompt_macro_chips` (`test_ac23_slash_p`), `qt_skill_completion_keys` on the candidate | 5c00be457 |
| **AC24:** Export offers each of the reviewer's own prompts with its exact text under a new or existing pack, writes version 2 with the pack's ID, label and version and each prompt's UUID, and writes version 1 when none is chosen. Import matches by ID, never by name: an unmatched prompt is Added; a matched one not edited since the last import or export of that pack is updated in place with its On and placements kept; an edited one is a conflict, Replace or Keep mine; one the pack dropped is offered as Remove or Keep; an older pack version is flagged; prompts not from the pack are never changed. Duplicate mints a new UUID and drops the pack link. Import applies all chosen or none, refuses after a concurrent edit and launches nothing. A version 1 file imports as before. An item naming an unknown place, About, fact or variable, or with an ID that is not a UUID, is listed as unsupported and not applied. | Pass: [[BPR-2149]] at 19918b9a7 (owner waived the look); `core_prompt_pack` on the candidate | 5c00be457 |
| **AC26:** A pack exported from one profile and imported into a clean profile adds every prompt; re-importing a later version of that pack updates them in place and leaves the profile's other prompts unchanged. | Pass: [[BPR-2149]] at 19918b9a7; `core_prompt_pack` on the candidate | 5c00be457 |
| **AC25:** `docs/ux/ai-experience.md` and the feature allocation in `docs/architecture/system-architecture.md` describe suggested prompts as macros, the amendments above are applied to their RFCs, and the documentation gate passes. | Pass: `docs/ux/ai-experience.md` (Suggested prompts are macros) and the feature allocation's Suggested prompts row; amendments recorded on RFC-BPR-0102, RFC-BPR-0107, RFC-BPR-0119 and [[BPR-1934]]; documentation gate clean | 5c00be457 |

## Outcome and work

AC25 and closeout of AC01-AC24: update `ai-experience.md` and the system
architecture, apply the amendments to RFC-BPR-0102, RFC-BPR-0107 and
BPR-1934, run the documentation gate.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Closeout. Needs refreshing: AC14-AC21 should be remapped onto the Prompts section the owner accepted (BPR-2179, BPR-2185) rather than the RFC's original sheet.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closeout round (2026-12-08): not closed

Judged against main at dd0529a82, after [[BPR-2222]], [[BPR-2223]] and
[[BPR-2227]] reshaped prompts (the Result replaced *Ask as*; `/` lists
Features; Feature blocks on the Agent tab). The card is still the
closeout; the hygiene audit's remap of AC14 to AC21 onto Settings › Prompts
is applied in the checklist above (owner, 2026-11-16: [[BPR-2147]] closed
as superseded by [[BPR-2179]], [[BPR-2185]] and [[BPR-2209]]).

Done this round: [[BPR-2148]] (AC22, AC23); AC17 through the composed
window; AC25's documentation and amendments (RFC-BPR-0102, RFC-BPR-0107,
RFC-BPR-0119, [[BPR-1934]]); every functional course re-run on 5c00be457.

## Direct checks on 2026-12-13

All 11 prompt, Settings and public-path courses passed on the source frozen
at `7681e7369`. RFC-BPR-0125 stays In Progress.

- AC14 awaits the Result field judgment in [[BPR-2223]]. AC16 is a separate
  choice, `preview-availability`, in the same session `193f6a840e3007b35ce8b35d83ebcf53` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/editor/state`.
- AC18 now announces a save, refusal or conflict once. A move gives the
  position and place. The wizard `cbd4045d-3dce-4fec-a70f-96dee1f002bc` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/speech/state`
  is open for the prompt and condition labels and the spoken move result.
- AC21 has a separate `rfc0125-chips-tooltip-turn` question in the
  session `752a742e46431374ed82f4261d0058eb` at `/Users/jaeger/.attended-review-state/bpr-prompts-20261213.I0qwreyu/answers/state`.
  [[BPR-2227]] records the frozen build, hash and launch command.

The card can close once its dependencies and these checks are resolved.

## Owner review on 2026-12-13

Session `193f6a840e3007b35ce8b35d83ebcf53` returned through event 40.
The reviewed revision was `7681e73692ef90e38658b47cf2dca3ea3909312c`.

- Selected “Keep the current editor and waive the preview” for `preview-availability` (`1454d550-df6d-4fc8-8b7a-9ab65720f89e`).

Session `752a742e46431374ed82f4261d0058eb` returned through event 83.
The reviewed revision was `7681e73692ef90e38658b47cf2dca3ea3909312c`.

- Accepted `rfc0125-chips-tooltip-turn` (`ba0081e1-2e6b-4031-bbf4-219a8bc97dcf`).

AC14's Result field was accepted in decision
`280a4872-07a0-46a1-9e64-5d9ee40ac667` in the editor session.
The owner waived AC16. AC21 passes on the reviewed version. All seven card dependencies are now Done, including [[BPR-2223]].
The keyboard, accessible names, descriptions and announcement checks pass.
Only the AC18 VoiceOver steps remain. The three questions in the existing
speech guide are unanswered. Keep RFC-BPR-0125 open for the spoken result.
