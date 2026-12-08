---
schema: "implement-rfc.card.v1"
id: "BPR-2554"
title: "Verify and close RFC-BPR-0138"
status: "Backlog"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
closeout_for: ["RFC-BPR-0138"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0004-close-babysit-a-pull-request-from-home.md","draft_title":"Close Babysit a pull request from Home"}
---

# BPR-2554: Verify and close RFC-BPR-0138

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`.

Acceptance assessment for babysitting's watch, decision, raises, log and Home surface.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` with the test account as the reviewer: a failing required check, a review round and an approval, each raised or kept quiet as the table says.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Babysit and Stop babysitting are on the Home row menu and the Pull Request menu of an open pull request I authored and on no other; starting sends nothing to GitHub and starts no agent; the state survives a restart; and a ninth babysat pull request is refused with the reason. | Pending | Pending | Not implemented |
| **AC02:** For each row of the decision table, a fixture with exactly those remembered and observed facts yields that decision from the core with no clock, request or Qt, and replaying the same observations yields the same decisions. | `ctest --preset core-only -R core_babysitting` (a test per table row, precedence, replay) | Pass ([[BPR-2551]]) | `1e023b49c` |
| **AC03:** A failed check that is not required, and a required check that also fails on the base branch's head, leave a babysat row's move unchanged and raise nothing, while the same facts on a pull request that is not babysat still read Failing; with requirements unknown, every failed check raises. | `core_babysitting` test_better_facts_for_the_next_move and the quiet-failure tests | Pass in core ([[BPR-2551]]); the Home row path is [[BPR-2553]]\'s | `1e023b49c` |
| **AC04:** A raise produces one notification in the Babysat pull requests category without source or comment text, whose activation opens that pull request; the same standing reason does not notify again; and six comments in one round raise once. | Pending | Pending | Not implemented |
| **AC05:** With several babysat pull requests the host sends one batched request per account per cycle, at 60 seconds while a check runs and 300 seconds otherwise; with the remaining rate limit under 500 it sends none until reset and the row says so; and Pause babysitting stops every babysat read. | Pending | Pending | Not implemented |
| **AC06:** After the application was not running while a check failed and a review arrived, the first read raises each once and the log says how long nothing was watched. | Pending | Pending | Not implemented |
| **AC07:** A merged or closed pull request stops being babysat, a merge is said once, and its log remains readable for 14 days. | Pending | Pending | Not implemented |
| **AC08:** The activity log lists observations, quiet notes and raises newest first with a line at my last look, holds no source or comment text, and never exceeds 200 entries. | Pending | Pending | Not implemented |
| **AC09:** A babysat row keeps its section and RFC-BPR-0098 order, carries the mark, and its sentence gives the newest entry I have not seen; the Babysat filter shows exactly the babysat rows. | Pending | Pending | Not implemented |
| **AC10:** On a frozen build serving authored pull requests of which some are babysat, with a log that holds quiet notes and raises, the owner accepts the controls, the row, the log and the label. | Pending | Pending | Not implemented |

## Milestone checkpoint: watch-and-raise (2026-12-07, second owner)

Run `babysit-pr-v1-r1`, mandate `2026-12-07-import-mandate`, strategy
coordinator-implementer (recipe 2). Lane
`claude/rfc-implementation-amendments-d304ae`; binding obligation fingerprint
`sha256:a0ae50d9ed7b145d19e9dad87ec9a9ef5ab4288459c3b92ef0ae5933bd14de4c`
(plan `babysit-pr-v1`, milestone `watch-and-raise`, four cards, five exits),
taken with `milestone_checkpoint.py bind` discovery pinned to
`docs/rfcs/plans/babysit-pr-v1/milestone-plan.json` because other live plans
fail the installed helper.

- Done: [[BPR-2551]] (core, `1e023b49c`).
- In Progress: [[BPR-2552]], claimed `aae3184de` (mirrored to `main` as
  `a5e28b485`). Built on the lane:
  - `src/application/{include/bpr/application,src}/babysitting_host.*`: one
    host per profile; one batched read per account per cycle (60 s while a
    check runs or a merge state is unknown, 300 s otherwise); the rate floor
    from the answer's `X-RateLimit-Remaining` (none sent until
    `X-RateLimit-Reset`, `rate_floor_until()` for the row); Pause; raises
    and a merge posted once in the Babysat pull requests category
    (title `Babysat pull requests: owner/repo #N`, body `core::babysat_text`);
    activation returns the pull request and counts as looking; backoff;
    stale-session refusal; Babysit sends nothing (the next cycle reads it).
    `babysitting_state` gained `Defaults` (Settings).
  - GitHub: `read_operation::list_babysat_pull_requests` (one GraphQL query,
    an alias `bN` per pull request across repositories, `isRequired(pullRequestNumber:N)`
    and `baseRef.target` checks; `BabysatPlain` leaves them out and the
    provider asks again plain when a server refuses a field);
    `src/adapters/github/src/github_babysat_read.*` parses answers;
    `github_provider::read_babysat`. Fixtures `tests/fixtures/github/babysat-v1/`.
  - SQLite: `bpr/adapters/sqlite/babysitting_store.hpp` (`babysitting.sqlite3`).
  - Composition: `profile_runtime*` builds the host with its own sink on the
    activity tray, its own timer and store; adopts with the account session;
    a click opens the pull request.
  - Tests: `application_babysitting_host`, `github_babysat_read`,
    `sqlite_babysitting_store`; operation-enumerating GitHub tests updated
    (27 compiled reads).
  Commits `d1572d611` (host), `afa0dda91` (GitHub, SQLite, composition).
