---
schema: "implement-rfc.card.v1"
id: "BPR-2677"
title: "Author's diff wears one notice, only when it is not current"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2677--BPR-2677--afd2f572a099.json","found_by":"owner, 2026-12-18, rejecting BPR-2674's line over the diff in attended session 04d9929e426bad69594fc0455bcc06ea: \"This is garbage ux\"; asked which direction to take: \"put a deep-worker to /frontend-design it\"","related_cards":["BPR-2674","BPR-2664","BPR-2642","BPR-2172"],"related_rfcs":["RFC-BPR-0108","RFC-BPR-0114"],"frontend_design":"frontend-design:frontend-design loaded before any candidate was drawn","attended":{"session":"c217f316c0781387fb5b184d2c43419b","state":"/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2677-author-source-notice-v001","lifecycle":"checked, initialized, prepared, four questions ready; not served; no verdict yet","frozen_root":"/Users/jaeger/bpr-2677-author-source-notice-v001.b1n0xgwn","frozen_commit":"5f9ca8b44d09"},"renders":"/Users/jaeger/bpr-2677-design-renders"}
acceptance: [{"criterion": "AC1: the core names at most one notice for Author's diff, none when it is current, and writes its sentence, its detail and its button", "outcome": "pass", "revision": "5f9ca8b44", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_author_source$'", "detail": "Passes (author-source-tests:pass). In sync, with commits not yet pushed, with an earlier capture the author chose, and with GitHub unread there is no notice. A capture behind its branch or its worktree is capture_behind with Refresh; GitHub behind or its head not fetched is github_ahead with Fetch and Update only where the update can run; diverged, a full draft and a file with uncommitted changes have a sentence and no button. A capture behind comes before GitHub ahead, and GitHub ahead before a full draft. No sentence holds a commit; the detail holds both. While something runs the offer stays and is not enabled. Over the Edit view only what GitHub has is said."}}, {"criterion": "AC2: in the window nothing stands over a current diff; otherwise one row stands between the document tabs and the code with the warning mark, one sentence and one push button, whole at its size, wrapping in a narrow column", "outcome": "pass", "revision": "5f9ca8b44", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_local_draft_window_native_look|qt_local_draft_window_source_notice_native_look)$'", "detail": "All three pass (the_diff_says_when_it_is_not_current prints source-notice:pass; the third row runs it under Cocoa, where the button is the platform's). In sync the notice is hidden and the code starts where the tabs end. Behind: the sentence, the commits as tooltip and accessible description, the mark, one default push button named Refresh that is whole (no cut control), the amber ground, the row between tabs and code, wrapping when the column narrows, and the press reaching the window. Busy keeps the button, disabled. The Edit view hides a capture's notice. A pull request's worktree shows the file on disk with no notice and the code back where it was. GitHub ahead by 3 says so with no button where the update cannot run, and over the Edit view too."}}, {"criterion": "AC3: end to end on a real worktree and a local stand-in for GitHub, a current diff has nothing over it, GitHub ahead is one notice whose Fetch and Update removes it, and a local draft behind its branch is one notice whose Refresh removes it", "outcome": "pass", "revision": "5f9ca8b44", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_author_source_desktop_public_path|application_author_source_look_(current|behind|github-ahead))$'; the same four with qt_local_draft_window and qt_local_draft_window_source_notice_native_look under BPR_TEST_TIME_SCALE=3 BPR_TEST_JITTER_SEED=2677 BPR_TEST_FONT_STRETCH=125 ctest --preset dev -j 3", "detail": "All four pass, and all six pass under the slow clock, jitter seed 2677 and the font 25 percent wider, three at a time. Through the composed window with its document tabs: after a commit and a push from a pull request's worktree nothing stands over the diff and the status line says Up to date; with GitHub one commit ahead and not fetched the notice reads \"GitHub has commits your branch does not.\", its tooltip names both commits, no commit is in the sentence, and the default button Fetch and Update removes the notice; a local draft whose branch moved reads \"This diff is behind your branch.\" with Refresh, which removes it. scripts/run_test_suite.py's hostile profile could not start in this worktree: its preflight needs the MASK-deployed implement-rfc skill, which a worktree does not have."}}, {"criterion": "AC4: the courses beside it still pass", "outcome": "pass", "revision": "5f9ca8b44", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_response_desktop_public_path|application_update_from_target_public_path|application_update_from_target_desktop_public_path|application_update_from_target_desktop_public_path_macos_style|application_local_draft_desktop_public_path|application_local_draft_author_desktop_public_path|application_local_draft_author_desktop_public_path_macos_style|application_local_draft_tour_desktop_public_path|application_local_draft_check_desktop_public_path|application_local_draft_self_review_desktop_public_path|application_feedback_fix_desktop_public_path|application_feedback_result_desktop_public_path|application_local_draft_publication_desktop_public_path|application_local_draft_workflow_desktop_public_path|application_composed_drawer_fit_scale_100|application_review_round_trip_composition_contract|qt_drawer_surfaces_fit_scale_100|qt_file_reveal_menu|qt_local_edit_find_scale_(100|125|200)|core_local_draft|core_author_mode|test_waits_contract|test_network_isolation_manifest)$'", "detail": "All pass. The composition contract needed no reseal. test_network_isolation_manifest failed first: BPR-2674 registered application_author_source_desktop_public_path and its three looks WINDOWS_UNCONTAINED with no entry in WINDOWS_UNCONTAINED_TESTS; this card adds the four pins, unmeasured (registered on macOS), and the manifest passes."}}, {"criterion": "AC5: the change keeps the layer boundaries and the repository gates", "outcome": "pass", "revision": "5f9ca8b44", "evidence": {"kind": "command", "command": "python3 scripts/verify_architecture_boundaries.py --root . --gate architecture; the same with --gate core; python3 _coding-standard/scripts/format.py --dry-run on the changed sources; python3 scripts/verify_documentation.py --root .; python3 _coding-standard/scripts/tidy.py --build-dir build/dev --paths <the changed translation units>; python3 tests/scripts/freeze_attended_build_tests.py", "detail": "architecture_boundaries: 0 violations and core_dependency_boundary: 0 violations (run with the main checkout's byte-identical script, whose rule engine is deployed; this worktree has none). clang-format 22.1.8 reports nothing on the 13 changed sources. DOCUMENTATION_OK. clang-tidy 22 passed on the six changed translation units; its seven warnings are in lines this card did not write (five static test strings, one std::endl, one local name). FREEZE_ATTENDED_BUILD_OK."}}]
---

