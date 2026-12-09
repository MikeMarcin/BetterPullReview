---
schema: "implement-rfc.card.v1"
id: "BPR-2576"
title: "One page: Discuss with List and Cards layouts"
status: "Done"
rfcs: ["RFC-BPR-0146"]
depends_on: []
metadata: {"criteria":["AC01","AC03","AC04","AC05","AC10","AC12","AC13","AC14","AC15","AC16","AC17","AC18","AC19"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json","imported_from":"docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md","draft_id":"DRAFT-0001"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"bpr-2576-strip-and-switch accepted; qt_workbench_window_scale_*, core_workbench_interaction pass"}},{"criterion":"AC03","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"application_discuss_one_page_public_path_*, qt_workbench_window_scale_* pass; v005 find-keys and one-bar accepted"}},{"criterion":"AC04","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"qt_workbench_window_scale_*, qt_view_filter_memory_window, application_attended_recent_replay pass"}},{"criterion":"AC05","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"qt_conversation_finder_scale_*, qt_workbench_window_scale_* pass; owner on v004 keys"}},{"criterion":"AC10","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"every v005 question accepted (session 888cd7566fc29f49c8716df4db2a95de)"}},{"criterion":"AC12","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"bpr-2576-no-walk accepted; core_discuss_layout pass"}},{"criterion":"AC13","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"strip-and-switch and v5-find-keys accepted"}},{"criterion":"AC14","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"command","detail":"core_view_filter_memory pass"}},{"criterion":"AC15","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"cards-tree and v4-reads accepted; core_discuss_tree pass"}},{"criterion":"AC16","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"v4-reads, v5-expand-all, v5-cards-open accepted"}},{"criterion":"AC17","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"v4-headings, v4-rail-unfold accepted"}},{"criterion":"AC18","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"v4-file-nav, v5-cards-keys accepted"}},{"criterion":"AC19","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"v5-one-bar, find-keys, cards-keys accepted"}}]
---

# One page: Discuss with List and Cards layouts

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md), criteria `AC01`, `AC03`, `AC04`, `AC05`, `AC10`, `AC12`, `AC13`, `AC14`, `AC15`, `AC16`, `AC17`, `AC18`, `AC19`.

Stage 1 of the RFC. The Threads modality is removed and Discuss gets two
layouts, **List** (today's Threads rows) and **Cards** (today's Discuss), with
one shared selection. Each layout still shows the bar it has today; the
merged bar is [[BPR-2577]].

