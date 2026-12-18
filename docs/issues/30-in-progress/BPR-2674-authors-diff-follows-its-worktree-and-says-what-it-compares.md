---
schema: "implement-rfc.card.v1"
id: "BPR-2674"
title: "Author's diff follows its worktree and says what it compares"
status: "In Progress"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2674--BPR-2674--aca0d37b0291.json","found_by":"owner, 2026-12-18: \"In Author mode, I am currently looking at the diff of a file and it doesn't match what's on GitHub. It matches an earlier commit and refreshing doesn't seem to update what I'm seeing in the app.\"","related_cards":["BPR-2196","BPR-2215","BPR-2642","BPR-2664","BPR-2070"],"related_rfcs":["RFC-BPR-0108","RFC-BPR-0113","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before the line's wording and layout were written"}
acceptance: [{"criterion": "AC1: the core decides whether a draft's captured comparison follows its worktree, which comparison Author's diff shows, and every word of the line that names it", "outcome": "pass", "revision": "9abfee68e", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_source$'", "detail": "Passes (author-source-tests:pass): a pull request's worktree whose head moved is captured without a press; a selected working file, an agent question, or a draft with no pull request is offered Refresh instead; Files in a pull request's worktree shows the file on disk, and a capture whose file has uncommitted changes on disk says so; the line's sentences for captured, earlier, behind and full captures and for GitHub's head same, ahead, behind, diverged, missing and unread."}}, {"criterion": "AC2: through the real draft host on a real worktree, a commit in a pull request's worktree is captured with no Refresh pressed, the file in front stays in front with the new contents, a Refresh with nothing new captures nothing, and a selected working file holds the capture until the author's Refresh", "outcome": "pass", "revision": "9abfee68e", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^author_worktree$'", "detail": "Passes (pull-request-worktree-followed:pass, then the rest of author-worktree:pass) with the installed Git, the SQLite draft store and the xdiff matcher: captures go 1, 2, 3 on two commits with no press, the open file's captured after side is the committed text each time, Refresh with nothing new leaves 3, a selected working file leaves 3 with Refresh offered, and the author's Refresh makes 4."}}, {"criterion": "AC2b: through the real worktree host, a file shown for Files in a pull request's worktree is compared against the merge base with the file on disk on the right (the bytes Edit reads), is read again at the next read of the worktree, and keeps its comparison and place when the same worktree is opened under another merge base", "outcome": "pass", "revision": "9abfee68e", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(local_changes|local_draft|local_draft_change_run|local_draft_publication)$'", "detail": "All four pass. local_changes holds the new block: open_file_in(whole_pull_request) names the merge base as the left commit and shows the uncommitted file on disk on the right, equal to the bytes kept for Edit; an edit on disk shows after refresh(); a reopen under another base keeps the comparison and the file; GitHub's branch is unread again after a reopen. It first failed on 'a draft with no pull request still waits for Check Again' while the reopen kept GitHub's last read; that retention was removed."}}, {"criterion": "AC3: the window's Refresh, on a local draft, reads the worktree and GitHub's branch and is offered when no pull request was read; the line stands over Author's diff, turns amber and offers Refresh or Fetch and Update", "outcome": "pending", "revision": "9abfee68e", "evidence": {"kind": "observation", "detail": "Written and compiled, not run: tests/adapters_qt/local_draft_window_tests.cpp the_diff_says_what_it_compares (ctest local_draft_window). The Qt adapter library was not linked: free disk fell under the lane's 5 GiB floor (4.6 to 4.9 GiB) during the build, which was stopped."}}, {"criterion": "AC4: end to end on a real worktree and a local stand-in for GitHub, a commit and push from a pull request's worktree show in the open diff and in a reopened diff, without Refresh and with it; the Edit view and the diff show the same after side, committed or not; GitHub ahead of the branch is flagged and Fetch and Update mends it; a local draft with no pull request says its capture is behind and Refresh captures it", "outcome": "pending", "revision": "9abfee68e", "evidence": {"kind": "observation", "detail": "Written and compiled, not linked or run: tests/end_to_end/author_source_desktop_public_path.cpp (ctest application_author_source_desktop_public_path and application_author_source_look_current, _behind, _github-ahead). Same disk floor. tests/end_to_end/feedback_response_desktop_public_path.cpp was changed for the automatic following and compiled, not run."}}, {"criterion": "AC5: the owner accepts the line's wording and layout, the behind capture with Refresh, and GitHub ahead with Fetch and Update on a frozen build", "outcome": "pending", "revision": "9abfee68e", "evidence": {"kind": "observation", "detail": "No attended session exists yet. A frozen tests-on build needs several GiB that the disk did not have. The draft v3 manifest (three build questions, one Accept or Reject each) passes the attended-review check except for the Now images, which come from the course's own captures."}}, {"criterion": "AC6: the change keeps the layer boundaries and the repository gates", "outcome": "pass", "revision": "9abfee68e", "evidence": {"kind": "command", "command": "python3 scripts/verify_architecture_boundaries.py --root . --gate architecture; the same with --gate core; python3 _coding-standard/scripts/format.py --dry-run on the 26 changed sources; python3 scripts/verify_documentation.py --root .; cmake -P application_review_round_trip_composition_contract.cmake with BPR_PROVIDER_INVENTORY_SOURCE_FILE and BPR_APP_SOURCE_ROOT; python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <the 19 changed translation units>", "detail": "architecture_boundaries: 0 violations and core_dependency_boundary: 0 violations (run with the main checkout's identical script, whose rule engine is deployed; this worktree has none). clang-format 22.1.8 reports nothing. DOCUMENTATION_OK. ASYNC_MUTATION_HOST_INVENTORY_OK with no reseal: local_draft_desktop.cpp and .hpp are not among the production manifest's sources. Every changed translation unit compiled under the dev preset's warnings-as-errors; the Qt adapter units were compiled before a whitespace-only reformat. clang-tidy 22 passed on all 19 changed translation units with no finding in the new source files; the new end-to-end course carries the warnings its neighbours carry (namespace-scope constant strings, std::endl on the line a launcher waits for)."}}]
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
- **RFC-BPR-0114** and **RFC-BPR-0108** record the amendment.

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

## Not verified

See the acceptance list: the Qt case and the end-to-end course compile and
were not linked or run, the related desktop courses were not rerun, and no
attended session was prepared. Free disk fell under the lane's 5 GiB floor
while the Qt and composition libraries were building, so the build was
stopped.