# BPR-2677: Author's diff wears one notice, only when it is not current

## What the owner said

[[BPR-2674]] made Author's diff follow its worktree and stood a line over
every diff: "Files on disk, over local branch 4e99e18, against its merge base
with main, cbc3fd9. GitHub head 4e99e18 is the same commit." It turned amber
and offered Refresh or Fetch and Update when something differed.

The owner's verdicts on 2026-12-18 (session
`04d9929e426bad69594fc0455bcc06ea`): the diff behind its branch and GitHub
ahead of the branch were accepted. The line itself was rejected: "This is
garbage ux". Asked which direction to take: "put a deep-worker to
/frontend-design it".

So the behaviour stays and the line goes.

## Design

`frontend-design:frontend-design` was loaded first and the candidates were
drawn with it.

What the line got wrong, read against the owner's verdicts:

- It was always there. A diff that is current needs nothing said over it.
- Its headline was two commit hashes and the words "merge base". The author
  wants to know whether the diff is current and what to press.
- Its action was a small quiet button at the end of a wrapped sentence.

The principles the candidates share:

1. Silence is the default. In sync, nothing is drawn and the code stands
   directly under its tab.
2. One sentence a person would say, about the diff or the branch, with no
   commit in it: "This diff is behind your branch."
3. One push button of the platform's own, named as the same action is named
   everywhere else in the application.
4. Commits are a tooltip.
5. Nothing invented: the warning mark and amber ground of the Placement
   warning ([[BPR-2172]]), the window's font, the palette's colours.

Three candidates were built in the real window and drawn by the desktop
course under Cocoa, off screen:

| | Where | What it costs |
|---|---|---|
| A, strip | One row between the document tabs and the code | One row, only while something is wrong |
| B, tab row | At the right end of the document tab strip | No row; a short phrase and a small chip beside the tabs |
| C, card | A rounded warning card over the code | Two rows; the commits are on its face |

**A is built.** The reasons:

- The file's tab is the wrong owner. A diff behind its branch is the draft's
  capture, and GitHub ahead is the branch: neither is a property of one file.
  The strip also stays over a report's and the tour's tab, where the notice
  has nothing to say.
