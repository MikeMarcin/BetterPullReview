---
schema: "implement-rfc.card.v1"
id: "BPR-2579"
title: "Verify and close RFC-BPR-0146"
status: "Done"
rfcs: ["RFC-BPR-0146"]
depends_on: ["BPR-2576", "BPR-2577", "BPR-2578"]
closeout_for: ["RFC-BPR-0146"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12","AC13","AC14","AC15","AC16","AC17","AC18","AC19"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0004"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Look bpr-2576-strip-and-switch (v001); qt_workbench_window_scale_100 (strip, View menu); core_workbench_interaction (a stored Threads modality opens Tree). closeout integration pass at 70aeaf720"}},{"criterion":"AC02","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"command","detail":"core_discuss_listing (1024 combinations on bot-threads-v1 as a model); application_discuss_every_filter_public_path_{conversations,bot_threads}_v1 (67 and 88 combinations through the composed window, Tree's list equal to Cards' save Hide bots' folds and Cards' kept current thread). closeout integration pass at 70aeaf720"}},{"criterion":"AC03","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"application_discuss_one_page_public_path_scale_{100,200}, qt_workbench_window_scale_100 (switch keeps thread and post in view, focus in the list); looks bpr-2576-v5-find-keys, -one-bar. closeout integration pass at 70aeaf720"}},{"criterion":"AC04","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"qt_workbench_window_scale_100, qt_view_filter_memory_window, application_attended_recent_replay (⌘J from Overview and Review opens Tree with Find focused; Esc on an empty search returns, the layout unchanged). closeout integration pass at 70aeaf720"}},{"criterion":"AC05","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"qt_conversation_finder_scale_100 (Return to Review; click, Space and ⇧↩ open the post under its line, one at a time; Resolve, Open in Review; Reply and Quote write in Cards); qt_workbench_window_scale_100 (⌥⌘4 and Show in Threads gone; each key bound once). closeout integration pass at 70aeaf720"}},{"criterion":"AC06","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"core_view_filter_memory (test_carry_over), qt_view_filter_memory_window (a window already open keeps its own); sqlite_view_filter_memory_store at Stage 2. closeout integration pass at 70aeaf720"}},{"criterion":"AC07","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"qt_view_filter_memory_window (one row at 1600, two at 900; every chip whole and named on or off from 1440 down to 640); application_discuss_one_page_public_path_scale_{100,200} and once at 1.25x at Stage 2 (light, dark, both high-contrast); qt_github_conversation_panel; look bpr-2577-two-rows. closeout integration pass at 70aeaf720"}},{"criterion":"AC08","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"command","detail":"application_discuss_every_filter_public_path_{conversations,bot_threads}_v1: Find, Label, Show, Replies to you, Threads you're in and File each change what both layouts list. closeout integration pass at 70aeaf720"}},{"criterion":"AC09","outcome":"pass","revision":"70aeaf720","evidence":{"kind":"command","detail":"RFC-BPR-0028 (Modalities, AC-03), RFC-BPR-0052 (document tabs, AC-06), RFC-BPR-0112, RFC-BPR-0133, author_mode.hpp, the workbench specification (title row, Modalities, Discuss: one page, Hide bots, Reading a post in Tree, Show in Discuss, Reading width, Discuss's bar, Quick filters in Settings, the shortcut table with ⌘3, ⌘4, ⌘J, ⌘F, the arrows, Space and Return), the product contract and the syst"}},{"criterion":"AC10","outcome":"pass","revision":"b3439b1c6","evidence":{"kind":"observation","detail":"Stage 1: every question of the last round accepted (session 888cd756…, v005), each earlier rejection answered by an amendment whose result was then accepted; Stage 2: five questions accepted (session 40dd34e8…); Stage 3: bpr-2578-every-filter accepted (session 3e2798fd…). Each on a frozen tests-on build of bot-threads-v1 (threads, bot threads, drafts, comments not on a file)"}},{"criterion":"AC11","outcome":"pass","revision":"6d86f20ce","evidence":{"kind":"command","detail":"qt_view_filter_memory_window (test_quick_filters_are_the_profiles_in_every_window); sqlite_workbench_settings_storage (schema 43 across a relaunch) and core_discuss_bar (repair, pin, move); looks bpr-2577-settings-list, -pills. closeout integration pass at 70aeaf720"}},{"criterion":"AC12","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Look bpr-2576-no-walk (v003); core_discuss_layout (keep_list_row). closeout integration pass at 70aeaf720"}},{"criterion":"AC13","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-strip-and-switch, bpr-2576-v5-find-keys; core_discuss_layout, core_author_mode, qt_workbench_window_scale_100. closeout integration pass at 70aeaf720"}},{"criterion":"AC14","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"core_view_filter_memory (a fresh and a carried-over profile open Discuss in Cards). closeout integration pass at 70aeaf720"}},{"criterion":"AC15","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-cards-tree (v003), bpr-2576-v4-reads (v004); core_discuss_tree. closeout integration pass at 70aeaf720"}},{"criterion":"AC16","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-v4-reads, -v5-expand-all, -v5-cards-open; application_discuss_one_page_public_path_* (starts expanded, Expand all and Collapse all on both). closeout integration pass at 70aeaf720"}},{"criterion":"AC17","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-v4-headings, -v4-rail-unfold; qt_conversation_cards_view (rail to stub). closeout integration pass at 70aeaf720"}},{"criterion":"AC18","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-v4-file-nav, -v5-cards-keys; qt_github_conversation_panel, application_discuss_one_page_public_path_* (Next and Previous file in Discuss). closeout integration pass at 70aeaf720"}},{"criterion":"AC19","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"Looks bpr-2576-v5-one-bar, -find-keys, -cards-keys; application_discuss_one_page_public_path_* (the bar compared as one widget at 1440, 1100 and 820 in four themes, ⌘F held by one action, Space twice). closeout integration pass at 70aeaf720"}}]
---

