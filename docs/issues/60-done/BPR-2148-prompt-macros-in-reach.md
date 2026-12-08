---
schema: "implement-rfc.card.v1"
id: "BPR-2148"
title: "Suggested prompt macros: chip menu and /p in the popup"
status: "Done"
rfcs: ["RFC-BPR-0125"]
depends_on: ["BPR-2147"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2144--BPR-2150--17b3cd6e7b65.json","milestone_acceptance":"AC22-AC23","judged":"2026-12-08 against dd0529a82: still valid; Edit this prompt… opens Settings › Prompts, and `/` lists skills and Features under RFC-BPR-0129's amendment"}
acceptance: [{"criterion":"AC22","outcome":"pass","revision":"5c00be457","evidence":{"kind":"command","detail":"qt_prompt_macro_chips test_ac22_chip_menu; application_prompt_macros_public_path"}},{"criterion":"AC23","outcome":"pass","revision":"5c00be457","evidence":{"kind":"command","detail":"core_quick_ask test_prompt_names_after_slash_p; qt_prompt_macro_chips test_ac23_slash_p; qt_skill_completion_keys"}}]
---

# Suggested prompt macros: chip menu and /p in the popup

A chip's context menu (Edit this prompt..., Turn off with Undo, Suggested prompts settings...) and prompts in the popup after `/p ` (owner Q6); `/` alone still lists skills only.

## Acceptance

RFC-BPR-0125 AC22-AC23.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: chips have no context menu ('Edit this prompt', 'Turn off'), and there is no `/p ` popup. Needs refreshing: Edit this prompt should open Settings > Prompts (BPR-2179).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Judged against main (2026-12-08, dd0529a82)

Verdict: **still valid, rescoped**. [[BPR-2222]], [[BPR-2223]] and
[[BPR-2227]] reshaped prompts (a Result in place of *Ask as*, Features in
the `/` picker, Feature blocks on the Agent tab) but left the chips
(`agent_suggestion_list`) without a menu and `/p ` as plain text. Two
refreshes, both from later owner decisions:

- **Edit this prompt…** opens Settings › Prompts on the prompt
  ([[BPR-2179]]); the RFC's sheet was superseded ([[BPR-2147]]).
- **`/` alone** lists skills *and Features* (RFC-BPR-0125's amendment of
  2026-11-16, [[BPR-2223]]), not skills only. `/p ` and letters list
  prompts; that part of AC23 stands as written.

Nothing here waits on the parked looks of [[BPR-2223]] or [[BPR-2227]].

## Delivered (2026-12-08)

Design: `frontend-design:frontend-design` loaded first; the surfaces keep
the native grammar (a standard `QMenu`, the status bar, the completer's own
row delegate), no QSS.

- **A chip's menu (AC22).** `agent_suggestion_list` opens it on a chip of
  the profile's prompts (`agent_suggestion::Editable`; the host's own
  returning questions have none) by right-click, the Menu key or
  Shift+F10: Edit this prompt…, Turn off, Suggested prompts settings…. The
  Agent tab and the tour chat hand it to the window
  (`workbench_window::act_on_prompt_chip`): Edit opens Settings › Prompts on
  the prompt (`prompts_page::reveal_prompt`: library unfiltered, prompt
  chosen, its name focused); Turn off goes through Settings › Prompts' own
  core editor (`set_prompt_on`) and its save, so the chats lose the chip when
  the stored set returns, and the status bar says so with an Undo
  (`promptTurnOffUndo`) that turns it on again; Settings opens the section.
- **`/p ` (AC23).** Core `prompt_name_completion_at` (the nearest `/p ` on
  the cursor's line whose slash begins a word, up to 80 bytes of words) and
  `complete_prompt_names` (every typed word starts a word of the name, ASCII
  case folded). `skill_completer::set_prompt_names` lists the chat's
  offers after `/p ` (rows `NAME (Prompt)`, the expansion's first line and
  "Puts it in the question field. Nothing is sent."); choosing one removes
  the typed `/p …` and the chat puts the expansion there, the caret at
  `{cursor}` or its end: the Agent tab as a drafted prompt behind its chip
  (Q2), a tour chat as text. `/`, `/p` without a space, `/model`, `/effort`
  and a typed `/skill-name` are unchanged; an unchosen `/p …` is sent as
  typed.

## Evidence

Implementation revision 5c00be457. Commands from the worktree, build `dev`:

| Criterion | Check | Result |
|---|---|---|
| AC23 (core) | `ctest --preset dev -R '^core_quick_ask$'` (`test_prompt_names_after_slash_p`: `/` and `/p` stay a skill's, `/p ` opens names, word start, line, bound; matching by word start, case folded, every typed word) | Passed |
| AC22, AC23 (window) | `ctest --preset dev -R '^qt_prompt_macro_chips$'` (`test_ac22_chip_menu`: right-click, Menu key and Shift+F10 open the menu; Turn off removes the chip, the stored prompt is off, the status bar offers Undo, Undo returns it; Edit this prompt… opens Settings › Prompts on it; `test_ac23_slash_p`: `/` lists skills and Features, `/p` a skill's prefix, `/p ` the place's prompts, letters narrow, Return replaces `/p …` with the expansion and sends nothing, drafted behind its chip; an unchosen `/p …` sent as typed; `/model` still a command; `/skill-name` lists no prompt) | Passed |
| AC22 (composed) | `ctest --preset dev -R '^application_prompt_macros_public_path$'` (the chip menu's Turn off through the store leaves the open window, Undo returns it, Edit this prompt… opens Settings on it) | Passed |
| Regression | `core_prompt_(macro|editor|pack|surfaces)`, `sqlite_agent_setup_storage`, `qt_(skill_completion_keys|prompts_page|settings_window|tour_side_chat|tour_chat_in_tab|item_side_chat|chat_composer)`, `application_ask_menu_public_path` | Passed |
| Boundaries | `architecture_boundaries`, `architecture_boundary_contract` | Passed |
| Gates | `_coding-standard/scripts/format.py` on every touched C++ file, `scripts/verify_test_waits.py`, `scripts/verify_documentation.py --root .` | Clean |

No owner look: AC22 and AC23 are functional criteria; RFC-BPR-0125's looks
are AC19 to AC21 ([[BPR-2150]]).
