---
schema: "implement-rfc.card.v1"
id: "BPR-2502"
title: "An account the server cannot be reached for looks like a new install: a failed connection collapses Home to the first-run setup"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2502--BPR-2502--2061161a6046.json","kind":"defect","found_by":"owner: a gh CLI account on a GitHub Enterprise server, launched while the server was down for maintenance or the Mac was off the VPN, opened as if nothing were configured","related_cards":["BPR-1514","BPR-0644","BPR-0776","BPR-1373"],"related_rfcs":["RFC-BPR-0032","RFC-BPR-0071","RFC-BPR-0015"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
acceptance: []
---

# BPR-2502: An account the server cannot be reached for looks like a new install

## Observed

The owner has a gh CLI account on a GitHub Enterprise server, with
repositories saved for it. When the app launches while gh cannot reach the
server (it is down for maintenance, or the Mac is off the VPN), the window
looks like a brand-new install: Home shows the first-run account setup,
"Where is your GitHub account?", with no queue, no saved repositories and
nothing that says the configured account exists but cannot be reached.

## Cause

Nothing persisted was lost. The window decided its account from the session
status alone, and a failed session looked the same as no account.

- **Home's account was "signed in or nothing".** `update_home_landing`
  (`src/adapters/qt/src/workbench_window_home_landing.cpp`) took
  `session_signed_in()`, which is false for `session_failed`. The landing
  became `sign_in`, Home began the automatic first-run setup
  (`begin_account_setup{ .Automatic = true }`), and `HomeAccount` went false,
  which hides the queue, the saved repositories and the queue's controls.
  The session still named the remembered profile
  (`github_session_panel::active_profile()`; the core keeps the identity
  through `session_failed`), but nothing read it.
- **The first-run setup was already waiting.** Before the remembered account's
  check starts, the window has no profile, so Home begins the automatic setup
  then; the Connecting card only hid it. When the check failed, the hidden
  setup stood again in Home's place.
- **The Account button did the same:** signed out by that test, it began the
  setup instead of opening Accounts & hosts.
- **gh's network failure was mistyped.** `gh api --include` that cannot reach
  its host exits nonzero with nothing on standard output (it says why on
  standard error, which is not captured). `gh_cli_transport` parsed the empty
  output and called it `malformed_response`, so even a presentation that
  wanted to say "the server didn't answer" would have been told the server
  answered badly.
- The existing course `application_remembered_connection_public_path` asserted
  the defect: "failed validation restores connection recovery controls"
  expected `landing_state::sign_in` after a network refusal.

## Change

- **Core decides.** `core::decide_home_account` (`bpr/core/account_setup.hpp`)
  takes the session status, whether an account profile is chosen, whether the
  window is a public preview, and the failure's reason. A `session_failed` or
  `session_cancelled` on a chosen account is `home_account_presence::unreachable`:
  it never begins the setup, keeps the account surface (Home's lists, saved
  repositories, queue), and carries an `account_unreachable_cause`:
  `network` (`network_unavailable`, `timed_out`), `authentication`
  (`authentication_failed`, `permission_denied`, `vault_unavailable`,
  `completion_identity_mismatch`), `github_cli` (`cli_unavailable`), `server`
  (an answer this build cannot use), `interrupted` (cancelled) or `unknown`
  (before the reason arrives). Only the network rechecks automatically, every
  `account_reachability_recheck_seconds` (60). No account chosen, or a public
  preview, is still the first run.
- **Host performs.** `gh_cli_unanswered` (`gh_cli_response.hpp`): a failed gh
  run with nothing on standard output is `github_provider_failure::network`,
  for reads and the capability probe. An empty answer from a successful run is
  still malformed. Nothing persisted is written on a failure: the remembered
  connection is only written on an accepted session and only disabled by Sign
  out, and the kept server and saved repositories are untouched.
