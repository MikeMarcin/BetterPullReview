---
schema: "implement-rfc.card.v1"
id: "BPR-1739"
title: "Say on the server card and in Support details what GitHub taught about comments outside the diff"
status: "Done"
rfcs: ["RFC-BPR-0022"]
depends_on: ["BPR-1736"]
priority: "P3"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1739--BPR-1739--23e3961ce427.json","kind":"feature","origin":"BPR-1736 AC6: the editor's words shipped; the server card's line and the published thread's Support details line did not","related_cards":["BPR-1736","BPR-1735","BPR-1737"],"frontend_design":"frontend-design:frontend-design loaded before the words and layout; the card's words, no new visual language","triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"Its dependency BPR-1736 is Done."},"revision":"f17acd1e4","acceptance":["BPR-1739:AC1","BPR-1739:AC2","BPR-1739:AC3"]}
---

# BPR-1739: Say on the server card and in Support details what GitHub taught about comments outside the diff

[[BPR-1736]] learns, from GitHub's own answer to a reviewer's comment, whether
a server takes a line comment outside its diff, and keeps the fact per
profile, repository, server version and operation in the recovery journal
(`off_hunk_fact`, with the repository, pull request, path and line that
taught it). The editor says before Publish what was learned. Two surfaces
BPR-1736's design named are not built:

- **Server card, Support details** (Settings, Accounts and hosts): one line
  per profile and host, from the newest current entry, in the card's words:
  "Comments outside the diff: accepted (learned 22 Oct from owner/repo,
  GitHub Enterprise Server 3.23.1)", "not accepted (learned …)" or "not
  known yet". It never says "supported by this version".
- **A published native thread at a line outside the diff:** its Support
  details say "GitHub accepted a comment outside the diff on this server."

## Notes

- The store has `load_scope` (one repository) only. The server card needs the
  newest current entry of a profile and host across repositories: one more
  bounded read on `application::off_hunk_fact_port`, decided current by
  `core::current_off_hunk_fact`.
- The settings composition opens the profile's recovery journal on its own
  connection (`adapters::sqlite::make_off_hunk_fact_store`); a widget reads
  nothing itself.
