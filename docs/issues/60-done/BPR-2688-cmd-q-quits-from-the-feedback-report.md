---
schema: "implement-rfc.card.v1"
id: "BPR-2688"
title: "Cmd+Q quits from the feedback report"
status: "Done"
rfcs: []
depends_on: ["BPR-2683"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2688--BPR-2688--248435515ede.json","found_by":"the owner, 2026-12-18, on the BPR-2683 answer look","scope":"frozen-look only: the look composed the window without the host quit callback; the product wires it","attended":"none: not a product defect"}
acceptance: [{"criterion": "AC1: the cause is found and said: frozen-look quirk or real defect", "outcome": "pass", "revision": "78895c083", "evidence": {"kind": "command", "command": "QT_QPA_PLATFORM=offscreen build/dev/tests/end_to_end/feedback_implement_desktop_public_path --git /usr/bin/git --agent build/dev/src/app/bpr_fixture_agent --attended-response answer --check", "detail": "With the look's quit wiring removed the check fails at \"the look's Quit can be chosen\": quitProfilesAction is disabled. The look holds the real workbench window, whose Quit is enabled only by set_profile_management_dispatch; the application gives it one (src/app/src/profile_desktop.cpp), the look gave it none. No event filter, modal state or close veto in the report touches the key."}}, {"criterion": "AC2: Quit works in the look from every report field", "outcome": "pass", "revision": "78895c083", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_implement_.*|test_waits_contract)$'", "detail": "5 of 5 pass. Each look's --check presses Quit's key, delivered as the platform plugin delivers it (offered to the shortcut map first), on the report and in every visible field: 11 fields on answer and answered (the yellow boxes among them), 16 on undecided, every press reaching Quit, and a last press inside the event loop leaves the look. The rows require QUIT_FROM_FIELDS before the look's ready line."}}, {"criterion": "AC3: the gates pass", "outcome": "pass", "revision": "78895c083", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; python3 scripts/verify_documentation.py --root .", "detail": "clang-format 22 check passes (2853 files); documentation gate passes with main merged in (b141c1462; before the merge it refused only main's NEXT_ID behind another lane's reservation)."}}, {"criterion": "AC4: every other attended look that holds a workbench window itself can be quit; the Feedback looks' checks prove it from every field", "outcome": "pass", "revision": "cdd9b9c24", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_feedback_(implement|evaluation|result|response)_look_.*|application_feedback_(implement|evaluation|result|response)_desktop_public_path|test_waits_contract)$'", "detail": "19 of 19 pass: the 14 look rows (implement answer, answered, undecided; evaluation items and iterated; result iterated; response plan, published, refused, replies, raised-proposal, raised-result, behind, no-change), each pressing Quit's key on its page and in every visible field and leaving through it, and the four courses. The ten other looks that hold a workbench window without the host's quit (babysat preparation, check failure, change arrows, diff zoom, home next move, home oversized, line details, Overview summary, personal discovery twice, update from target twice) call e2e::let_the_look_quit and build. test_network_isolation_manifest names none of the new rows (its remaining refusals, application_review_tour_publication_moved and _fixed and an unbuilt gh_cli_git_smart_transport, are not this card's); architecture_boundaries cannot run in this worktree (cpp-architecture-rules not deployed). clang-format 22 check passes."}}]
---

# BPR-2688: Cmd+Q quits from the feedback report

The owner reported this on the BPR-2683 look (`launch-implement-answer.py`, the answer box in the Address feedback report): "cmd+q wasnt closing the app anymore."

Find out whether this is a frozen-build or launcher quirk, or a real defect. Suspects:
- BPR-2683's keep-focus rebuild (`kept_scroll_place`) or its Return handling swallowing the shortcut;
- an event filter or a modal state.

Reproduce it in a test, fix it, and make sure Quit works from every report field.

## Root cause

A frozen-look quirk, not a product defect. The `--also-feedback-implement`
looks (`launch-implement-*.py`) run
`test_feedback_implement_desktop_public_path --attended-response LOOK`, which
holds the real workbench window. The window's Quit
(`quitProfilesAction`: File > Quit, `QAction::QuitRole`, so the macOS
application menu's Quit and Command-Q) is enabled only when the host hands it
something to do through `set_profile_management_dispatch`. The application
does (`src/app/src/profile_desktop.cpp`); the look did not, so Quit was grey
and its key did nothing. BPR-2683's Return handling and `kept_scroll_place`
do not touch the key: the report has no event filter that eats it, no modal
state and no close veto.

Reproduced offscreen before the fix: the look's check fails at "the look's
Quit can be chosen".

## What changed

- The look quits as the application does: `hold_look` gives the window a
  quit that ends the event loop, and closing the window ends it too.
- Each look's `--check` (the three `application_feedback_implement_look_*`
  rows and the freeze's own check) activates the window and presses Quit's
  key, delivered as the platform plugin delivers it, on the report and in
  every visible field of it (11 on `answer` and `answered`, 16 on
  `undecided`), then once more inside the event loop, and leaves through it.
  The offscreen platform binds no standard Quit key, so the check gives Quit
  Ctrl+Q (Command-Q on macOS) there after confirming the action carries the
  platform's own binding.

### Every other look that holds a workbench window

At the coordinator's request the same quit reaches every attended hold in
`tests/end_to_end` that held a workbench window without one. The quit is
`e2e::let_the_look_quit` (`tests/end_to_end/attended_look_quit.hpp`); the
probe is `e2e::quit_from_every_field`
(`tests/end_to_end/attended_look_quit_probe.hpp`, which needs QtGui's
versioned private headers: `bpr_attended_look_quit_probe(target)` in
`tests/end_to_end/CMakeLists.txt`).

- With the probe in `--check`, and a ctest row per look: Feedback
  response (eight looks), evaluation (`items`, `iterated`), result
  (`iterated`) and implement (three).
- The quit only: babysat preparation, check failure, change arrows, diff
  zoom, home next move, home oversized, line details, Overview summary,
  personal discovery (two holds) and update from target (two holds).
- Already wired before: ask menu, explain file, suggest change, returning
  review, review tour composition.
- Left alone, because lanes working on Author mode and tours were open at
  the same time: `author_source_desktop_public_path` and
  `review_tour_publication_public_path` hold a workbench window without
  the quit too.