- The strip reads Overview ⌘1, Review ⌘2, Discuss ⌘3 and Author ⌘4 where
  offered; ⌘5 is unbound. ⌘3 opens Discuss in the remembered layout and
  does not switch it. ⌘J while Discuss shows switches layout and is
  remembered per profile ([[BPR-1844]]'s rules); a fresh or carried-over
  profile starts in Cards (owner amendment, 2026-12-08: "Let's get rid of
  cmd3 as toggle and just have cmdj toggle").
- ⌘J from Overview or Review opens List with the search focused, and Esc
  on an empty search returns to the modality it came from without changing
  the remembered layout; ⌘J there is the switch, to Cards. ⌥⌘3 opens
  Discuss on the thread in the remembered layout. ⌥⌘4 and every Show in
  Threads item are removed.
- Entries land as the RFC's Keys and entries table says: Discuss's in Cards,
  Threads' (the draft roster's rows, Show All/Draft/Local of mine) in List.
- Owner amendment, 2026-12-08 (RFC-BPR-0146, The tree; the accepted mockup
  `docs/design/discuss-tree-rails-v1`): List becomes **Tree**, a thread drawn
  on rails with one line per post, its first comment the thread's line, and
  Cards' open card draws the same tree. One click opens a post under its
  line with Reply, Quote, Resolve and Open in Review; there is no selection
  fill; a rail folds its post, leaving a "N replies" stub; hovering lights the
  branch. The core shapes the tree (`core::shape_discuss_tree`), Qt paints
  and hit-tests it. ⌘J stays the layout key (reasons in the RFC).
- Return opens a post in Review (a comment not on a file opens under its
  line). The row's Discuss pill and Open in Discuss are removed. Opening
  posts never walks the list (AC12 as rewritten): Q10's space above the
  first line is withdrawn.
- Core: `workbench_modality` and `author_mode` lose `threads`;
  `workbench_thread_destination` loses `threads` and a route to Discuss
  carries the layout. A stored or restored Threads modality opens Discuss in
  List.

Load `frontend-design:frontend-design` before the Qt work and say so in the
report. The stage ends in the owner's look (AC10, Stage 1).

## Intended verification

Core tests for the modality set, the layout memory and carry-over, the
route to Discuss with a layout, and the scroll-anchor arithmetic of AC12.
Qt tests through the composed window: the strip and View menu, ⌘3, ⌘J and
Esc, ⌥⌘3, the shortcut table bound once, switching layout keeping the
selection and focus, a thread opened under its row with Reply and Resolve,
and AC12's four placements by pointer and by Space. A frozen tests-on build
on a fixture with threads, bot threads, drafts and comments not on a file
for the owner's look.

## Checkpoint, 2026-12-08 (M1, lane `claude/threads-layout-discuss-6303be`)

Candidate `d89579dd0`, "BPR-2576: Discuss has List and Cards layouts;
Threads is gone". `frontend-design:frontend-design` was loaded before the Qt
work.

- **Core.** `discuss_layout` (`src/core/{include/bpr/core,src}/discuss_layout.*`)
  decides Command-3, Command-J, the switch, every entry and leaving, and the
  arithmetic that keeps the acted-on row in place (`keep_list_row`,
  `discuss_list_range`, `spend_list_space`). The remembered layout is bit 64
  of Discuss's view filter. `workbench_modality`, `author_mode` and
  `workbench_thread_destination` no longer have `threads`.
- **Qt.** The List is the former Threads page. The one open card is lent to
  the List's viewport and placed under its thread's last shown row, with
  space above the first row held as a negative scroll minimum. There is a
  List | Cards switch in each bar (`discuss_layout_switch`), and the window's
  layout logic is in `workbench_window_discuss_layout.cpp`. Command-J is
  enabled as soon as a pull request is shown.
- **Fixture.** `bot-threads-v1` gains two comments not on a file, one by a
  person and one by a bot (`scripts/build_bot_threads_fixture.py`).

Verification at the candidate:

- `ctest --preset dev -R '^core_(discuss_layout|workbench_interaction|drawer_tabs|view_filter_memory|author_mode)$'`:
  5 of 5 passed.
- `ctest --preset dev -R '^qt_(conversation_finder_scale_(100|125|200)|view_filter_memory_window|review_submission_editor_scale_(100|125|200)|workbench_window_scale_(100|125|200)|composed_github_scale_100|composed_inline_drawer_scale_100|composed_long_thread_scale_100|composed_resident_drawer_filters|profiles_settings_panel)$'`:
  14 of 15 passed. `qt_profiles_settings_panel` fails on "Pull Request
  carries the window menu's own commands". That failure predates this card:
  BPR-2105 (`e29365457`) added Address Feedback to the window's Pull Request
  menu and not to the desktop bar. The same test's View-menu checks pass
  first.
- `tests/scripts/github_contract_fixture_security_tests.py` passes (18 tests),
  and `tests/scripts/recorded_pull_request_fixture_tests.py` prints
  `RECORDED_FIXTURE_OK`.
- clang-format 22 is clean on every touched file. `tidy.py
  --warnings-as-errors` passes on `discuss_layout.cpp`,
  `discuss_layout_switch.cpp`, `workbench_window_discuss_layout.cpp` and
  `conversation_finder.cpp`. Tidy was not run on the other changed
  translation units.
- `verify_documentation.py --root .` prints `DOCUMENTATION_OK`.

Pending:

- The owner's look (AC10, Stage 1) is prepared, and no answer is recorded
  yet.
  - Frozen build: `python3 scripts/freeze_attended_build.py freeze --name
    bpr-2576-one-page-v001 --fixture bot-threads-v1 --open-file
    src/adapters/qt/src/conversation_cards_view.cpp
    --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300`,
    rooted at `/Users/jaeger/bpr-2576-one-page-v001.sjrto4im`. It was frozen
    from `d89579dd0031` (session line: "Frozen from d89579dd0031 “BPR-2576:
    Discuss has List and Cards layouts; Threads is gone”"). Its `--check`
    passed: the fixture agent only, and the file was shown. The lane's next
    commit, `bf29ba5be`, changes one word of the strip's Discuss tooltip and
    tests only.
  - Attended-review session `8e41058cdaa82e6cfe11ef61977b5452`, legacy and
    served on loopback. State:
    `/Users/jaeger/.attended-review-state/bpr-2576-one-page-v001-2026-12-08/attended-review`.
  - It has five Accept/Reject questions, one per criterion:
    `bpr-2576-strip-and-switch` (AC01, AC13), `bpr-2576-find-and-return`
    (AC04), `bpr-2576-read-under-row` (AC05), `bpr-2576-row-stays` (AC12) and
    `bpr-2576-switch-keeps-place` (AC03). All five are ready and protected,
    and the event cursor is 15.
- The workbench spec and shortcut table are AC09, at closeout ([[BPR-2579]]).
- The card moves made on this lane (import, Ready, Claim, In Progress) are
  not yet mirrored to `main`. The main checkout holds untracked copies of the
  import, and this lane did not modify that checkout.

## The owner's first look, 2026-12-08 (session `8e41058c…`)

Handed back at event 47. Each verdict is bound to the candidate frozen from
`d89579dd0031`. Protection was released with `resume-development --all` at
event 48. The verdicts and notes stay recorded.

- `bpr-2576-strip-and-switch`: Accept.
- `bpr-2576-row-stays`: Accept.
- `bpr-2576-find-and-return`: Reject. "Let's get rid of the cmd+3 toggle
  and jst keep cmd j as toggle between threads and cards."
- `bpr-2576-switch-keeps-place`: Reject. "Let's get rid of cmd3 as toggle
  and just have cmdj toggle."
- `bpr-2576-read-under-row`: Reject. "No no certainly not when there are
  multiple branches." The screenshot showed the branch rows, with the whole
  thread drawn again as a flat card under them.
- In chat: "it doesn't feel like a clean unified thing it feels like 2
  things smashed together and not good. Even the colors dont match between
  modes and the layout doesn't look good compared with mockups".

What changed in response:

- `85305db50` draws both layouts as one page: the same ground, bar, switch
  position and reading column. A branched thread that is open under its row
  folds its branch rows into its first row. The commit message has the
  details.
- **Owner amendment: ⌘J toggles and ⌘3 does not.** ⌘3 opens Discuss in the
  remembered layout and does nothing while Discuss shows. ⌘J while Discuss
  shows switches List and Cards, as the switch does: the selection stays,
  the keyboard stays in the list, and the layout is remembered. ⌘J from
  Overview or Review still opens List with the search focused, as a look
  that remembers nothing. Esc on an empty search ends that look and returns
  to where it began. ⌘J during the look does not go back; it switches to
  Cards. This return behaviour was decided here, because the owner asked
  only that ⌘J be the toggle. The amendment is in the RFC under Keys and
  entries, in Q4, AC04 and AC13, in the milestone plan's exit, and in
  [[BPR-2579]]'s checklist.

## Checkpoint, 2026-12-08 (second look)

Candidate `b0b5cd130` ("BPR-2576: Command-J switches Discuss's layout;
Command-3 only opens it"), built on `85305db50`. The two commits after it,
`7ab5b468c` and `ef347303d`, only bring main's `NEXT_ID` and receipts to the
lane (up to BPR-2587). That cleared verify_documentation's "rewinds
historical high water" error. `frontend-design:frontend-design` was loaded
before the tooltip work.

Verification at the candidate (dev, Debug):

- `ctest --preset dev -R` over `core_discuss_layout`,
  `core_workbench_interaction`, `qt_workbench_window_scale_{100,125,200}`,
  `qt_conversation_finder_scale_{100,125,200}`, `qt_github_conversation_panel`,
  `qt_view_filter_memory_window`, `qt_composed_github_scale_100`,
  `application_discuss_{busy,top}_public_path`,
  `application_discuss_one_page_public_path_{scale_100,scale_200,macos_style}`,
  `application_discuss_preferences_host`, `application_attended_recent_replay`,
  `application_conversation_read_public_path`,
  `application_local_comments_found_public_path`,
  `application_profile_multi_window_public_path` and
  `application_setup_destination_public_path`: 22 of 23 passed.
  `qt_profiles_settings_panel` failed on "Pull Request carries the window
  menu's own commands", which predates this card (see the first checkpoint).
  Three tests relied on ⌘J or ⌘3 going back or switching, and failed until
  their tests were changed: `qt_workbench_window_scale_100`,
  `qt_view_filter_memory_window` and `application_attended_recent_replay`.
  After the change they pass.
- The large-review benchmark's leave step uses Esc now. Its translation unit
  compiles. It was not run: timing is nongating in Debug.
- clang-format 22 is clean on every touched file. `tidy.py
  --warnings-as-errors` passes on `discuss_layout.cpp`,
  `workbench_window_discuss_layout.cpp` and `discuss_layout_switch.cpp`.
- `verify_documentation.py --root .` prints `DOCUMENTATION_OK`. This
  worktree has no MASK-deployed `.agents/skills/implement-rfc`, so the gate
  ran with the main checkout's copy on `PYTHONPATH`.

Pending: the owner's second look (AC10, Stage 1).

- Frozen build: `python3 scripts/freeze_attended_build.py freeze --name
  bpr-2576-one-page-v002 --fixture bot-threads-v1 --open-file
  src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --commit b0b5cd130 --not-head-because …`, rooted at
  `/Users/jaeger/bpr-2576-one-page-v002.2gpm4iym`. Its `--check` passed: the
  fixture agent only, and the file was shown.
- Attended-review session `cd9ce5af6696999cc687ba0548ee11d7`, legacy and
  served on loopback. State:
  `/Users/jaeger/.attended-review-state/bpr-2576-one-page-v002-2026-12-08/attended-review`.
  All five candidates are ready and protected, and the event cursor is 17.
  - Accept or Reject: `bpr-2576-one-page-unified` (one ground, bar and
    column in both layouts), `bpr-2576-cmd-j-toggles` (AC03, AC04 and AC13
    as amended) and `bpr-2576-branched-under-row` (AC05 and AC12).
  - Choices: `bpr-2576-list-width` (List full width, as the mockup draws
    it, or in the shared column, as built) and
    `bpr-2576-branch-presentation` (A, folded, as built; B, each branch
    unfolded under its own row; C, one card with posts indented by depth).
- The workbench spec and shortcut table are AC09, at closeout ([[BPR-2579]]).
- The card moves made on this lane are not yet mirrored to `main`.

## Checkpoint, 2026-12-08 (the tree)

The owner accepted the tree mockup (`docs/design/discuss-tree-rails-v1/`) on
2026-12-08 ("Okay good i accept this lets build it"). That accepted the
amendment recorded in the RFC's "The tree" section, AC05, AC12 and AC15.
The second-look session `cd9ce5af…` was never answered. Its five candidates
were released with `resume-development` as superseded, and its frozen root
`bpr-2576-one-page-v002` was removed. `frontend-design:frontend-design` was
loaded before the UI work.

Candidate `555bc2516` ("BPR-2576: Discuss's Tree and Cards draw a thread on
rails"):

- The core shapes the tree: `core::shape_discuss_tree`. It is iterative, so
  20,000 levels cost memory and never the call stack. `keep_list_row` no
  longer makes space above the first line (Q10 withdrawn).
- Qt paints and hit-tests the tree through `discuss_tree_paint`, in both the
  finder (Tree) and Cards' open card.
- The finder's preview popup was removed, and so was the card lent to List.

Verification at the candidate (dev, Debug):

- These pass: `core_discuss_tree`, `core_discuss_layout` (500 repeats),
  `qt_conversation_finder_scale_{100,125,200}`, `qt_conversation_cards_view`,
  `qt_github_conversation_panel`, `qt_conversation_preview`,
  `qt_workbench_window_scale_{100,125,200}`, `qt_view_filter_memory_window`,
  `qt_composed_github_scale_100`, `application_discuss_{busy,top}_public_path`,
  `application_discuss_one_page_public_path_scale_{100,200}` and
  `application_attended_recent_replay`.
- Three real failures, fixed before the commit:
  - Window test: the Review post's key had been reused as the thread's line.
  - Switching to Cards did not open the cursor's thread. Fixed in
    `show_discuss_layout`.
  - The Cards test read a thread after it moved.
- `architecture_boundaries` found the post body set as Markdown outside
  `markdown_document`. Fixed, and it now reports 0 violations. It ran with
  the main checkout's MASK skill linked in temporarily; the link was removed
  afterwards. `architecture_boundary_{contract,entry_contract}` pass.
- clang-format 22 is a no-op on every touched file.
- `tidy.py --warnings-as-errors` is clean on:
  - `discuss_tree.cpp`, `discuss_layout.cpp` and `discuss_tree_paint.cpp`
  - `conversation_finder.cpp` and `conversation_open_card.cpp`
  - `workbench_window_discuss_layout.cpp`
- Not run here:
  - The macOS-style e2e: it needs a native window on the shared desktop.
  - The full suite.

Pending: the owner's look at the tree (AC05, AC12, AC15; Stage 1).

- Frozen build: `python3 scripts/freeze_attended_build.py freeze --name
  bpr-2576-tree-v003 --fixture bot-threads-v1 --open-file
  src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300`,
  rooted at `/Users/jaeger/bpr-2576-tree-v003.wf2_jo27`. Its `--check`
  passed: the file was shown, and only the fixture agent ran.
- Attended-review session `253bf9c184be2563c579995d8eef7c17`, legacy, served
  with `serve --tailscale`. State:
  `/Users/jaeger/.attended-review-state/bpr-2576-tree-v003-2026-12-08/attended-review`.
  All five candidates are ready and protected, revision
  `bpr-2576-tree-v003@555bc2516180`, event cursor 15. Each is an Accept or
  Reject question:
  - `bpr-2576-tree-reads`: the tree reads like the mockup, a branch can be
    followed.
  - `bpr-2576-tree-folds`: folding by rail, and the replies stub.
  - `bpr-2576-cards-tree`: Cards' open card draws the same tree.
  - `bpr-2576-no-walk`: opening posts never walks the list.
  - `bpr-2576-keys`: the arrows, Space and ⌘J.
- The workbench spec and shortcut table are AC09, at closeout ([[BPR-2579]]).
- The card moves made on this lane are not yet mirrored to `main`.

## The owner's look at the tree, 2026-12-08 (session `253bf9c1…`)

The owner answered all five questions on build `555bc2516`. The review host
then exited. The answers were read through event 86; nothing has been acted
on yet.

- `bpr-2576-no-walk`: accepted.
- `bpr-2576-cards-tree`: accepted, with a note: clicking the rail to a
  folded post's replies should also expand them. The owner attached a
  screenshot of the "N replies" stub.
- `bpr-2576-tree-reads`: rejected.
  - "Everything is cut short, its all collapsed."
  - Both layouts need Expand all and Collapse all, and should start
    expanded.
  - "There's no reason for the cards view to only show one thread open at a
    time either."
- `bpr-2576-tree-folds`: rejected.
  - File headings are hard to tell apart from replies: you cannot see where
    a file begins and ends.
  - "There's absolutely no indication this thread has children until I hit
    the right arrow on it."
- `bpr-2576-keys`: rejected.
  - In Cards, the arrow keys only move between threads; you cannot move
    within an expanded thread.
  - Next file and Previous file should not leave Discuss. "It's very useful
    when I'm showing only things in this file."

Next round: amend the RFC for the changes these answers ask for, build them,
and ask again in a new session.

### Released, and the note handed back with it

Protection was released with `resume-development --all` (event 86) and the
session stopped. The frozen roots `bpr-2576-tree-v003.wf2_jo27` and
`bpr-2576-one-page-v001.sjrto4im` were removed with the freeze tool's
`remove`. The owner's notes are quoted verbatim in the RFC's owner
amendment of 2026-12-09, with the decisions taken in response.

Handed back with a general note: "the top bar on each mode needs to be
further unified, I think it should be mostly the same maybe even entirely
the same." The screenshot shows Discuss's bar as a second band under the
Review-style toolbar.

## Checkpoint, 2026-12-09 (the owner amendment of 2026-12-09)

Built on the lane against the RFC's owner amendment of 2026-12-09.
`frontend-design:frontend-design` was loaded for the visual work.

Done:

- Core: `core::discuss_expansion` (all open or all closed, and the threads
  turned since), `offer_discuss_expansion`, `step_discuss_file`, and
  `step_discuss_cursor`; a closed thread's line keeps its stem and a
  "⊕ N replies" stub; a folded line's rail is pressable (`Folds`), so the
  rail to a stub unfolds it.
- Tree: starts with every thread open; Expand all and Collapse all beside
  the Tree | Cards switch, each enabled when it has work; a name keeps its
  whole width, and the label is its 16 px Conventional Comments mark with
  its word as tooltip and in the accessible name; a file's heading is a
  band (`discuss_page::paint_file_band`: rule, ground, name a size up,
  folder, "N threads") with space above it; the rail to a stub opens or
  unfolds it.
- Cards: Discuss's file headings are the same band; the arrows walk the open
  thread post by post and step over closed cards (`step_post_cursor`, the
  core's rule); the folded post's rail to its stub unfolds.
- Window: Next file and Previous file stay in Discuss and step its files
  (Tree: the heading under the keys; Cards: the chosen file with Only this
  file on, else the heading at the top); File N of M counts them while
  Discuss shows.

Not done in this round, still owed by this card:

- Cards with many threads open at once, starting expanded, and Expand all
  and Collapse all in Cards. Cards still holds one open card widget; making
  several needs the open card's construction factored so a card can be
  built for any thread (`rebuild_open_card`), and a measure of the cost of
  many live cards on a large pull request.
- One bar (AC19): Discuss's controls in the bar's mode slot and no band of
  its own. Proposed layout is in the RFC; not built.

Verification: `core_discuss_tree`, `core_discuss_layout`,
`qt_conversation_finder_scale_{100,125,200}` (new course
`test_reads_whole_from_the_start`), `qt_conversation_cards_view` (rail to
stub and post-by-post arrows), `application_discuss_one_page_public_path_*`
(starts expanded, Collapse all, Next/Previous file in Discuss, File 2 of N),
`qt_discuss_comment_bodies`, `application_discuss_{top,busy}_public_path`;
architecture gate 0 violations (run with the main checkout's deployed
engine: the lane has no `.agents/skills/cpp-architecture-rules`);
`verify_documentation.py` DOCUMENTATION_OK; clang-format 22 on every
changed file.

### The look at this round (session `cf2526fc…`)

Frozen tests-on build `/Users/jaeger/bpr-2576-tree-v004.kh4clftt` from
`4d140851f` (fixture `bot-threads-v1`, opening
`src/adapters/qt/src/conversation_cards_view.cpp`, the fixture agent only);
its launcher's `--check` passed. Session
`cf2526fcad9830b129e98608cec2abe2`, state
`/Users/jaeger/.attended-review-state/bpr-2576-tree-v004-2026-12-09/attended-review`,
served over Tailscale; six candidates ready and protected, one Accept or
Reject question each: `bpr-2576-v4-reads` (folds in the label icons),
`-expand-all` (Tree), `-headings`, `-cards-keys`, `-file-nav`,
`-rail-unfold`. Cards' several open threads and the one bar are not asked:
they are not built.

## The owner's look at v004, 2026-12-09 (session `cf2526fc…`)

The owner answered all six questions on `4d140851f`:

- `bpr-2576-v4-reads`, `-headings`, `-file-nav`, `-rail-unfold`: accepted.
- `bpr-2576-v4-cards-keys`: rejected. "not really no, arrow keys and space
  bar dont act in a normal sensible way on cards view, for example I would
  expect space twice to toggle open and close but it doesnt always do so.
  Works better in tree view. cmd+j shows up as the hotkey for find here, but
  its the toggle. Looks like cmd+f is free here can probably use that."
- `bpr-2576-v4-expand-all`: rejected. "Functions properly for threads view.
  Should use the consistent expand collapse all style from overview. Missing
  from cards view."

Handed back with the bar note, then corrected: "no you got it wrong and
mixed up" / "the top bar im talking about is the one for cards and tree
under discuss". The user: "BPR-2598 was meant to be about the discuss bars."

Released: the review host (pids 46763 and 46782) was stopped and the root
`/Users/jaeger/bpr-2576-tree-v004.kh4clftt` removed with the freeze tool.

## Checkpoint, 2026-12-09 (the second owner amendment)

The RFC's second owner amendment of 2026-12-09 records the decisions taken
on these answers.

- **Space and the arrows in Cards.** Space used to open the card and never
  close it, and it never reached the view when the keyboard was inside a
  card. It now uses `core::step_discuss_cursor`'s `toggle` key, and the
  cards forward Space, ← and → to the view.
- **Several cards open.** The view keeps a built card for every open thread
  (`Built`); `OpenCard` is the current one. Cards starts expanded, and the
  expansion is the same `core::discuss_expansion` that Tree uses.
- **One shared control.** Collapse all and Expand all come from
  `expansion_buttons`, which Overview's folders use too.
- **⌘F and ⌘J.** ⌘F finds through `discussFindAction`, which holds the key
  only while Discuss shows (`core::decide_find_key`). ⌘J's words now say it
  switches layouts.
- **One bar.** Discuss's bar is a single widget that moves to whichever
  layout shows, and filters on it apply to both layouts. This is
  [[BPR-2598]], rescoped.

The amendment changed what some tests can expect, so they were updated:

- `workbench_window_tests`. Tree now starts expanded. This round fixes
  checks still written for a collapsed start (the shown rows, the counts'
  press and the row menu's Open Thread), which `4d140851f` left in place.
  The Cards filters that hide a thread now hide it in Tree too, so the test
  clears them on the bar before using Tree's row menu.
- `view_filter_memory_window_tests`. Tree's chips are the bar's now, so a
  press on them in Tree is Discuss's choice and is remembered as Tree's
  too.
- `github_conversation_panel_tests`. Down walks posts and stops at the
  last thread, as Tree's cursor does, so the four threads are walked down
  and back up, with every thread collapsed.
- `discuss_one_page_public_path`.
  - The bar is compared as one widget: the same shown controls, in the
    same order and places, at 1440, 1100 and 820 in four themes.
  - Cards opens with several threads open.
  - Expand all and Collapse all act on both layouts.
  - Space twice closes and reopens a card.
  - Down goes into the next open card, and Up comes back.
  - ⌘F is held by one action, focuses Find in both layouts and shows ⌘F.
  - ⌘J's tooltip says it switches.
  - Find narrows Cards, and Clear filters clears it.

`qt_profiles_settings_panel` fails before and after this round: the
window's Pull Request menu has Address Feedback (`e29365457`, BPR-2105)
and the desktop menu bar does not.

### The look at this round (session `888cd756…`)

- **Build.** Frozen tests-on build `/Users/jaeger/bpr-2576-one-bar-v005.sf75t0wj`
  from `d8b164b48`: fixture `bot-threads-v1`, opening
  `src/adapters/qt/src/conversation_cards_view.cpp`, with the fixture agent
  only. Its launcher's `--check` passed.
- **Session.** `888cd7566fc29f49c8716df4db2a95de`, state
  `/Users/jaeger/.attended-review-state/bpr-2576-one-bar-v005-2026-12-09/attended-review`,
  served over Tailscale. Status: open, cursor 10.
- **Questions.** Five candidates are ready and protected, with one Accept or
  Reject question each:
  - `bpr-2576-v5-one-bar`: Discuss's bar is the same in Tree and Cards.
    [[BPR-2598]] waits on this one.
  - `-cards-keys`: Cards' keys behave like Tree's, and Space toggles.
  - `-find-keys`: ⌘F finds a thread and ⌘J switches layouts.
  - `-expand-all`: expand and collapse all use Overview's control in both
    layouts.
  - `-cards-open`: Cards lets several threads be open and starts expanded.

## The owner's look at v005, 2026-12-09 (session `888cd756…`)

Handed back at event 21. The owner accepted all five questions on the
frozen build of `d8b164b48`, with no notes:

- `bpr-2576-v5-one-bar`: accepted (decision `e67f5b7e`).
- `bpr-2576-v5-cards-keys`: accepted (decision `b394a38f`).
- `bpr-2576-v5-find-keys`: accepted (decision `46631853`).
- `bpr-2576-v5-expand-all`: accepted (decision `66147fdf`).
- `bpr-2576-v5-cards-open`: accepted (decision `73fa638e`).

Released: protection with `resume-development --all` (event 22); the review
host (pids 56276 and 56286) stopped with the session's `stop`; the root
`/Users/jaeger/bpr-2576-one-bar-v005.sf75t0wj` removed with the freeze
tool's `remove`.

## Criteria, judged at close

Each criterion of this card against RFC-BPR-0146 as amended on 2026-12-08
and twice on 2026-12-09. "Look" names the owner's accepted question;
"tests" the automated evidence, re-run at `c7bc286f8` (see Verification at
close).

| Criterion | Evidence | Result |
|---|---|---|
| AC01 | Look `bpr-2576-strip-and-switch` (v001); `qt_workbench_window_scale_*` (strip, View menu); `core_workbench_interaction` (a stored Threads modality opens Tree) | met |
| AC03 | `application_discuss_one_page_public_path_*` and `qt_workbench_window_scale_*` (switch keeps the thread and post in view, focus in the list). v001's rejection asked only that ⌘J, not ⌘3, toggle; the amendment did that, and v005 `find-keys` and `one-bar` were accepted on it | met |
| AC04 | `qt_workbench_window_scale_*`, `qt_view_filter_memory_window`, `application_attended_recent_replay` (⌘J from Overview and Review opens Tree with Find focused; Esc on an empty search returns, the layout unchanged). v001's rejection was the same ⌘3 note | met |
| AC05 | `qt_conversation_finder_scale_*` (Return to Review; click, Space and ⇧↩ open the post under its line, one at a time; Resolve and Open in Review; Reply and Quote write in Cards), `qt_workbench_window_scale_*` (⌥⌘4 and Show in Threads gone; each key bound once). The owner on v004's keys: Tree "works better" | met |
| AC10 | Stage 1: every question of the last round accepted; each earlier rejection answered by an amendment whose result was then accepted | met |
| AC12 | Look `bpr-2576-no-walk` (v003); `core_discuss_layout` (`keep_list_row`) | met |
| AC13 | Look `bpr-2576-strip-and-switch` (v001), `bpr-2576-v5-find-keys` (v005); `core_discuss_layout`, `qt_workbench_window_scale_*` | met |
| AC14 | `core_view_filter_memory` ("a fresh profile opens Discuss in Cards"; carried over likewise) | met |
| AC15 | Looks `bpr-2576-cards-tree` (v003), `bpr-2576-v4-reads` (v004); `core_discuss_tree` | met |
| AC16 | Looks `bpr-2576-v4-reads`, `bpr-2576-v5-expand-all`, `bpr-2576-v5-cards-open` | met |
| AC17 | Looks `bpr-2576-v4-headings`, `bpr-2576-v4-rail-unfold` | met |
| AC18 | Looks `bpr-2576-v4-file-nav`, `bpr-2576-v5-cards-keys` | met |
| AC19 | Looks `bpr-2576-v5-one-bar`, `-find-keys`, `-cards-keys` (with [[BPR-2598]]) | met |

The workbench specification and shortcut table (AC09) are [[BPR-2579]]'s.

## Verification at close

Dev build of `c7bc286f8` in a clean detached worktree (3017 steps, exit 0),
then the focused Stage 1 suite: `core_workbench_interaction`,
`core_view_filter_memory`, `core_discuss_layout`, `core_discuss_tree`,
`qt_composed_github_scale_100`, `qt_github_conversation_panel`,
`qt_conversation_cards_view`, `qt_conversation_finder_scale_{100,125,200}`,
`qt_workbench_window_scale_{100,125,200}`, `qt_view_filter_memory_window`,
`application_attended_recent_replay`, `application_discuss_busy_public_path`
and `application_discuss_one_page_public_path_{scale_100,scale_200,macos_style}`
passed; the three `_wide` variants are disabled in the tree.

`application_discuss_top_public_path` failed once: "the drill-down is a pill
in the band's row, after the filters". The one bar now holds Find, Label and
Show as well, so at that test's width the listing pill starts the next row
(pill `14..370@59`, Hide resolved `379..412@23`), and the check compared
x only. The check now reads "after" in reading order (further right on the
row, or on a later row), and passed against the same build.
