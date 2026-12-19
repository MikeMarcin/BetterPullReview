---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "Windows Release build 188: nine qualification failures, from two courses and two half-written test binaries"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["win"]
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 188 Windows qualification-release (99aaa0d3d): 9 failures, each also failing alone with --jobs 1; build 183 (27c9e6bae) passed them on the same PC","related_cards":["BPR-2197","BPR-2512","BPR-2673","BPR-2684"],"release_tree_action":"Delete tests/end_to_end/Release/{attended_recent_replay,better_pull_review_thread_resolution_refresh,agent_antigravity_question_public_path}.exe in the release build tree and rebuild; no source change cures a stale half-written image"}
acceptance: [{"criterion":"AC1: each failure's cause is named from a measurement on Windows","outcome":"pass","revision":"dd291d6b3","evidence":{"kind":"command","detail":"Windows PC, D:/bpr-fix-win188 (origin/main de0669def plus this branch), windows-dev preset, Release. file_reveal_host.exe from the 188 tree fails 'a file of the worktree is revealed' run alone (exit 3). A diagnostic in test_the_switcher_folds_to_glyphs printed at the floor: window 926 = minimumWidth, Author open_named, toolbar hint 836, identity 143, room 221 for a 217-pixel name; after choosing Overview the face is glyphs. Launching attended_recent_replay.exe from the 188 tree gives 'This version of %1 is not compatible' (bad image). Both it and better_pull_review_thread_resolution_refresh.exe (and agent_antigravity_question_public_path.exe) are about 80 MB with their second half zero, written 2026-12-18 17:50:12, the second the build-184 compile log stops mid-link."}},{"criterion":"AC2: the nine failures pass on Windows Release with the fix","outcome":"pass","revision":"dd291d6b3","evidence":{"kind":"command","detail":"Windows, D:/bpr-fix-win188/build/windows-dev, ctest -C Release -j 1 -R '^(application_file_reveal_host|qt_workbench_title_row_scale_(100|125|200)(_wide)?|qt_workbench_window_scale_(100|125|200)|application_thread_resolution_refresh|application_attended_recent_replay)$': 12/12 passed, including the three _wide rows. The two end-to-end courses pass unchanged once their executables are linked whole."}},{"criterion":"AC3: the changed courses still pass on macOS","outcome":"pass","revision":"dd291d6b3","evidence":{"kind":"command","detail":"macOS, dev preset (Debug) of dd291d6b3, ctest -j 1 -R the same rows less the two Windows-only Not Run courses: application_file_reveal_host, qt_workbench_title_row_scale_{100,125,200}{,_wide} and qt_workbench_window_scale_{100,125,200}, 10/10 passed. clang-format 22.1.8 left both changed files unchanged."}}]
---

# BPR-NNNN: Windows Release build 188 qualification failures

## What is wrong

Windows Release qualification of release 0.6.0 build 188 (99aaa0d3d)
failed nine rows, each also alone with `--jobs 1`. Build 183 (27c9e6bae)
passed all nine on the same PC. macOS and Ubuntu 188 passed.

1. `qt_workbench_title_row_scale_{100,125,200}` and
   `qt_workbench_window_scale_{100,125,200}`:
   `FAILED: choosing another mode moves the name to it`.
2. `application_file_reveal_host`:
   `FAILED: a file of the worktree is revealed`.
3. `application_thread_resolution_refresh` and
   `application_attended_recent_replay`: CTest `Not Run` / `BAD_COMMAND`,
   `Process not started ... [unknown error]`.

## Causes

**The switcher course (1).** `test_the_switcher_folds_to_glyphs` assumed
that if Author's name fits at the window's floor, Overview's name also fits
there after Overview is chosen. The fold measures the open mode's own name
(`switcher_face_fits`), and "Overview" is wider than "Author". On Windows the
floor is 926 pixels. That is the yielded review bar, which has been wider
since BPR-2684 kept Seen, Read and Accept in Author. At that floor the short
title leaves Author 221 pixels for a 217-pixel name, so Author keeps its
name. Overview's name does not fit, and the switcher correctly falls back to
glyphs. With the narrower Author bar of build 183 the floor was the platform's
902, the short title already showed glyphs, and the check never ran. This is
a course defect. The product follows its rule.

**The reveal course (2).** BPR-2673's `file_reveal_host_tests.cpp` built the reveal
host with `core::file_manager::finder` on every platform. On Windows the
worktree root is `C:\...`, which Finder's planning rejects as no full path,
so the first reveal returned `unusable_root`. The application builds the host
with `application::native_file_manager()`, which is Explorer on Windows. The
course did not. It is new since build 183, which is why 183 passed.

**The two "Not Run" rows (3).** These come from the build tree, not the
source. The build-184 Release compile log stops at 17:50:13, partway through
linking. Three executables were left at about 80 MB with their second half
zero-filled: the two failing courses and
`agent_antigravity_question_public_path.exe`. Windows refuses to load them
("This version of %1 is not compatible"), so CTest cannot start them. Their
timestamps are newer than their inputs, so MSBuild has treated them as up to
date in every build since. Built fresh from the same source, both courses
pass.

## Fix

- `tests/workspace_contract/file_reveal_host_tests.cpp` builds the host as
  the application does: `native_file_manager()`, plus a Windows directory on
  Windows. Each launch is checked in its own manager's form: `open -R` for
  Finder, `/select,"…"` for Explorer and `ShowItems` for freedesktop. Paths
  use native separators.
- `tests/adapters_qt/workbench_window_tests.cpp`, after choosing Overview at
  the floor, widens the window 4 pixels at a time until the switcher leaves
  glyphs. It then expects the first face past glyphs to name Overview alone.
  The loop is capped at `font_width(1'100)`.
- No product change. No CMake change: the registration and test commands for
  (3) are correct.

## Release tree

The release build tree at `D:/BetterPullReview-release-v060/source/build/windows-dev`
still holds the three half-written executables. Delete
`tests/end_to_end/Release/attended_recent_replay.exe`,
`better_pull_review_thread_resolution_refresh.exe` and
`agent_antigravity_question_public_path.exe` there, then rebuild before
qualifying again. A zero-tail scan of that tree found no other Release images
like this.
