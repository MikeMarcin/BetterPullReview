---
schema: "implement-rfc.card.v1"
id: "BPR-2498"
title: "An agent question whose delta was over the per-file limit offers Fetch the full head: the reviewer's own cancellable fetch of that head without the limit, held for the agent's next copies"
status: "Done"
rfcs: []
depends_on: ["BPR-2497"]
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2498--BPR-2498--66cc8316bcfe.json","kind":"feature","found_by":"owner, 2026-12-03, after BPR-2497: \"At least give me the option to fetch without limits manually to repair it.\"","related_cards":["BPR-1873","BPR-1879","BPR-1884","BPR-2497"],"related_rfcs":["RFC-BPR-0092","RFC-BPR-0130"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
acceptance: []
---

# BPR-2498: Fetch the full head when the agent's delta was over the limit

## Why

[[BPR-2497]] keeps the approved 32 MiB per-file wall on the delta an agent
question fetches for a linked clone that lacks the head, and falls back to
the pull request's files when the delta is over it. A clone far behind the
base sends everything merged since its last pull as one pack, so until the
reviewer pulls by hand the agent sees only the pull request's files. The
owner, 2026-12-03: "At least give me the option to fetch without limits
manually to repair it."

## Change

The core decides, the host performs, Qt presents.

1. **Core.** `core::full_head_fetch_offered`, `plan_full_head_notice` and
   `plan_stopped_notice`'s `FullHead` facts (`bpr/core/chat_notice.hpp`):
   only a delta over the limit (`workspace_delta_failure::too_large`) offers
   Fetch the full head; a connection, sign-in or other failure offers
   nothing, since lifting the limit repairs none of them. An answer from the
   pull request's files gets a docked card ("The agent saw only this pull
   request's files" / Fetch the full head); a stop over the limit offers the
   fetch in Resend's place. While it runs the card offers Stop fetching;
   once fetched it says to ask again (the stop's card offers Resend again);
   a failed fetch offers Fetch the full head again. New log action
   `head_fetch`, a clone line ending `none`, `cancelled`,
   `connection_failed`, `sign_in_refused` or `fetch_failed`.
2. **Host.** `epoch_application_host::fetch_full_head` fetches the same
   delta a question would, through the review's own lease and identity
   checks, with `git_smart_workspace_delta_request::WithoutFileLimit`, and
   holds the pack (one, for that review, head and clone). The next copy of
   that head for that clone indexes it instead of fetching; another clone
   fetches its own, with the limit. A workspace made from the pull request's
   files after a failed delta carries `prepared_workspace::DeltaFailure`.
   The reviewer's clone is never written (RFC-BPR-0092: a reviewer-linked
   clone is read only); the held pack lives in the transport's private
   temporary root until replaced or the app closes.
   `clone_link_host::fetch_full_head`/`stop_full_head_fetch` run the job on
   their own worker, like the kept clone's download: cancellable, posted
   back to the decision lane, waited for by quiescence and stopped by
   shutdown or another repository.
3. **Transport.** `acquire_delta` with `WithoutFileLimit` runs the `gh repo
   clone --reference` on the kept clone's runner (no per-file, store or time
   limit; stopped only by its cancel), keeps qualification, identity and the
   object check bounded over their own empty folder, and hands on the one
   pack Git received and completed (owner-private) instead of repacking it
   through a limited spool. Git's words still leave the runner only as
   `core::git_clone_error`.
4. **Qt.** The Agent tab's banner draws core's card; its choices call
   `agent_tab_full_head_intents`, which the window maps to the clone link
   host, and `agent_tab_view::present_full_head` follows the host's state
   for the head under review.
5. **Boundary.** `architecture_boundaries` now pins who may launch on the
   kept clone's runner: only the GitHub CLI Git transport, at most three
   calls, its delta call only behind `aWithoutFileLimit` passed from the
   request alone; and only the host's `fetch_full_head` asks for an
   unlimited delta. `src/adapters/github/AGENTS.md` and
   `docs/architecture/system-architecture.md` say why.

## Acceptance

- AC1. Core: the fetch is offered only for `too_large`; each state's card
  and choices are as above, with Resend's place taken in a stop over the
  limit and given back once fetched; `head_fetch` lines are clone lines and
  read back.
- AC2. Transport, real `/usr/bin/git` under the BPR-2497 fixture (one
  incompressible 40 MiB file the clone lacks): the limited delta is
  `response_limit`; with `WithoutFileLimit` the same delta is fetched, its
  pack over 40 MiB and owner-private; a stopped fetch is `cancelled`; the
  reviewer's clone is untouched.
- AC3. Host: `fetch_full_head` asks for the session's head and the linked
  clone with `WithoutFileLimit`, logs `action=head_fetch failure=none`, and
  the next materialization for that head and clone uses the held pack and
  fetches nothing; another clone fetches its own with the limit; a network
  failure is `connection_failed` in the result and the log; a stop is
  `cancelled`. A question's own delta never asks without the limit, and a
  fallback workspace says why its delta was not used.
- AC4. Qt: an answer over the limit shows the card with Fetch the full head;
  pressing it calls the window's Fetch once; fetching shows Stop fetching,
  which calls Stop; failed offers the fetch again; fetched says so with no
  choice; a stop over the limit offers the fetch where Resend was and
  Resend once fetched; a connection failure offers nothing.
- AC5. `architecture_boundaries` refuses another caller of the kept clone's
  runner, an unguarded delta call, a fourth call, a host call asking for an
  unlimited delta outside `fetch_full_head`, and `WithoutFileLimit = true`
  anywhere.
- AC6. Format and tidy on the changed C++ files, the touched suites and
  `python3 scripts/verify_documentation.py --root .` pass.

## Verification

Run on macOS in the dev preset at the commit that adds this card.

| Check | Result |
|---|---|
| `ctest --preset dev -R core_chat_notice` (AC1) | Passed |
| `ctest --preset dev -R core_operation_diagnosis` (AC1) | Passed |
| `ctest --preset dev -R gh_cli_git_smart_transport` (AC2: fake `gh`, real Git, a 40 MiB file under the limit) | Passed |
| `ctest --preset dev -R application_epoch_host` (AC3) | Passed |
| `ctest --preset dev -R application_clone_link_host` (AC4: the host runs, stops and resets the fetch) | Passed |
| `ctest --preset dev -R qt_agent_full_head_fetch`, `qt_agent_turn_fix` (AC4) | Passed |
| `ctest --preset dev -R architecture_boundaries`, `architecture_boundary_contract`; `tests/scripts/architecture_boundary_tests.py` (AC5) | Passed |
| `coding-format-check` and `clang-tidy --warnings-as-errors` on the changed files (AC6) | Passed |
| `scripts/verify_documentation.py --root .` (AC6) | Passed but for the placeholder ID and `NEXT_ID`, which wait for the reservation on main |

## Owner look

Not required for acceptance. A tests-on look would show the card and the
fixture's rehearsed fetch (a fixture course has no `gh` lease: Fetch the full
head runs about three seconds and ends fetched unless stopped), but no
committed fixture yet serves a review whose delta is over the limit, so a
look needs that fixture first.

The ID BPR-2498 is a placeholder: the integrator reserves an ID on main with
its counter and receipt and renames this card and its `[[BPR-2498]]` tags.