- The tab row cannot hold it. The strip is 28 pixels high; a platform push
  button asks for 32 and is cut (the course refused it: "authorSourceOffer
  'Fetch and Update' is 28 high and asks for 32"). With a chip instead, "GitHub
  is ahead" and "Fetch and Update" take half of the document column at the
  window's default size and squeeze the file's tab; a second tab makes them
  scroll. The words must also shrink to a phrase that drops its subject.
- The card spends two rows and puts the commits back on the face, which is
  what the owner called secondary.
- A row over the code is where the thing it describes is, with the button at
  the end of the reading line. It moves the code down by one row only when
  there is something to act on.

The renders of all three are kept at `/Users/jaeger/bpr-2677-design-renders`
(outside the repository) and are the options of the owner's decision
question.

## What the notice says

`core::decide_author_source` names one notice at a time, the one the author
can act on first.

| State | Sentence | Button |
|---|---|---|
| In sync, unpushed commits, an earlier capture the author chose | nothing | none |
| The captured diff is behind the branch | This diff is behind your branch. | Refresh |
| It is behind the worktree (the target or merge base moved) | This diff is behind your worktree. | Refresh |
| GitHub has commits the branch lacks, counted | GitHub has 3 commits your branch does not. | Fetch and Update |
| GitHub's head is not fetched yet, so it cannot be counted | GitHub has commits your branch does not. | Fetch and Update |
| The branch and GitHub each have commits the other lacks | Your branch and GitHub each have commits the other lacks. Merge GitHub's branch into yours in your worktree. | none |
| Behind, and the draft keeps as many captures as it may | This diff is behind your branch. This draft keeps 32 captures at most, so it cannot be refreshed. | none |
| The file has uncommitted changes a captured diff does not show | This file has uncommitted changes that this diff does not show. Edit shows them. | none |

The tooltip names the commits: "This diff shows your branch at 557e212. It is
now at 7e5f56c.", "Your branch is at 18a7f7c. GitHub's is at 6e0abd6."

## What changed

- `src/core/include/bpr/core/author_source.hpp`, `src/core/src/author_source.cpp`:
  `author_source_notice` and the smaller `author_source`; `decide_author_source`
  names one notice and whether its button can be pressed;
  `author_source_words_of` writes the sentence, the detail and the button.
- `src/adapters/qt/src/author_source_notice_view.cpp` (was
  `author_source_line.cpp`): the row. Hidden when there is no notice. The
  Placement warning's mark and ground, a wrapped sentence, and a push button of
  the platform's own that is the window's default while it stands. One polite
  announcement when a notice appears.
- `src/adapters/qt/src/workbench_window_author_source.cpp`: the facts. The
  button is offered where the update can run and greyed while a read, a
  capture or a run is under way, where the line used to drop it.
- `tests/end_to_end/author_source_desktop_public_path.cpp`: the course shows
  the file's document tab and makes its window the active one, so a look is
  the application's.
- `tests/adapters_qt/CMakeLists.txt`: `qt_local_draft_window_source_notice_native_look`,
  the notice under Cocoa.
- `scripts/verify_test_network_isolation.py`: the four pins [[BPR-2674]]'s
  rows lacked.

## Attended look

Prepared and not served.

- Session `c217f316c0781387fb5b184d2c43419b`, a fresh state directory
  `/Users/jaeger/.mask/attended-review/owner-review-20261218-bpr2677-author-source-notice-v001`,
  initialized against the checkout `/Users/jaeger/Documents/GitHub/BetterPullReview`.
- Four questions, in this order: `notice-1-design` (a choice among A, B and
  C, each with its render), then Accept or Reject on the frozen build for
  `notice-2-current` (nothing shown), `notice-3-behind` and
  `notice-4-github-ahead`.
- Lifecycle: checked, initialized and prepared on 2026-12-18. The choice is
  ready as static material; the three build questions were marked ready with
  their launcher's own `--check` as evidence. No verdict has been asked for or
  given.
- Frozen root `/Users/jaeger/bpr-2677-author-source-notice-v001.b1n0xgwn`,
  frozen from `5f9ca8b44d09` by `scripts/freeze_attended_build.py freeze --name
  bpr-2677-author-source-notice-v001 --fixture bot-threads-v1 --open-file
  src/adapters/qt/src/conversation_cards_view.cpp
  --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
  --also-author-source`. Tests on, the Fixture agent, no real agent program
  started. Each launcher's `--check` reached its `ATTENDED_SOURCE_<look>` line;
  run off screen without `--check`, each look reached the same line and
  stayed open. Remove the root with `scripts/freeze_attended_build.py remove`
  once the look is taken.
- The Now pictures are off-screen renders made by the frozen course itself.
  The option pictures are the kept candidate renders.

A first freeze, from `67509d3185c2`, failed its own check once:
`launch-source-github-ahead.py` reached `ATTENDED_SOURCE_github-ahead` and
then its `stop()` raised `PermissionError` from `os.killpg`. The look had not
crashed: the same launcher's `--check` then passed 13 times out of 13 on that
root, and the look held off screen stayed open. That root was removed with the
tool and the build frozen again. The launcher template does not handle
`EPERM` from `killpg`; this card did not change it.

## Not verified

- The owner's choice among the three candidates and their look at the built
  notice.
- Windows and Linux: nothing was built or run there. The four pins say so.
- VoiceOver reading the notice. The accessible name, description and the one
  polite announcement are checked through Qt's own interfaces only.
- The core-only preset was not built; the core dependency gate reports 0
  violations.

## Not in this card

- What [[BPR-2674]] decided about following a worktree, which comparison
  Files shows, and when the worktree is read. None of it changes.
- The 32-capture ceiling.
- The Workflow drawer's own words for a branch behind its pull request.


## Owner verdict

Attended session `c217f316c0781387fb5b184d2c43419b` (state `~/.mask/attended-review/owner-review-20261218-bpr2677-author-source-notice-v001`), handed back 2026-12-18. Host stopped; frozen root removed.

- `notice-1-design`: selected A (a row over the code). Note: "I like the style of A with the content of C."
- `notice-2-current`: accepted.
- `notice-3-behind`: accepted. Note: prefers the phrasing of C.
- `notice-4-github-ahead`: accepted. Note: prefers the phrasing of C.

The wording change goes to BPR-2678.
