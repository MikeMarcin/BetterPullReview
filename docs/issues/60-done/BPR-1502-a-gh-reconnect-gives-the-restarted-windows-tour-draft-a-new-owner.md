---
schema: "implement-rfc.card.v1"
id: "BPR-1502"
title: "A gh reconnect gives the restarted window's tour draft a new owner"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-1502--BPR-1502--a864d86e31d2.json","origin":"observed while diagnosing BPR-1501 for the 0.2.0 release, 2026-10-14","related_cards":["BPR-1501","BPR-1494","BPR-1409"],"related_rfcs":["RFC-BPR-0071"],"triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"BPR-1494 fixed the native sign-in half of this family; the gh path is still open."}}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"bd56d4102","evidence":{"kind":"observation","detail":"Cause: register_discovered_cli_account reused only an unpinned profile minted in the same run (cli_account()==0 and above LastProfileId), so gh discovery after a restart minted a fresh profile ID for an account a remembered CLI row already names. host_authority_fingerprint covers profile ID, revision and host; the revision stayed 1 and the profile ID changed. At 6b312c320 the CLI course reconnected through Home's Use GitHub CLI (discovery connect-single), which activated that fresh profile. Not intended: RFC-BPR-0071 says to preserve connection identities across restart when discovery order changes."}},{"criterion":"AC2","outcome":"pass","revision":"bd56d4102","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_remembered_connection_policy|application_remembered_connection_public_path|application_review_tour_cli_ordinary_(native|stop|reconnect)|sqlite_remembered_connection_storage|application_remembered_connection_restart|application_remembered_connection_host|application_profile_two_account_isolation_public_path|application_recent_account_isolation|application_account_setup_public_path|application_review_round_trip_composition_contract|test_waits_contract|test_network_isolation_manifest|architecture_boundaries|architecture_boundary_contract|core_dependency_boundary)$'","detail":"Core adopt_cli_connection names the remembered CLI row for the same server and login, and discovery returns the profile startup registered for it, with its pinned numeric account, so a login now naming another account is still refused at /user. 17/17 pass on macOS arm64 dev. application_review_tour_cli_ordinary_reconnect prints 'tour-reconnect: stops=2 revision=7 written-revision=7 same-owner=1'. With the fix disabled, application_remembered_connection_public_path fails: 'the gh account found again is the one this window uses, not a fresh identity to switch to'."}}]
---

# A gh reconnect gives the restarted window's tour draft a new owner

While diagnosing [[BPR-1501]], the CLI tour course showed that a restarted
application which connects through `gh` again gets a different host
authority fingerprint, because the fingerprint includes the profile revision
(`f5e4319e…` before the restart, `4f5f532b…` after). The restored window's
tour owner therefore differs, and it loads an empty draft (revision 1, no
stops), so a tour draft written before the restart does not show in the
restarted window. A saved publication still resumes from its captured plan.

It is the same family as [[BPR-1494]], where a native sign-in minted a new
connection identity.

## Acceptance

- AC1: The cause of the profile revision change on a `gh` reconnect is named,
  and whether it is intended under RFC-BPR-0071 is decided.
- AC2: If it is not intended, a tour draft written before a restart shows in
  the restarted window after a `gh` reconnect to the same account, without
  weakening account isolation; a public-path test shows it.

## Triage, 2026-10-26

Still valid. [[BPR-1494]] fixed the native half of
this family. A returning native sign-in now re-binds to its earlier
identity. Its recorded limit says that "CLI accounts still receive a fresh
identity on rediscovery, which is the BPR-1502 family". AC1 should start
from `adopt_native_connection` and ask whether the CLI path should re-bind
the same way under RFC-BPR-0071. The card's `platforms` says `mac`, but the
cause is portable.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No fix since its 2026-10-26 triage. Needs refreshing: `platforms` says mac, but the triage found the cause portable.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Evidence

**Cause (AC1).** `register_discovered_cli_account`
(`src/app/src/github_application/window_sign_in.cpp`) reused a CLI profile
only if it was minted earlier in the same run: unpinned (`cli_account()` 0)
and above the store's `LastProfileId`. Startup registers a remembered CLI row
with its own profile ID, revision and pinned account, so any gh discovery after
a restart minted a second profile for the same account, with a new profile ID.
`host_authority_fingerprint` (`src/application/src/github_window_read_host.cpp`)
covers the profile ID, revision and host. The revision stayed 1 and the
profile ID changed. The card's "profile revision" wording names the wrong
field. In October (`6b312c320`), the CLI course's restarted window reconnected
through Home's Use GitHub CLI. That is discovery's connect-single path, which
activated the freshly minted profile and gave the tour a new owner. This was
not intended. RFC-BPR-0071 says to "preserve connection identities across
restart without aliasing a different host, account or transport when
configuration or discovery order changes".

