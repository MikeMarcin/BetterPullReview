---
schema: "implement-rfc.card.v1"
id: "BPR-2504"
title: "Threads can hide bot threads with no human comment, by the rule Discuss folds bots by, remembered as the other Threads filters are"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2504--BPR-2504--6e3b497d9415.json","kind":"ux","origin":"owner, 2026-12-04: \"In the threads view, I would like to be able to hide bot threads with no human comments as a filter option.\" Owner amendment the same day, through the coordinator: reuse exactly the rule Discuss folds bot comments by, so the two never drift","related":["BPR-2171","BPR-1844","BPR-2492","BPR-2494","BPR-1293","BPR-1321"],"frontend_design":"loaded frontend-design:frontend-design; the chip follows the Threads bar's own glyph chips (Hide resolved) and reuses Discuss's bot glyph","fixture":"bot-threads-v1"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"782527746","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_discuss_preferences$'","detail":"bots_alone: two Apps' thread hidden; one person's reply keeps it; people-only kept; empty login (deleted account) and ghost count as people; empty thread is no bot's; a repository mark as bot or Not a bot applies. Parity: for nine logins with and without marks, bots_alone({login}) equals author_is_bot(login)."}},{"criterion":"AC2","outcome":"pass","revision":"782527746","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_view_filter_memory|sqlite_view_filter_memory_store|application_view_filter_memory_host)$'","detail":"HideBots chosen in Threads is shown, remembered for Threads alone, opens the next pull request and survives a relaunch; off is remembered off; a fresh profile shows bot threads. Bit 5 (32, 35 with Only new and Hide resolved); 31 reads with it off; 64 and -1 unknown; the store round-trips it."}},{"criterion":"AC3","outcome":"pass","revision":"782527746","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_conversation_finder_scale_(100|125|200)|qt_view_filter_memory_window|qt_composed_github_scale_100)$'","detail":"Finder: threadFinderHideBots is a checkable StrongFocus chip beside Hide resolved, off at first, named \"Hide bot threads with no human comment (3)\" with the bot rule as its description; on, it hides the one-bot and two-bot threads and a bot's pull request comment and keeps bot+person, person, bot+deleted-account and an unmarked author; a Discuss mark hides that author's thread and the count reads 4; Space toggles it and is told; the empty page's Show all threads turns it off; a reveal of a hidden bot thread clears it. Window: a press is remembered as Threads' choice and the next pull request opens with it, on and then off; through one window's set_discuss_preferences, Discuss's cards view and Threads' finder classify nine logins alike before and after repository marks."}},{"criterion":"AC4","outcome":"pass","revision":"782527746","evidence":{"kind":"command","command":"python3 scripts/build_bot_threads_fixture.py .; python3 tests/scripts/github_contract_fixture_security_tests.py; python3 tests/scripts/recorded_pull_request_fixture_tests.py; app offscreen --github-fixture bot-threads-v1 --attended-launch --attended-open-file src/adapters/qt/src/conversation_cards_view.cpp --attended-read-state","detail":"BOT_THREADS_FIXTURE_OK:26:3; security 18 tests OK; RECORDED_FIXTURE_OK; the dev app printed ATTENDED_READ_STATE:23, ATTENDED_HEAD:f05373e1184e7067994839ecbe6e2db7a933fa97 and ATTENDED_FILE_SHOWN."}},{"criterion":"AC5","outcome":"pass","revision":"782527746","evidence":{"kind":"command","command":"_coding-standard/scripts/format.py (changed files); tidy.py --warnings-as-errors (changed TUs); verify_documentation.py --root .","detail":"clang-format 22 applied; clang-tidy passed; the documentation gate fails only on the BPR-2504 placeholder."}},{"criterion":"AC6","outcome":"pass","revision":"782527746","evidence":{"kind":"freeform","detail":"Owner, 2026-12-04: \"no need for a freeze just land everything on main\". The look is waived; the change is accepted without one."}}]
---

