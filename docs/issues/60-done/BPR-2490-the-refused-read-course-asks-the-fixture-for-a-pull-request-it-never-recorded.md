---
schema: "implement-rfc.card.v1"
id: "BPR-2490"
title: "The refused-read course asks the fixture for a pull request it never recorded, so the GitHub CLI denial reads as unusable data"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","found_by":"the RFC-BPR-0134 implementer, 2026-12-03, on main: application_setup_destination_public_path fails","reservation":"docs/issues/_reservations/BPR-2490--BPR-2491--caebd75a08bd.json","breaking_commit":"8a4ac5d0a","related":["BPR-1200","BPR-2468"],"acceptance":["BPR-2490:denial-carded","BPR-2490:neighbours","BPR-2490:gates"]}
acceptance: [{"criterion":"BPR-2490:denial-carded","outcome":"pass","revision":"0c2539d81","evidence":{"kind":"command","detail":"failed before on a9e9d67fd (no card; Home line 'GitHub returned data that BetterPullReview could not safely use.'); passes with the pull request read recorded and refused","command":"ctest --preset dev -R '^application_setup_destination_public_path$'"}},{"criterion":"BPR-2490:neighbours","outcome":"pass","revision":"0c2539d81","evidence":{"kind":"command","detail":"refused_first_read, selected_file_safety, nested_overview_folders, account_setup, profile_multi_window, home_open_feedback (device and --gh-cli), close_review pass","command":"ctest --preset dev -R '^(application_(refused_first_read|selected_file_safety|nested_overview_folders|account_setup|profile_multi_window|home_open_feedback|home_open_feedback_cli)_public_path|application_close_review)$'"}},{"criterion":"BPR-2490:gates","outcome":"pass","revision":"0c2539d81","evidence":{"kind":"command","detail":"clang-format 22.1.8 clean; tidy.py --warnings-as-errors on github_public_path_fixture.cpp passed; documentation gate DOCUMENTATION_OK","command":"python3 _coding-standard/scripts/tidy.py --warnings-as-errors --paths src/app/src/github_public_path_fixture.cpp; python3 scripts/verify_documentation.py --root ."}}]
---

# BPR-2490: The refused-read course asks the fixture for a pull request it never recorded

## Observed

`application_setup_destination_public_path` on main (`a9e9d67fd`) fails:

> FAILED: the composed refusal is a permission denial on this account, and the card offers another account

Home showed no refusal card. Its line said "GitHub returned data that
BetterPullReview could not safely use." for
`github.com/octo-org/inaccessible-repository#17`.

## Cause

Test fixture, not product. Since [[BPR-2468]] (`8a4ac5d0a`, "Reuse the base
repository when opening a PR through the GitHub CLI"), an authenticated read
through the GitHub CLI asks for the pull request first and reads the
repository from its `base.repo`. The connected-CLI github.com course runs
`check_denied_read_retains_session` ([[BPR-1200]]). The independent-window
recording (`independent_window_recording`, `src/app/src/github_public_path_fixture.cpp`)
held only the inaccessible repository's `get_repository` exchange and
refused only that one. The pull request read was not recorded, so the strict
replay refused it as an unknown request. A refused replay is a malformed
response, not a 403, and no card shows for it.

The device-sign-in read still asks for the repository first, so the 403 the
course expects is what a real inaccessible repository returns on either
endpoint.

Breaking commit: `8a4ac5d0a` (BPR-2468) is the only commit that changed the
read order, and it makes the pull request read go first only on the GitHub
CLI transport. The failing call is the CLI course's. Recording and refusing
the pull request read alone makes the course pass. No bisect build was run:
that would need the shared checkout moved back or a second build tree.

## Change

The independent recording also holds the inaccessible repository's
`get_pull_request` exchange, copied from `review-repository#17`. The replay
gives both exchanges the same 403 `Resource not accessible` once the strict
replay has accepted the request.

## Acceptance

- BPR-2490:denial-carded. The connected-CLI github.com course's refused
  read is a permission denial on this account, said in Home's card with Use
  another account.
- BPR-2490:neighbours. The other courses that use the independent recording
  or the setup binary still pass.
- BPR-2490:gates. clang-format 22, tidy on the changed unit, documentation
  gate.