- Verification of BPR-2552 so far: full `cmake --build --preset dev` green;
  `application_babysitting_host`, `github_babysat_read`,
  `sqlite_babysitting_store` and the operation-enumerating GitHub contract
  suites pass (10/10 focused, 9/9 architecture); clang-format 22 and
  clang-tidy 22 `--warnings-as-errors` clean on the new translation units;
  documentation gate OK. One live read of the extended query on
  `MikeMarcin/BPR-Test` (#1 open, #196 closed) answered with data and no
  errors; `X-RateLimit-Remaining` 4999 before, 4998 after.
- Remaining for BPR-2552 before Finish: a composed notification course
  through the app's sink (metadata-only payload, activation opens the pull
  request, e.g. a `tests/end_to_end` course over the fixture provider); a
  fixture answer for `list_babysat_pull_requests` in
  `src/app/src/github_public_path_fixture.cpp` so a fixture run that
  babysits reads instead of failing (needed for the BPR-2553 look). Then
  `issue_board.py finish BPR-2552` and mirror the move to `main`.
- Backlog: [[BPR-2553]] (design round first, `frontend-design` loaded),
  this card.
- Open design choice for the BPR-2553 look: the first read after Babysit is
  turned on raises nothing.
- Pre-existing core-only failures, confirmed independent of this
  milestone: `contained_temporary_usage_contract` (flags
  `tests/scripts/verify_test_waits_tests.py`), `msvc_secure_crt_contract`
  (`tests/adapters_qt/insights_agents_section_tests.cpp:144,153`) and
  `qualification_case_inventory_contract` (hash of
  `tests/adapters_qt/workbench_window_tests.cpp`); every input they read is
  byte-identical to `1469e64e1`.
- BPR-2553 next: `frontend-design` is loaded for it; prepare the design
  round (candidates for the mark, the row sentence and the log) as a new
  short attended-review session with one Accept/Reject question each, then
  the Qt work: Babysit / Stop babysitting / Babysitting options… in
  `workbench_window_header_and_queue_settings.cpp` (Home row menu, beside
  Ignore) and the Pull Request menu (`workbench_window_queue_controls_and_menus.cpp`
  and `desktop_menu_bar.cpp`, beside Follow); Pause on Home; the Babysat
  filter and header count; the row reads `babysitting_host::state()` and
  `rate_floor_until()` through a profile-runtime observer.
- Pending human evidence: AC10 and this card's live BPR-Test course. No
  attended session is open.