- No host has accepted such a comment (BPR-Test #125), so "accepted" and the
  thread line rest on fixtures.

## Acceptance

- AC1: The server card's Support details name what was learned, where and
  when, or "not known yet", in the words above, from the core's current fact.
- AC2: A published native thread at a line the core placed outside the diff
  says in its Support details that GitHub accepted it on this server.
- AC3: Neither line is derived from the host's name, product or version.

## Triage, 2026-10-26

[[BPR-1736]] is Done, so the card moves to Ready.
Load frontend-design before writing the words and layout, as the metadata
says.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: no server-card or Support details line about off-hunk comments in src.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Validity check, 2026-11-28

Still missing on main at `910ed8636`: no source said "Comments outside the
diff" or "GitHub accepted a comment outside the diff", the server card's
Details held only capabilities, rate limits and the last problem, and the
thread support note covered file comments only. The store had `load_scope`
alone. Built here.

## Built, 2026-11-28

frontend-design:frontend-design was loaded before the words and layout. The
words are the card's; no new visual language: the server card's line is a
plain label spanning the Details grid beside the capabilities it qualifies,
and the thread's line reuses the existing quiet `threadSupportNote`.

- **Core.** `core::accepted_outside_diff(github_diff_placement)`: a published
  native line thread is GitHub's acceptance when `place_on_github_diff`
  places its line outside every hunk. It reads no host name, product, version
  or learned fact.
- **Port and store.** `off_hunk_fact_port::load_server(profile, host)`: the
  profile's entries on one host in every repository, account and operation,
  newest observation first, at most `maximum_server_entries` (32), in a fixed
  order. `application::presented_server_off_hunk_fact` keeps the newest entry
  `core::current_off_hunk_fact` finds current, ordered by
  `core::newer_off_hunk_fact` (a tie the refusal).
  `adapters::sqlite::make_profile_off_hunk_fact_store(root)` opens the
  journal on its own connection with no pull request scope, and creates
  nothing when no journal exists.
- **Composition.** `present_off_hunk_server_facts` reads each configured
  profile's fact at construction, after each single comment's terminal,
  after a read and after a demotion. `present_accepted_outside_diff` places
  the accepted read's native line threads (not outdated, with GitHub's diff
  of the path read; the shown file's is asked for) and hands the window their
  identities. Neither line takes the server it names from the host: the
  product and version come from the key the fact was kept under (AC3).
- **Qt.** `server_card_presentation::OffHunkFacts`, said for the profile the
  card speaks for by `qt::off_hunk_fact_text`: "Comments outside the diff:
  accepted (learned 22 Oct from owner/repo, GitHub Enterprise Server
  3.23.1)", "not accepted (learned …)" or "not known yet"; GitHub.com is
  "GitHub.com". `thread_card::AcceptedOutsideDiff` makes the open card's
  support note "GitHub accepted a comment outside the diff on this server."
  Widgets read nothing.
- **Spec.** `docs/ux/workbench-specification.md`, "Source-line comments
  outside a hunk", says both lines.

## Acceptance evidence

| Criterion | Check | Result |
|---|---|---|
| AC1 | `application_review_submission_composition_public_path` (composed app, offscreen): after GitHub.com's refusal the current server card's Details say "Comments outside the diff: not accepted (learned <today> from octo-org/review-repository, GitHub.com)"; with nothing learned and the fixture server answering `accept`, one native Publish at head line 91 records `0,1,1` and the card says "accepted (learned <today> from octo-org/review-repository, GitHub.com)". `qt_composed_github_scale_100`: "not known yet", the GHES "accepted … GitHub Enterprise Server 3.23.1" words, per profile, and back to "not known yet". `sqlite_review_mutation_recovery_storage`: the server read across repositories, newest first, expired and future entries not current, another host and profile excluded, no journal created by a read. | Pass |
| AC2 | Same composed course: of the read's native threads only `PRRT_fixture_1` (head line 42, four lines before the hunk at 46) is marked; its open card's support note is "GitHub accepted a comment outside the diff on this server."; `PRRT_fixture_3` (line 60, in a hunk) has no note. `qt_github_conversation_panel`: the note appears and goes with the presented set. `core_off_hunk_fact`: `accepted_outside_diff` for each placement. | Pass |
| AC3 | `qt_composed_github_scale_100`: a GitHub.com-keyed fact on the `ghe.example.invalid` card says "GitHub.com" and never the host or "supported"; the composition fills product and version from the fact's key; the thread line rests on the core's placement alone. | Pass |

"Accepted" and the thread line rest on fixtures, as the card says: no host has
accepted such a comment (BPR-Test #125). The CLI composed course's reads do
not return a comment it has just published, so the thread line is shown on a
committed fixture thread the core places outside the diff, not on the
course's own new comment.

### Gates

- Focused, offscreen, dev preset `-O0 -g0`, full dev build first: 22 of 22
  pass (core_off_hunk_fact, core_filtered_comment,
  sqlite_review_mutation_recovery_storage,
  sqlite_review_submission_recovery_storage, qt_github_conversation_panel,
  qt_composed_github_scale_100, qt_composed_inline_drawer_scale_100,
  qt_workbench_line_draft,
  application_review_submission_composition_public_path,
  application_commit_filter_public_path, application_line_draft_contract,
  application_review_round_trip_composition_contract (after the reseal),
  application_review_mutation_application_host,
  application_composition_contract,
  application_workbench_composition_contract,
  github_review_comment_permalink, live_review_mutation_provider,
  command_correctness_registry_contract, architecture_boundaries,
  architecture_boundary_contract, core_dependency_boundary,
  core_boundary_contract).
- Reseal: the production application source manifest digest in
  `application_review_round_trip_composition_contract.cmake`, with a note.
- `coding-format-check` (clang-format 22.1.8): pass, 2,504 files. clang-tidy
  (LLVM 22, warnings as errors) on the 18 changed units: one finding
  (bugprone-optional-value-conversion in the store's `load_locked`), fixed;
  that unit then clean, and the affected storage and composed tests rerun
  green.
- `python3 scripts/verify_documentation.py --root .`: DOCUMENTATION_OK.
- Not run: the full ctest matrix and a live BPR-Test course (no host accepts
  such a comment, so a live run cannot show either line).