# BPR-2504: Threads hides bot threads with no human comment

## Request

The owner, 2026-12-04: "In the threads view, I would like to be able to hide
bot threads with no human comments as a filter option."

Owner amendment the same day, through the coordinator: reuse exactly the rule
Discuss uses to fold bot comments, do not define a new one, so the two can
never drift; say so in the docs and test that both sites classify the same
authors alike.

## Design

- **Who is a bot.** Discuss's Fold bots rule ([[BPR-2171]]), unchanged and
  already in core: `core::author_is_bot(login, marks)`, a login ending in
  `[bot]` in any ASCII case (a GitHub App's account; the read gives GraphQL's
  typed `Bot` that suffix, [[BPR-1321]]) unless this repository's Mark as bot
  / Not a bot says otherwise. The window hands Discuss's cards view and
  Threads' finder the same repository marks (`apply_discuss_preferences`).
- **Which threads hide.** `core::bots_alone(authors, marks)`: the thread has a
  post and `author_is_bot` is true for every post's author. It adds nothing to
  the rule. A post GitHub gives no author for (a deleted account, shown as
  ghost) is not a bot's by it, so a bot's thread a deleted account answered
  stays; `ghost` itself is a User. My drafts and Local comments are never
  hidden.
- **The control.** A glyph chip with Discuss's bot glyph, right of Hide
  resolved on the Threads bar, off by default (bot threads shown, as every
  Threads filter starts off). Tooltip and accessible name "Hide bot threads
  with no human comment (N)", N the threads it hides, as Only new names the
  count it shows; the accessible description says what a bot is. Focus,
  Space, Show all threads and a reveal behave as for the other chips.
- **Persistence.** `view_filter_choice::HideBots`, Threads' alone, bit 5 of a
  view's stored value within version 1 ([[BPR-1844]]); an older build reads
  such a Threads value as unknown and repairs it.
- **Fixture.** `bot-threads-v1`: conversations-v1 plus five threads by two
  made-up Apps, three of them the bots' alone (one resolved), one a person
  answered, one a deleted account answered. Its authors are untyped
  `{id, login}` with `[bot]` logins: the fixture read path
  (`github_read_normalizer.cpp`'s `json_graphql_actor`) refuses a
  `__typename` there, so a typed `Bot` cannot be served by a fixture today.

## Acceptance

- AC1. Core: the thread rule over the shared author rule, with the deleted
  account and marks, and parity with `author_is_bot`.
- AC2. Persistence: Threads' Hide bot threads is remembered, stored and read
  back, default off.
- AC3. Qt: the chip appears and hides exactly the bots' threads; keyboard,
  accessibility, counts, empty page and reveal; Discuss and Threads classify
  the same authors alike through one window.
- AC4. The committed fixture is served by the real application.
- AC5. Format, tidy and the documentation gate.
- AC6. The owner's look (pending).

## The look

Freeze from the lane's clean HEAD once renumbered:

```sh
python3 scripts/freeze_attended_build.py freeze --name bpr-NNNN-hide-bot-threads-v001 --fixture bot-threads-v1 --open-file src/adapters/qt/src/conversation_cards_view.cpp --argument=--attended-read-state --ready ATTENDED_FILE_SHOWN --wait 300
```

The owner opens Threads (⌘4) and judges the chip right of Hide resolved: on,
`PRRT_bt_lint1`, `PRRT_bt_cov1` and `PRRT_bt_lint2` go; `PRRT_bt_mixed1` and
`PRRT_bt_ghost1` stay.

## Files carrying the placeholder BPR-2504

The coordinator renumbers on main: this card's name and body,
`scripts/build_bot_threads_fixture.py`,
`tests/fixtures/github/pull-requests/bot-threads-v1/README.md`, the two docs,
and the C++, Python and test sources the hand-back lists.

## Owner decision

Owner, 2026-12-04: "no need for a freeze just land everything on main". The attended look is waived and the card closes.