# BPR-2579: Verify and close RFC-BPR-0146

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`, `AC13`, `AC14`, `AC15`, `AC16`, `AC17`, `AC18`, `AC19`.

Acceptance assessment for the whole RFC, and the governing text its
Amendments to adopted text names (AC09): RFC-BPR-0028, RFC-BPR-0052,
`docs/ux/workbench-specification.md`, the settings schema, RFC-BPR-0112,
RFC-BPR-0133 and `author_mode.hpp`.

## Intended verification

Judge every criterion on the composed application. AC10 is the owner's
three looks, one Accept or Reject question per stage, on frozen tests-on
builds.

## Closeout, 2026-12-10 (lane `claude/threads-layout-discuss-6303be`)

Claimed at `86775024c`. Candidate `70aeaf720`, "BPR-2579: the governing text
describes Discuss's Tree and Cards".

- **Governing text (AC09).** RFC-BPR-0028's Modalities paragraph and AC-03,
  RFC-BPR-0052's document-tab paragraph and AC-06, RFC-BPR-0112 and
  RFC-BPR-0133 (Author on Command-4) carry dated amendments.
  `author_mode.hpp` already said Command-4 ([[BPR-2576]]). The workbench
  specification is rewritten to the build: the title row, Modalities,
  Discuss: one page, Tree and Cards (the tree, keys, expansion, headings,
  Next and Previous file, no walking), Hide bots, Reading a post in Tree,
  Show in Discuss without Show in Threads, Reading width, Discuss's bar,
  Quick filters in Settings (Settings › Comments, schema 43), and the
  shortcut table (⌘3, ⌘4 Author, ⌘5 unbound, ⌘J, ⌘F in Discuss, the arrows,
  Space in Tree and Cards, Return, Next and Previous file). The product
  contract gains "Discuss: one page for the conversation"; the system
  architecture's view filter memory says one Discuss choice with the layout
  and the carry-over, and names the Discuss core. The RFC records that List
  is Tree and lists every deviation accepted at the Stage 2 and Stage 3
  looks.
- **Stale words.** Docs other than history (design records, release notes,
  verification ledgers, closed cards) no longer name a Threads page or List.
  In the product, the Discuss segment's tooltip ("as a Tree or as Cards"),
  the shortcut catalogue's Tree entries, the Overview's new-threads link and
  draft counts, the review sheet's Local comments Show, two status-bar
  messages and Reading width's Advanced rows and import names (Tree width,
  Cards width) changed; `workbench_window_tests` and
  `agent_configuration_dialogs_tests` follow. Stored keys
  (`reading_threads`, `reading_discuss`) and internal `threads` names stay.

Verification at `70aeaf720` (dev, Debug; one integration-focused pass):

- Built the 21 targets below (exit 0), then 23 of 23 passed:
  `core_{discuss_layout,discuss_tree,discuss_bar,discuss_listing,view_filter_memory,workbench_interaction,author_mode}`,
  `qt_{workbench_window_scale_100,conversation_finder_scale_100,conversation_cards_view,github_conversation_panel,view_filter_memory_window,agent_configuration_dialogs,composed_github_scale_100,pull_request_overview_page,review_submission_editor_scale_100}`,
  `application_{discuss_one_page_public_path_scale_100,discuss_one_page_public_path_scale_200,discuss_every_filter_public_path_conversations_v1,discuss_every_filter_public_path_bot_threads_v1,attended_recent_replay,discuss_top_public_path,discuss_busy_public_path}`.
  `architecture_boundaries` passed.
- clang-format 22.1.8 `--dry-run --Werror` clean on every changed C++ file.
  Tidy was not run: the changes are string literals and one comment.
- `python3 tests/scripts/verify_documentation_tests.py`: 88 tests OK.
- `python3 scripts/verify_documentation.py --root .` fails only on main's
  stale link to `40-parked/BPR-2565-…` in
  `docs/rfcs/RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md`
  (and the same link in `docs/rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md`),
  files another writer is fixing in the main checkout and this card does not
  touch. A scratch copy of this tree with those two links pointed at
  `60-done` prints DOCUMENTATION_OK.
- Reused, unchanged: each stage card's evidence and the owner's looks
  (sessions `888cd756…`, `40dd34e8…`, `3e2798fd…`), the 1.25x run of
  `discuss_one_page_public_path` and `sqlite_*` stores at Stage 2.
- Not run: the `_scale_{125,200}` variants of the window, finder and editor
  suites (unchanged inputs since Stage 3 apart from the tooltip and catalogue
  words), the macOS-style course (it needs the shared desktop), the full
  suite. `qt_profiles_settings_panel` fails before and after this RFC
  (BPR-2105's Address Feedback on the window menu only) and was not run.

No criterion needs a new owner judgement: AC10 is the three stage looks,
all accepted, and the closeout changed words only.

## Closeout checklist

RFC base: `fbe8fae301394779ac5e6cf92645ca492f48cd00`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** The strip and the View menu offer no Threads modality; Discuss offers List and Cards, and a restored or stored Threads modality opens Discuss in List. | Look `bpr-2576-strip-and-switch` (v001); `qt_workbench_window_scale_100` (strip, View menu); `core_workbench_interaction` (a stored Threads modality opens Tree). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC02:** On `conversations-v1` and `bot-threads-v1`, with any combination of the bar's filters, List and Cards list the same conversations, save the bot runs Cards folds and says it folds. | `core_discuss_listing` (1024 combinations on bot-threads-v1 as a model); `application_discuss_every_filter_public_path_{conversations,bot_threads}_v1` (67 and 88 combinations through the composed window, Tree's list equal to Cards' save Hide bots' folds and Cards' kept current thread). closeout integration pass at `70aeaf720` | Pass ([[BPR-2578]]) | `b3439b1c6` |
| **AC03:** Switching layout keeps the selected conversation and post, in view, and the keyboard in the list. | `application_discuss_one_page_public_path_scale_{100,200}`, `qt_workbench_window_scale_100` (switch keeps thread and post in view, focus in the list); looks `bpr-2576-v5-find-keys`, `-one-bar`. closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC04:** ⌘J from Overview and Review opens Tree with the search focused, and Esc on an empty search returns to the modality it came from, the remembered layout unchanged; ⌘J while Discuss shows switches between Tree and Cards as AC03 and AC13 say (owner amendment, 2026-12-08). | `qt_workbench_window_scale_100`, `qt_view_filter_memory_window`, `application_attended_recent_replay` (⌘J from Overview and Review opens Tree with Find focused; Esc on an empty search returns, the layout unchanged). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC05:** In Tree, Return opens the post in Review; one click, Space and Shift+Return open that post under its line with the layout still Tree, closing any post that was open, and Resolve and Open in Review work there, Reply and Quote writing in Cards (owner amendment, 2026-12-08); no control on a line changes the layout but Reply and Quote; ⌥⌘4 and Show in Threads are gone and each key in the shortcut table is bound once. | `qt_conversation_finder_scale_100` (Return to Review; click, Space and ⇧↩ open the post under its line, one at a time; Resolve, Open in Review; Reply and Quote write in Cards); `qt_workbench_window_scale_100` (⌥⌘4 and Show in Threads gone; each key bound once). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC06:** A profile with remembered Discuss and Threads filters opens with the choice described under What is carried over from an older profile, and a window already open keeps its own. | `core_view_filter_memory` (`test_carry_over`), `qt_view_filter_memory_window` (a window already open keeps its own); `sqlite_view_filter_memory_store` at Stage 2. closeout integration pass at `70aeaf720` | Pass ([[BPR-2577]]) | `6d86f20ce` |
| **AC07:** At every page width from 640 points up, at 1.0x, 1.25x and 2.0x, in the light, dark and both high-contrast themes, the bar is one row when it fits and two when it does not, with no chip clipped, shrunk or without its words; every chip has a tooltip and an accessible name that say whether it is on. | `qt_view_filter_memory_window` (one row at 1600, two at 900; every chip whole and named on or off from 1440 down to 640); `application_discuss_one_page_public_path_scale_{100,200}` and once at 1.25x at Stage 2 (light, dark, both high-contrast); `qt_github_conversation_panel`; look `bpr-2577-two-rows`. closeout integration pass at `70aeaf720` | Pass ([[BPR-2577]]) | `6d86f20ce` |
| **AC08:** Each of Find, Label, Show, Replies to you, Threads you're in and File changes what both layouts list. | `application_discuss_every_filter_public_path_{conversations,bot_threads}_v1`: Find, Label, Show, Replies to you, Threads you're in and File each change what both layouts list. closeout integration pass at `70aeaf720` | Pass ([[BPR-2578]]) | `b3439b1c6` |
| **AC09:** The governing text in Amendments to adopted text describes the build, and `python3 scripts/verify_documentation.py --root .` passes. | RFC-BPR-0028 (Modalities, AC-03), RFC-BPR-0052 (document tabs, AC-06), RFC-BPR-0112, RFC-BPR-0133, `author_mode.hpp`, the workbench specification (title row, Modalities, Discuss: one page, Hide bots, Reading a post in Tree, Show in Discuss, Reading width, Discuss's bar, Quick filters in Settings, the shortcut table with ⌘3, ⌘4, ⌘J, ⌘F, the arrows, Space and Return), the product contract and the system architecture (view filter memory, the Discuss core, settings schema 43) describe the build; the UI words that still said Threads or List changed with them. `python3 scripts/verify_documentation.py --root .` prints DOCUMENTATION_OK with main's two stale BPR-2565 links (RFC-BPR-0143, `babysit-pr-v1.LIVE_IMPORT.md`, another writer's files) corrected in a scratch copy; unpatched, those two links are its only error | Pass ([[BPR-2579]]) | `70aeaf720` |
| **AC10:** The owner accepts each stage on a frozen tests-on build whose fixture holds threads, bot threads, drafts and comments not on a file: one Accept or Reject question per stage. | Stage 1: every question of the last round accepted (session `888cd756…`, v005), each earlier rejection answered by an amendment whose result was then accepted; Stage 2: five questions accepted (session `40dd34e8…`); Stage 3: `bpr-2578-every-filter` accepted (session `3e2798fd…`). Each on a frozen tests-on build of `bot-threads-v1` (threads, bot threads, drafts, comments not on a file) | Pass ([[BPR-2576]], [[BPR-2577]], [[BPR-2578]]) | `b3439b1c6` |
| **AC11:** Ticking, unticking and reordering in Settings changes the quick filters on the bar of every open window, in that order, and survives a relaunch; a filter that is on and not quick shows as a pill whose × turns it off; with no quick filter the bar is Find, Filters and the pills. | `qt_view_filter_memory_window` (`test_quick_filters_are_the_profiles_in_every_window`); `sqlite_workbench_settings_storage` (schema 43 across a relaunch) and `core_discuss_bar` (repair, pin, move); looks `bpr-2577-settings-list`, `-pills`. closeout integration pass at `70aeaf720` | Pass ([[BPR-2577]]) | `6d86f20ce` |
| **AC12:** Rewritten by the owner amendment of 2026-12-08. Opening posts never walks the list: alternating between opening two posts near the top of the list any number of times leaves the first line where it was and makes no blank space above it; with the list scrolled, the line clicked is at the same place on screen after as before, to within one pixel, and at most one post is open. | Look `bpr-2576-no-walk` (v003); `core_discuss_layout` (`keep_list_row`). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC13:** ⌘J while Discuss shows switches between Tree and Cards and is remembered as the layout, and ⌘3 opens Discuss in the remembered layout and does not switch it (owner amendment, 2026-12-08; it was ⌘3 that switched); ⌘4 enters Author where it is offered and does nothing where it is not; ⌘5 is unbound. | Looks `bpr-2576-strip-and-switch`, `bpr-2576-v5-find-keys`; `core_discuss_layout`, `core_author_mode`, `qt_workbench_window_scale_100`. closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC14:** A fresh profile, and a profile carried over from a build with two pages, open Discuss in Cards until the reviewer switches. | `core_view_filter_memory` (a fresh and a carried-over profile open Discuss in Cards). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC15:** Tree and Cards' open card draw a thread as the accepted mockup `docs/design/discuss-tree-rails-v1` does: rails with rounded elbows, a run hung as leaves of its fork's rail, the branch under the pointer lit to the first comment, a rail folding its post with a "N replies" stub and a bead, no selection fill (owner amendment, 2026-12-08). | Looks `bpr-2576-cards-tree` (v003), `bpr-2576-v4-reads` (v004); `core_discuss_tree`. closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC16:** Both layouts show every thread open when Discuss is first shown; Expand all and Collapse all beside the switch open and close every thread in both layouts; Cards has several threads open at once; no post's name or label is cut while its line has room for it (owner amendment, 2026-12-09). | Looks `bpr-2576-v4-reads`, `-v5-expand-all`, `-v5-cards-open`; `application_discuss_one_page_public_path_*` (starts expanded, Expand all and Collapse all on both). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC17:** A file's heading is a band with a rule above it and its thread count, taller than a post's line and spaced from the file before; a closed thread with replies shows a "⊕ N replies" stub under its line, and a press on a stub or on the rail leading to it opens those replies in both layouts (owner amendment, 2026-12-09). | Looks `bpr-2576-v4-headings`, `-v4-rail-unfold`; `qt_conversation_cards_view` (rail to stub). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC18:** In Cards ↑ and ↓ move post by post through open cards and over a closed card as one line; Next file and Previous file in Discuss stay in Discuss and go to the next or previous file it lists, the file chosen following while Only this file is on (owner amendment, 2026-12-09). | Looks `bpr-2576-v4-file-nav`, `-v5-cards-keys`; `qt_github_conversation_panel`, `application_discuss_one_page_public_path_*` (Next and Previous file in Discuss). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]]) | `a18e7980f` |
| **AC19:** Discuss's bar is the same widget in Tree and in Cards: the same controls in the same order and places, the same styling and states, so ⌘J changes nothing on it; each filter on it filters both layouts; Collapse all and Expand all are Overview's icons and act on both; ⌘F in Discuss focuses Find a thread and is held by one action alone; Space in Cards opens and closes the current card every time. Other modes' bars are unchanged (second owner amendment, 2026-12-09; [[BPR-2598]]). | Looks `bpr-2576-v5-one-bar`, `-find-keys`, `-cards-keys`; `application_discuss_one_page_public_path_*` (the bar compared as one widget at 1440, 1100 and 820 in four themes, ⌘F held by one action, Space twice). closeout integration pass at `70aeaf720` | Pass ([[BPR-2576]], [[BPR-2598]]) | `a18e7980f` |
