---
schema: "implement-rfc.card.v1"
id: "BPR-2662"
title: "Open on GitHub from a babysat line's menu on Home"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2662--BPR-2662--5c0284d00702.json","found_by":"owner, 2026-12-17: \"I should be able to go to the GitHub pr page from a babysitted context menu on home.\"","related_cards":["BPR-2557","BPR-2567","BPR-1338"],"related_rfcs":["RFC-BPR-0138","RFC-BPR-0144"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "04b198cd4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_babysitting_status_widgets$'", "detail": "Passes (test_line_menu_opens_on_github): the line's menu holds homeBabysatLineOpenOnGithub worded Open on GitHub right after Show in Home; with no page dispatch it is disabled; on a babysat line it is enabled and names that line's pull request; on an ended line Show in Home is off and Open on GitHub is still offered and names the ended line's pull request."}}, {"criterion": "AC2", "outcome": "pass", "revision": "04b198cd4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_babysitting_public_path|application_babysitting_startup|application_babysat_(preparation|update|update_reasons)_public_path|application_check_failure_public_path|qt_babysitting_preparation_widgets|qt_workbench_window_scale_100)$'", "detail": "All pass, offscreen. application_babysitting_public_path: the line menu reads Babysitting Status, Show in Home, Open on GitHub, -, Babysitting Options…, Babysitting Log, -, Stop Babysitting; Open on GitHub on #4032's babysat line opens https://github.com/octo-org/review-repository/pull/4032 in the composition's recording browser, one more open than before. No file under src/app changed, so the round-trip composition digest stands."}}, {"criterion": "AC3", "outcome": "pass", "revision": "04b198cd4", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths src/adapters/qt/src/home_babysitting_section.cpp src/adapters/qt/src/workbench_window_babysitting.cpp tests/end_to_end/babysitting_public_path_tests.cpp && PYTHONPATH=.agents/skills/implement-rfc/scripts python3 scripts/verify_documentation.py --root .", "detail": "clang-format 22.1.8: formatting check passed on 2808 files; clang-tidy clean on the three files; DOCUMENTATION_OK. tests/adapters_qt/babysitting_status_widgets_tests.cpp reports three bugprone-throwing-static-initialization findings on its namespace-scope ref, head and heading constants, unchanged since fe328807a; not addressed here. The full-tree coding-tidy target was not run."}}]
---

# BPR-2662: Open on GitHub from a babysat line's menu on Home

## What the owner asked

2026-12-17:

> I should be able to go to the GitHub pr page from a babysitted context menu
> on home.

## What was there

Home's own row menu (`HomeRowMenu`, a queue row or a Recently viewed row,
babysat or not) already holds the window's Open on GitHub ([[BPR-1338]]).
The Babysitting section's line menu (`homeBabysatLineMenu`) held Babysitting
Status, Show in Home, Babysitting Options…, Babysitting Log and Stop
Babysitting, and no way to the pull request's page; the line's title opens
the review, not the page.

## Change

- The line's menu gets **Open on GitHub**, worded as a Home row's, right
  after Show in Home. It is offered on every line, an ended one too, whose
  pull request is still on GitHub.
- It names the line's `core::pull_request_ref` through a new
  `home_babysitting_section::set_page_dispatch`; the window wires it to its
  existing `open_pull_request_page`, which the babysitting status's Open on
  GitHub button already uses. The host admits the ref as a Home queue row's
  (`core::admit_queue_pull_request_page`) and opens it in the window's
  browser; Qt builds no address.
- RFC-BPR-0138's line-menu paragraph records the amendment.

No core decision changed: the line menu's offers were and stay a projection
of the line's `Ended` and its dispatches; whether a page may open is the
host's admission, already covered.

## Acceptance

- **AC1** The babysat line's menu offers Open on GitHub after Show in Home,
  on a babysat and an ended line, disabled with no page dispatch, and names
  the line's pull request (`qt_babysitting_status_widgets`).
- **AC2** Through the real composition, Open on GitHub on a babysat line
  opens `https://github.com/octo-org/review-repository/pull/4032` in the
  recording browser (`application_babysitting_public_path`).
- **AC3** Format, tidy and the documentation gate pass.