Since then, two other changes hid the symptom on the paths the window
offers. The account-setup merge (RFC-BPR-0032 r1) picks the first profile pinned to the
login, which is the remembered one. [[BPR-2192]] restores the account without
discovery. Discovery still minted the fresh profile, though. Accounts & hosts
listed the account in use under that fresh profile, as "Use for this profile"
rather than "Used here", and any caller of connect-single would activate it.

**Fix (AC2).** Core `adopt_cli_connection(state, hostname, login)` returns the
server's remembered CLI row (enabled or signed out) for that login. Discovery
returns the profile startup registered for it, which matches on profile, host,
revision, login and pinned account, and mints nothing. Account isolation is
unchanged. The reused profile keeps its pinned numeric account, so the
provider still refuses (`AccountMismatch`) a login that now signs in as
another account. Forget, a native sign-in, or another gh account selected on
the server removes the row, and the next discovery mints a fresh identity as
before.

**Regression tests.**

- `core_remembered_connection_policy` gains
  `returning_cli_account_keeps_its_identity`. It covers the same login and
  server, Sign out, another login, another server, an empty login, Forget, a
  native replacement and another gh account.
- `application_remembered_connection_public_path` gains
  `returning_cli_account_keeps_its_identity`. It connects through the account
  setup, restarts, signs out, reconnects through the account setup, checks
  that Accounts & hosts lists the account as "Used here", signs out again and
  uses the card's "Use for this profile". The remembered profile, revision,
  host and account are unchanged, and no question opens. With the fix
  disabled it fails at "the gh account found again is the one this window
  uses, not a fresh identity to switch to".
- `application_review_tour_cli_ordinary_reconnect` (new row, `--cli
  reconnect`) writes a two-stop tour draft through gh, quits, restarts, signs
  out, reconnects through the account setup, signs out, and reconnects
  through the card. The reopened tour shows
  `tour-reconnect: stops=2 revision=7 written-revision=7 same-owner=1`. This
  course also passes with the fix disabled, because today's window reaches the
  remembered profile through the account setup in both cases. It guards the
  AC2 path. The core and public-path tests above discriminate the fix.

**Rows run (macOS arm64, dev preset, bd56d4102).** All 17 pass:

- `core_remembered_connection_policy`
- `application_remembered_connection_public_path`
- `application_review_tour_cli_ordinary_native`
- `application_review_tour_cli_ordinary_stop`
- `application_review_tour_cli_ordinary_reconnect`
- `sqlite_remembered_connection_storage`
- `application_remembered_connection_restart`
- `application_remembered_connection_host`
- `application_profile_two_account_isolation_public_path`
- `application_recent_account_isolation`
- `application_account_setup_public_path`
- `application_review_round_trip_composition_contract`
- `test_waits_contract`
- `test_network_isolation_manifest`
- `architecture_boundaries`
- `architecture_boundary_contract`
- `core_dependency_boundary`

`architecture_boundaries` needed a temporary link to the deployed
`cpp-architecture-rules` skill, which was removed afterwards.
`test_network_isolation_manifest` needed `gh_cli_git_smart_transport`'s
executable built in this partial tree. The documentation gate prints
DOCUMENTATION_OK, and clang-format 22 formatted the changed C++.

**Remaining (stations).** The new row is pinned
`"unmeasured (registered on macOS)"` in `WINDOWS_UNCONTAINED_TESTS` until the
Windows station measures it. The fix is portable, and no Windows or Linux
confirmation is required by the criteria.

**Limits.** A gh account that returns after another gh account was selected
on the same server (A, then B, then A) still gets a fresh identity. A CLI row
is replaced, not retired, unlike a native one ([[BPR-1494]]). This card's
restart path does not need it.

- Integration at bd56d4102, rebased over main c5ee33a5f (BPR-2105). The
  round-trip production manifest was resealed on the merged tree, with both
  notes kept. On macOS arm64 dev, 11 of 11 rows pass:
  `core_remembered_connection_policy`,
  `application_remembered_connection_public_path`,
  `application_remembered_connection_restart`,
  `application_account_setup_public_path`,
  `application_recent_account_isolation`, the three
  `application_review_tour_cli_ordinary_*` rows,
  `application_review_round_trip_composition_contract`,
  `test_waits_contract` and `test_network_isolation_manifest`.