- **Qt presents.** `landing_state::account_unreachable` is the same quiet card
  the Connecting card was, so a failed check changes its words in place rather
  than replacing the page. It names the server and the account and why
  ("Can't reach ghe.example.com. Your GitHub CLI account on ghe.example.com is
  still set up here, but the server didn't answer. Check your network or VPN;
  Home tries again every minute."), with Try again (filled; reactivates the
  same profile with its consent) and Accounts & hosts. No first-launch
  illustration, no first-run ways in. An automatic first-run setup Home began
  before the check finished is ended (`account_setup_superseded`); one the
  reviewer opened stays. The Account button opens Accounts & hosts. Home's
  session line says "Not connected to HOST. The account is kept." Home's
  recheck timer (`account_recheck_timer`) runs only while the cause is the
  network, waits another round while the window is hidden or the reviewer is
  in the setup, and stops once the account is back.
- `github_session_panel::diagnostic_reason()` exposes the presented reason to
  the window's facts.
- frontend-design:frontend-design was loaded before the card's layout and
  wording. The card keeps the Connecting card's shape and the window's own
  palette; its one emphasis is the server's name in the heading.

## Acceptance

- AC1. A failed connection of a chosen account is decided as unreachable, not
  unconfigured: no first-run setup, the account surface kept, the cause typed.
  `core_account_setup` (`test_unreachable_account_is_not_first_run`).
- AC2. gh that cannot reach its host is classified as the network for reads
  and the capability probe; an empty answer from a successful run stays
  malformed. `gh_cli_transport`.
- AC3. A remembered gh account on a GitHub Enterprise server launched while
  the server refuses on the network shows, in the composed window offscreen,
  the unreachable card ("Can't reach ghe.example.invalid", Try again, Accounts
  & hosts), no account setup, Home's lists, and the remembered profile.
  `application_remembered_connection_public_path` (`unreachable_enterprise_cli`).
- AC4. Nothing saved changes on a failed connection: the remembered connection
  store is equal before and after two failed checks, and the kept enterprise
  server is still kept after recovery. Same course.
- AC5. Recovery: Try again while still down fails the same way; once the
  server answers, Home's own recheck reconnects the same profile, Home is
  signed in and the recheck stops. Same course; the github.com course's retry
  after a delayed network refusal now expects the unreachable card.
- AC6. The card fits at 100%, 125% and 200%, wide and narrow, with its words
  wrapped and only its two buttons. `qt_home_card_fit_scale_*`.

## Delivered

The Change section above, as built. Files: `src/core/include/bpr/core/account_setup.hpp`,
`src/core/src/account_setup.cpp`, `src/adapters/github/src/gh_cli_response.hpp`,
`src/adapters/github/src/gh_cli_transport.cpp`, the Qt session panel,
landing and window (`github_session_panel`, `workbench_landing`,
`workbench_window.hpp`, `workbench_window_home_landing.cpp`,
`workbench_window_central_surface.cpp`, `workbench_window_construction.cpp`),
`docs/architecture/github-host-implementation.md` (remembered startup), and
the four test files named in Acceptance.

## Verification

Dev preset, macOS, offscreen, on the branch's candidate:

```sh
ctest --preset dev --output-on-failure -R "^(core_account_setup|gh_cli_transport|qt_home_card_fit_scale_.*|application_remembered_connection_public_path|qt_composed_github_scale_100|application_device_binding_restart|application_device_binding_launch_renewal|application_device_binding_relaunch|application_account_setup_public_path|application_setup_destination_public_path|application_offline_inventory|application_remembered_connection_restart|application_close_review)$"
ctest --preset dev -R "^architecture_boundaries$"
```

All 16 and `architecture_boundaries` passed. `_coding-standard/scripts/format.py`
and `_coding-standard/scripts/tidy.py --paths` (clang-format and clang-tidy 22)
passed on every changed C++ file. `python3 scripts/verify_documentation.py --root .`
reported only this card's placeholder ID and the branch's `NEXT_ID` high-water
note, both settled when the card is numbered on main.

## Out of scope

- Showing cached Home rows for an account whose session never connected in
  this run. The queue lists rows under the accepted session's host and login;
  an unreachable account keeps the queue surface and its saved repositories
  line, but rows recorded under a session this run never accepted are not
  adopted without one. A follow-up could adopt the remembered connection's
  host and login as the queue's session before it is accepted.
- A native device grant whose refresh fails on the network keeps its existing
  [[BPR-0644]] card wording on Accounts & hosts; Home now shows it unreachable
  too, and its Try again opens the sign-in where a device profile needs one.
