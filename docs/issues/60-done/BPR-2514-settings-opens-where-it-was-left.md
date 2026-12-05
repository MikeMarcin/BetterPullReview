---
schema: "implement-rfc.card.v1"
id: "BPR-2514"
title: "Settings opens on the page it last showed, or on its first page, instead of always on Appearance"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","revision":"a6884433d","origin":"owner, 2026-12-05: \"It's weird that settings doesn't open to the first menu or last selected menu. It seems to just be hard coded to open to appearance?\"","related":["BPR-0646","BPR-1179","BPR-1289","BPR-2198"],"reservation":"docs/issues/_reservations/BPR-2514--BPR-2514--b326951e5c3b.json"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"a6884433d","evidence":{"kind":"command","command":"c++ -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror -Isrc/core/include src/core/src/settings_navigation.cpp tests/core/settings_navigation_tests.cpp && ./a.out","detail":"SETTINGS_NAVIGATION_OK. The same source is registered as ctest core_settings_navigation. core settings_page_to_open, no Qt: never shown opens the first listed page; otherwise the remembered page; a remembered page withdrawn or past the sidebar gives way to the first listed; a named page opens on itself whatever was remembered, and a withdrawn named page on the first listed, not the remembered; nothing listed opens nothing."}},{"criterion":"AC2","outcome":"pending","revision":"a6884433d","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_settings_window'","detail":"Not run: the implementer's disk had 0.5-3 GB free and a dev build needs tens of GB, so the coordinator runs it at integration. Written and compile-checked (-fsyntax-only against the dev compile database) and clang-tidy clean: settings_window_tests > test_settings_reopens_where_it_was_left: Settings… first opens General, then reopens on a page chosen in the sidebar (Comments) and on the Appearance page reached through search; open_settings(repositories) opens Repositories and Settings… then reopens there; a remembered page withdrawn reopens on the first page still listed. test_every_page_exists_with_a_notice and test_the_workbench_mounts_settings_with_the_preferences_shortcut now expect General."}},{"criterion":"AC3","outcome":"pending","revision":"a6884433d","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_profiles_settings_panel|qt_feedback_label_settings|qt_settings_effect_boundary|application_review_round_trip_composition_contract)$'","detail":"Not run for the same reason. Ways in that name a page keep calling present(page) unchanged; the profile shell presenter takes std::optional<settings_page>. The composition contract's source checks ran without the binary: BPR_PRINT_PINNED_DIGESTS gave production_app_manifest 9e657e1c…, resealed, and the provider-inventory mode (BPR_PROVIDER_INVENTORY_SOURCE_FILE with BPR_APP_SOURCE_ROOT) printed ASYNC_MUTATION_HOST_INVENTORY_OK; full_application and mutation-branch digests unchanged."}},{"criterion":"AC4","outcome":"pass","revision":"a6884433d","evidence":{"kind":"command","command":"python3 _coding-standard/scripts/format.py --root . <changed files> && python3 _coding-standard/scripts/tidy.py --root . --compile-commands <dev database remapped to the worktree> --warnings-as-errors --paths <changed units>","detail":"clang-format 22.1.8 and clang-tidy (LLVM 22) pass on the 13 changed C++ files and 9 translation units. python3 scripts/verify_documentation.py --root . reports only the placeholder id and the base checkout's NEXT_ID high-water error, which is present without this card."}}]
---

# BPR-2514: Settings opens on the page it last showed, or on its first page

The owner, 2026-12-05: "It's weird that settings doesn't open to the first
menu or last selected menu. It seems to just be hard coded to open to
appearance?"

## Cause

It was hard coded twice. The workbench's Settings… action (View menu,
Command-comma, the macOS application menu's Settings…) called
`open_settings(settings_page::appearance)`
(`src/adapters/qt/src/workbench_window_queue_controls_and_menus.cpp`), and
the Settings window's constructor selected the Appearance row
(`src/adapters/qt/src/settings_window.cpp`). Appearance was the first page
the window ever hosted, and nothing revisited the choice once General and
the other pages came before it.

## Change

- Core: `core::settings_page_to_open` (`bpr/core/settings_navigation.hpp`)
  decides the sidebar row. A way in that names a page opens on it, or on
  the first listed when it is withdrawn ([[BPR-1179]]). A way in that names
  none opens on the page last shown, or on the first listed when none has
  been shown or that page is withdrawn.
- Qt: `settings_window` remembers the page it last showed, by any way in
  (the sidebar, a search result, an Open settings button), and gains
  `present_last_shown()`. A new window starts on its first page (General).
- The Settings… action names no page: `workbench_window::open_settings`
  and the settings presenter take `std::optional<settings_page>`, and the
  profile runtime's shared Settings shell presents the last shown page when
  given none. Every way in that names a page is unchanged.

## Persistence

For the life of the Settings window, not across restarts. In the composed
application that is the profile's one shared Settings shell
(`github_profile_runtime::Settings`), so the page is remembered across that
profile's windows for the session. No UI preference is kept in a store a
new value can join without a schema step: the window and profile
preferences live in the SQLite workbench settings store, whose schema takes a
versioned migration for every new column. A remembered page did not seem worth a
schema migration; it can join that store later if the owner wants it kept.

## Acceptance

- AC1. The core rule: last shown when listed, else the first listed; a
  named page wins.
- AC2. Settings… opens on General the first time and where it was left
  after; a withdrawn remembered page gives way to the first listed.
- AC3. Ways in that name a page still open on it.
- AC4. Format, tidy and the documentation gate pass.

## Verification

macOS arm64, implementation revision `a6884433d`. The core test was compiled
and run on its own (`SETTINGS_NAVIGATION_OK`). The implementer's disk could
not hold a dev build, so the Qt and composition ctest runs (AC2, AC3) are
pending until integration. Their sources were compile-checked against the dev
compile database and pass clang-tidy, and the composition contract's
source-only checks pass with the resealed manifest digest.
