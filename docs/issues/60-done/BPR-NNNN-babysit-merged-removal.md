---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "Remove a merged pull request from Babysitting"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-17: \"I should be able to remove something from babysitting once it's merged. Right now it seems that it's just stuck there\"","related_cards":["BPR-2553","BPR-2557","BPR-2662"],"related_rfcs":["RFC-BPR-0138"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "37d0f74c5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_babysitting$' (3 runs)", "detail": "Passes three times (test_remove_an_ended_pull_request): merged, closed, unreadable and stopped pull requests are removable; Remove drops the merged and closed ones with their logs and finished preparation runs; a babysat or unknown one is unchanged; a removed one is babysat again with a new log."}}, {"criterion": "AC2", "outcome": "pass", "revision": "37d0f74c5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_babysitting_host$' (3 runs)", "detail": "Passes three times (test_remove_a_merged_pull_request_and_it_stays_removed): after the merged read the remove gesture drops #1, the store is written without it and with #2, and a host started from that store neither holds #1 nor names it in a read."}}, {"criterion": "AC3", "outcome": "pass", "revision": "37d0f74c5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_babysitting_status_widgets$' (3 runs)", "detail": "Passes three times (test_ended_line_offers_remove): homeBabysatLineRemove, worded Remove from Babysitting, ends the menu after the hidden Stop; disabled with no dispatch; a babysat line shows Stop and hides Remove; Merged and Closed lines offer it and name their pull requests, stopping nothing."}}, {"criterion": "AC4", "outcome": "pass", "revision": "37d0f74c5", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_babysitting_startup|application_babysitting_public_path)$' (startup 4 runs, public path 3 runs, offscreen)", "detail": "application_babysitting_startup: the fixture's babysat read serves #21 MERGED after its baseline; Check now ends its babysitting; its line reads Merged; #17's menu shows Stop and no Remove; #21's menu shows Remove from Babysitting and no Stop; Remove takes the line, the record and its log off Home, the host and the window, the status bar says 'Removed octo-org/review-repository#21 from Babysitting with its log. Nothing changed on GitHub.'; after Quit and a restart from the stored profile #21 is neither held nor listed while #17 is babysat, and the restart timeline still holds. application_babysitting_public_path lists the visible line menu unchanged for a babysat line."}}, {"criterion": "AC5", "outcome": "pass", "revision": "37d0f74c5", "evidence": {"kind": "command", "command": "cmake --build --preset dev --target coding-format-check; tidy.py --warnings-as-errors on the four changed sources; ctest --preset dev -R '^(test_waits_contract|qt_keyboard_shortcuts_scale_100|application_thread_words_public_path|application_composition_contract|application_composition_source_contract|application_review_round_trip_composition_contract|application_babysat_(preparation|update|update_reasons)_public_path|application_check_failure_public_path)$'; verify_documentation.py", "detail": "clang-format 22.1.8 passed on 2816 files; clang-tidy clean; all listed rows pass. The fixture-only src/app change is outside the pinned scopes: the printed full-application, production-manifest and mutation digests equal the pins, so nothing was resealed. The documentation gate reported only this card's unallocated BPR-NNNN id before allocation."}}]
---

# BPR-NNNN: Remove a merged pull request from Babysitting

## What the owner asked

2026-12-17:

> I should be able to remove something from babysitting once it's merged.
> Right now it seems that it's just stuck there

## Why it was stuck

Babysitting a pull request that merges or closes ends by itself: the next
babysat read reads GitHub's `MERGED` or `CLOSED` state, `decide_babysat`
ends it, and the merge is said once (RFC-BPR-0138 AC07). What stays is the
section's ended line, "Merged · Log kept until …", which RFC-BPR-0138 keeps
for 14 days so its log stays readable.

That line could not be removed. Its menu (`homeBabysatLineMenu`) offered
"only its log and its page": Stop Babysitting is disabled on an ended line
because the pull request is no longer babysat (`core::babysat` is false, and
`workbench_window::stop_babysitting` returns early), and no other action
took an ended record off the profile. The Home row menu and the Pull Request
menu offer no way either: a merged pull request leaves Home's open list, and
neither menu acts on a pull request that is no longer babysat. So the
line stayed until `prune_babysitting` dropped it 14 days after the merge.

## Change

- **Core.** `remove_babysitting(state, ref)` takes a pull request whose
  babysitting has ended (merged, closed, no longer readable, or stopped) off
  the profile now, with its log and its finished preparation runs.
  `babysitting_removable` says whether it applies. A pull request still
  babysat is unchanged: Stop Babysitting ends it first. Removal is
  deterministic and reads no clock.
- **Host.** `babysitting_host::remove` and the window gesture
  `babysitting_gesture::remove` apply it and write the store. The store is
  written whole, so the removal persists, and a relaunch reads none of it.
- **Qt.** An ended line's menu offers **Remove from Babysitting**
  (`homeBabysatLineRemove`) in Stop Babysitting's place, which is hidden there.
  A babysat line keeps Stop Babysitting and has no Remove. The window
  dispatches the gesture and says "Removed owner/repo#N from Babysitting
  with its log. Nothing changed on GitHub." It adds no shortcut.
- **RFC-BPR-0138** records the amendment in its Home section, its line-menu
  paragraph and AC07.

## Decisions

- **The automatic end stays.** A merged or closed pull request already
  stops being babysat by itself on the next read, as RFC-BPR-0138 says; no
  new automatic removal is added. Its line and log stay for 14 days unless
  removed sooner. Ending without a trace would drop the log AC07 keeps.
- **Remove takes the log with it.** The log is reachable only from the line
  once the pull request leaves Home, so keeping a hidden record would keep a
  log no one can read. The action's status tip and the window's message both
  say the log goes. AC07's 14 days are now the most it is kept, not the
  least.
- **Remove is offered on ended lines only.** On a babysat line Stop
  Babysitting is the action, and stopping by me already removes the line
  (an ended-by-me record has no line). One menu slot, one verb per state.

## Acceptance

- **AC1** Core: a merged, closed, unreadable or stopped pull request is
  removable and Remove drops it with its log and preparation runs; a babysat
  or unknown one is unchanged; a removed one may be babysat again with a new
  log (`core_babysitting`, `test_remove_an_ended_pull_request`).
- **AC2** Host: after a merged read, the remove gesture drops the pull
  request, the store is written without it, and a host started from that
  store neither holds nor reads it (`application_babysitting_host`,
  `test_remove_a_merged_pull_request_and_it_stays_removed`).
- **AC3** Qt: an ended (Merged, Closed) line's menu offers Remove from
  Babysitting last, in Stop's place, disabled with no dispatch, naming the
  line's pull request; a babysat line offers Stop and no Remove
  (`qt_babysitting_status_widgets`, `test_ended_line_offers_remove`).
- **AC4** Public path: in the composed application the fixture's babysat
  read serves #21 merged, its line says Merged, its menu's Remove from
  Babysitting takes the line and its log off Home and the profile, and after
  Quit and a restart from the stored profile #21 is still gone while #17 is
  babysat (`application_babysitting_startup`).
- **AC5** Format, the composition contracts, the waits contract, the
  shortcut catalogue, the thread-words contract and the documentation gate
  pass.
