---
schema: "implement-rfc.card.v1"
id: "BPR-2674"
title: "Author's diff follows its worktree and says what it compares"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2674--BPR-2674--aca0d37b0291.json","found_by":"owner, 2026-12-18: \"In Author mode, I am currently looking at the diff of a file and it doesn't match what's on GitHub. It matches an earlier commit and refreshing doesn't seem to update what I'm seeing in the app.\"","related_cards":["BPR-2196","BPR-2215","BPR-2642","BPR-2664","BPR-2070"],"related_rfcs":["RFC-BPR-0108","RFC-BPR-0113","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before the line's wording and layout were written"}
acceptance: [{"criterion": "AC1: the core decides whether a draft's captured comparison follows its worktree, which comparison Author's diff shows, and every word of the line that names it", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_source$'", "detail": "Passes (author-source-tests:pass): a pull request's worktree whose head moved is captured without a press; a selected working file, an agent question, or a draft with no pull request is offered Refresh instead; Files in a pull request's worktree shows the file on disk, and a capture whose file has uncommitted changes on disk says so; the line's sentences for captured, earlier, behind and full captures and for GitHub's head same, ahead, behind, diverged, missing and unread. The status line's standing: Up to date only when nothing is left to commit, push, capture or fetch; counts when files are uncommitted or commits wait; silent while the capture is behind its branch or the branch lacks GitHub's head."}}, {"criterion": "AC2: through the real draft host on a real worktree, a commit in a pull request's worktree is captured with no Refresh pressed, the file in front stays in front with the new contents, a Refresh with nothing new captures nothing, and a selected working file holds the capture until the author's Refresh", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^author_worktree$'", "detail": "Passes (pull-request-worktree-followed:pass, then the rest of author-worktree:pass) with the installed Git, the SQLite draft store and the xdiff matcher: captures go 1, 2, 3 on two commits with no press, the open file's captured after side is the committed text each time, Refresh with nothing new leaves 3, a selected working file leaves 3 with Refresh offered, and the author's Refresh makes 4."}}, {"criterion": "AC2b: through the real worktree host, a file shown for Files in a pull request's worktree is compared against the merge base with the file on disk on the right (the bytes Edit reads), is read again at the next read of the worktree, and keeps its comparison and place when the same worktree is opened under another merge base", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(local_changes|local_draft|local_draft_change_run|local_draft_publication)$'", "detail": "All four pass. local_changes holds the new block: open_file_in(whole_pull_request) names the merge base as the left commit and shows the uncommitted file on disk on the right, equal to the bytes kept for Edit; an edit on disk shows after refresh(); a reopen under another base keeps the comparison and the file; GitHub's branch is unread again after a reopen. It first failed on 'a draft with no pull request still waits for Check Again' while the reopen kept GitHub's last read; that retention was removed."}}, {"criterion": "AC3: the window's Refresh, on a local draft, reads the worktree and GitHub's branch and is offered when no pull request was read; the line stands over Author's diff, turns amber and offers Refresh or Fetch and Update", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_local_draft_window_native_look)$'", "detail": "Both pass (the_diff_says_what_it_compares prints source-line:pass). The line stands over Author's diff and names both sides and GitHub's head; with nothing differing it is quiet with no action; its sentences wrap in a narrow column and the line grows with them; Refresh is offered on a local draft and reads the worktree; a capture behind its branch says so in the amber with Refresh at its end; a local draft's Files shows its capture and a pull request's worktree shows the file on disk; GitHub ahead of the branch is flagged; outside a draft Refresh is the pull request's again and the line is gone."}}, {"criterion": "AC4: end to end on a real worktree and a local stand-in for GitHub, a commit and push from a pull request's worktree show in the open diff and in a reopened diff, without Refresh and with it; the Edit view and the diff show the same after side, committed or not; GitHub ahead of the branch is flagged and Fetch and Update mends it; a local draft with no pull request says its capture is behind and Refresh captures it", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_author_source_desktop_public_path|application_author_source_look_(current|behind|github-ahead))$'", "detail": "All four pass. Through the composed window, the real draft store, the installed Git and a bare repository standing in for GitHub: Files in a pull request's worktree shows the file on disk; the window's Refresh reads GitHub's branch and the line says it is the same commit, with the status line saying Up to date; a commit and push made in a terminal are followed on coming back to the application with no press (2 captures), the open diff shows the new contents and Edit agrees; the draft closed and reopened shows them; another commit and the window's Refresh make 3 captures; a Refresh with nothing new captures nothing; an uncommitted edit shows in the diff and in Edit with no capture; another author's push leaves the line amber with 'GitHub head X is not in this worktree yet.' and Fetch and Update, the status line no longer says Up to date, and the press fast-forwards the branch, stashes nothing and makes 4 captures. A local draft with no pull request keeps its capture, says the branch moved with Refresh in the amber, and the lent window Refresh and the line's Refresh each capture and keep the file in front. Found by the first run: the course expected a count of commits where GitHub's head is not fetched, and the status line said Up to date under a capture that was behind; both are corrected."}}, {"criterion": "AC5: the courses beside it still pass with a pull request's worktree followed", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_response_desktop_public_path|application_update_from_target_public_path|application_update_from_target_desktop_public_path|application_update_from_target_desktop_public_path_macos_style|application_local_draft_desktop_public_path|application_local_draft_author_desktop_public_path|application_local_draft_author_desktop_public_path_macos_style|application_local_draft_tour_desktop_public_path|application_local_draft_check_desktop_public_path|application_local_draft_tour_draft_feedback_public_path|application_local_draft_tour_draft_feedback_public_path_macos_style|application_local_draft_self_review_desktop_public_path|application_local_draft_publication_desktop_public_path|application_local_draft_workflow_desktop_public_path|application_refresh_current_file_public_path|application_refresh_feedback_public_path|application_review_round_trip_composition_contract|qt_local_edit_find_scale_(100|125|200)|qt_refresh_feedback_window|qt_author_description_editor|core_local_draft|core_local_changes|core_author_mode|core_address_feedback)$'", "detail": "All pass on the tree merged with main at c30d4847c. The feedback response course now waits for the draft to follow the updated branch without a press, where it used to press Refresh. The update-from-target courses keep their own Refresh after a history operation. The composition contract passes with main's digests: no reseal was needed."}}, {"criterion": "AC6: the change keeps the layer boundaries and the repository gates", "outcome": "pass", "revision": "64f7b45a5", "evidence": {"kind": "command", "command": "python3 scripts/verify_architecture_boundaries.py --root . --gate architecture; the same with --gate core; python3 _coding-standard/scripts/format.py --dry-run on the changed sources; python3 scripts/verify_documentation.py --root .; python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <the changed translation units>; python3 tests/scripts/freeze_attended_build_tests.py", "detail": "architecture_boundaries: 0 violations and core_dependency_boundary: 0 violations (run with the main checkout's identical script, whose rule engine is deployed; this worktree has none). clang-format 22.1.8 reports nothing on the changed sources. DOCUMENTATION_OK. clang-tidy 22 passed on every changed translation unit with no finding in the new source files; the new end-to-end course carries the warnings its neighbours carry (namespace-scope constant strings, std::endl on the line a launcher waits for). FREEZE_ATTENDED_BUILD_OK for the freeze tool's own tests, with the new --also-author-source binding."}}]
---

# BPR-2674: Author's diff follows its worktree and says what it compares

## What the owner reported

2026-12-18:

> In Author mode, I am currently looking at the diff of a file and it doesn't
> match what's on GitHub. It matches an earlier commit and refreshing doesn't
> seem to update what I'm seeing in the app.

The diff did not match the worktree either. Edit on the same file showed the
current contents. The changes were made, committed and pushed in that
worktree, so the local head, the files on disk and GitHub's head agreed. Only
the diff was behind.

## Why the diff was behind

Author shows two kinds of comparison, and the stale one was the draft's
captured candidate (RFC-BPR-0108), not a comparison of the worktree.

- `workbench_window::apply_local_comparison`
  (`src/adapters/qt/src/workbench_window_local_draft.cpp`) showed This
  update's own comparison only while that tab was in front and listed a file.
  Otherwise, with Files in front or with This update empty after a commit and
  push, it showed `draft.File->Presented`.
- That presentation is read from the draft store, not the worktree:
  `local_draft_workbench`'s `open_file` reads both sides with
  `stored->object(...)`, keyed by the draft and the candidate's ordinal
  (`src/application/src/local_draft_workbench.cpp`).
- Nothing captured a successor when the branch moved. A commit, a push, and
  Fetch and Update only set `RefreshOffered` (`differs`, `update_refresh`).
  The one path that captured was the candidate menu's own Refresh
  (`localDraftRefreshAction`, `local_draft_parts.cpp`), and the Workflow row
  that offers it is not shown for a draft on GitHub (`core::author_mode`).
- The window's Refresh (Cmd+R, `refreshPullRequestAction`) dispatched
  `core::refresh_pull_request_intent` alone
  (`src/adapters/qt/src/github_session_panel.cpp`). It read GitHub's pull
  request, never the worktree, and with no pull request read it was disabled
  (`no_active_pull_request`, `src/core/src/github_transition.cpp`).
- Nothing on the diff named the commit it showed.

So the report was not a branch behind GitHub (Fetch and Update would mend
that). It was a captured snapshot that no ordinary gesture replaced.

## Change

- **Core** (`bpr/core/author_source.hpp`). `decide_candidate_follow` says
  whether a read of the worktree is captured, offered or neither.
  `decide_author_diff` says whether the viewer shows the captured comparison
  or the worktree's. `decide_author_source` and `author_source_words_of`
  decide the line over the diff: both sides by commit, where the capture and
  GitHub's head stand, whether it asks for attention, and the one action.
- **Host.** `local_draft_workbench::follow(head)` reads the worktree once per
  moved head and captures a successor when the core says so; the file in
  front is reopened on the successor. A Refresh that finds nothing new
  captures nothing. A history operation's pending result still waits for the
  author's Refresh ([[BPR-2070]]). `local_changes_host::open_file_in` shows a
  file under a named comparison, and reopening the same worktree under
  another merge base keeps the comparison picked and the file.
- **Composition** (`local_draft_desktop`). Every settled read by the author's
  Git hands the draft host its head (`follow_worktree`). The window's Refresh
  on a draft runs the draft's refresh and Check Again (`refresh_sources`).
  Coming back to the application reads the worktree with no call to GitHub
  (`returned`). A file picked in Files in a pull request's worktree is also
  read from disk against the merge base (`open_on_disk`), after the unsaved
  edits question.
- **Qt.** `author_source_line` stands over the comparison and the Edit view
  and presents the core's sentences: palette and window font only, the status
  bar's amber when something differs, one quiet button when there is an
  action. The window lends its Refresh action to a draft while the pull
  request's own refresh is not offered, and gives it back. A full draft's
  notice now says the draft keeps 32 captures instead of "Local drafts are
  full".
- **Status line.** `decide_author_standing` (core) says whether the status
  line under the code may say "Up to date"; `local_draft_parts::status_text`
  presents it.
- **RFC-BPR-0114** and **RFC-BPR-0108** record the amendment, the product
  contract describes the behaviour, and `docs/verification/RFC-BPR-0114.md`
  points here.
- **Freeze tool.** `--also-author-source` (see Left for the owner).

## Decisions

- **Follow a pull request's worktree; offer for a local draft.** RFC-BPR-0113
  already says a pull request opened by its author has no candidate to
  manage, and RFC-BPR-0114 that its worktree compares itself. A local draft
  with no pull request keeps RFC-BPR-0108's accepted refresh, and now says
  when its capture is behind.
- **Files shows the file on disk in a pull request's worktree.** Following
  alone would leave an uncommitted edit out of the diff while Edit shows it,
  and would leave a full draft stale. Reading the disk makes the diff and
  Edit the same bytes.
- **The window's Refresh is an accepted refresh.** It is the gesture the
  owner pressed. It captures only when something differs.
- **The 32-capture ceiling is unchanged.** It is RFC-BPR-0108 AC07. Following
  reaches it after 31 followed commits on one draft; from then the line says
  the draft cannot take another capture, Files still shows the disk, and the
  Files list and tour material stay at the last capture. Raising or rolling
  the ceiling is an owner decision for its own card.

## Found when the courses first ran

- **GitHub ahead reads "is not in this worktree yet".** Reading GitHub's
  branch fetches nothing, so a commit another author pushed is one the
  worktree does not hold and cannot count. The line says "GitHub head def5678
  is not in this worktree yet." with Fetch and Update; the count ("has 3
  commits this branch lacks") is said once the commits are fetched.
- **The status line contradicted the line.** It said "Up to date" whenever
  nothing was uncommitted or unpushed, including under a capture that was
  behind its branch. `core::decide_author_standing` now decides it: "Up to
  date" only when nothing is left to commit, push, capture or fetch.

## Left for the owner

A look at Author's diff under its source line, on a frozen tests-on build.
Each question opens its own sample worktree, with a local bare repository
standing in for GitHub; the course starts no agent. One Accept or Reject
question each:

| Candidate | Asks |
|---|---|
| `author-source-line` | Does the line over the diff say what it compares? |
| `author-source-behind` | Is a diff behind its branch flagged, and mended by Refresh? |
| `author-source-github-ahead` | Is GitHub ahead of your branch flagged, with Fetch and Update? |

- Attended session `04d9929e426bad69594fc0455bcc06ea`, its own new session,
  state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2674-author-source-v001`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`.
- Lifecycle: checked, initialized, prepared and all three candidates marked
  ready on 2026-12-18, each with its launcher's own `--check` as evidence.
  Not served, and no verdict has been asked for or given.
- Frozen root `/Users/jaeger/bpr-2674-author-source-v001.c_bv2qy6`, frozen
  from `64f7b45a5f4e` (this lane merged with main at `c30d4847c`) by
  `scripts/freeze_attended_build.py freeze --name bpr-2674-author-source-v001
  --fixture bot-threads-v1 --open-file
  src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --also-author-source`. Each launcher's `--check` reached its
  `ATTENDED_SOURCE_<look>` line and started no real agent; run offscreen
  without `--check`, each look reached the same line and stayed open. Remove
  the root with `scripts/freeze_attended_build.py remove` once the look is
  taken.
- The Now pictures are offscreen renders made by the frozen course itself.

The freeze tool binds the three looks as it binds the other desktop courses:
`scripts/freeze_attended_build.py freeze … --also-author-source` builds
`test_author_source_desktop_public_path`, writes `launch-source-current.py`,
`launch-source-behind.py` and `launch-source-github-ahead.py`, and runs each
one's `--check` to `ATTENDED_SOURCE_<look>`.

## Not in this card

- The 32-capture ceiling (see Decisions). It wants the owner's decision on
  its own card.
- A file the draft opens by itself is its captured comparison until the
  author picks a file in Files. Following keeps that capture current.
- A commit made outside the application is seen at Refresh, at Check Again,
  after any write the application makes, and on coming back to the
  application. The worktree is not watched.
- `test_waits_contract` fails on main at c30d4847c for
  `tests/adapters_qt/local_edit_find_tests.cpp` (a fixed sleep at line 879,
  from [[BPR-2675]]). This card does not touch that file.

## Owner verdict

Attended session `04d9929e426bad69594fc0455bcc06ea` (state `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2674-author-source-v001`, handed back 2026-12-18): `author-source-behind` and `author-source-github-ahead` accepted; `author-source-line` rejected, "This is garbage ux". The redesign is BPR-2677. Host stopped and frozen build removed.
