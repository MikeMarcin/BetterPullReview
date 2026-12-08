---
schema: "implement-rfc.card.v1"
id: "BPR-2316"
title: "The return reread asks GitHub whether anything changed before reading the pull request again"
status: "Done"
rfcs: []
depends_on: ["BPR-2315"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"performance","reservation":"docs/issues/_reservations/BPR-2315--BPR-2316--9d803824eace.json","origin":"owner, 2026-11-20: \"if something did change after the cheap anything new then im fine with dimming\"","related_cards":["BPR-1867","BPR-1850","BPR-2315"],"acceptance":["AC1","AC2","AC3","AC4"]}
---

# BPR-2316: The return reread asks GitHub whether anything changed before reading the pull request again

## Asked

The owner, 2026-11-20, of the reread a window makes when it comes back to a
pull request whose update is five minutes old ([[BPR-1867]]): "after 5
minutes usually nothing has changed so its just disruptive for no value for it
to dim like that", then: "if something did change after the cheap anything new
then im fine with dimming".

[[BPR-2315]] made that reread quiet: it no longer dims, rewords or disables
anything, and when it finds nothing nothing on screen changes. It is still a
whole read of the pull request (metadata, files, commits, reviews, threads,
comments, checks and update history, each paged), so it still spends the
account's GraphQL budget and the window's read lane every time the window is
activated more than five minutes after its last update. This card makes it
cheap.

## Design to settle first

- **The probe.** One small read whose answer changes whenever anything the
  review shows changes. The candidates:
  - REST `GET /repos/{owner}/{repo}/pulls/{number}` with `If-None-Match` (a
    304 does not count against the rate limit, as [[BPR-1850]]'s notification
    poll uses). Its ETag moves with the head, the title and body, the state,
    `updated_at` and the comment and review-comment counts. It does **not**
    move when a check run finishes, a thread is resolved or a reaction is
    added, which the Overview and Discuss show.
  - A one-query GraphQL stamp: `updatedAt`, `headRefOid`, the head commit's
    `statusCheckRollup { state }` and the review-thread and comment total
    counts. One point, no conditional request, covers checks.
  Either needs a baseline taken by the full read itself, so the first return
  after an open compares against what was shown, not against a previous
  probe.
- **The contract.** A new provider read goes through the GitHub read
  contract, the wire request validation and operation policy, and the fixture
  provider (`contracts/v1` packs), like every other read; signed-out public
  preview needs its own answer or none.
- **The rule.** Unchanged: nothing happens and the update's age is reset, so
  the next return is five minutes on. Changed or unknown (the probe failed):
  the full reread runs as today. A rate limit's wait still holds the probe.

## Acceptance

- AC1. A return to a pull request whose probe answers unchanged sends no full
  read and changes nothing on screen; its diagnostic line names the probe and
  its answer.
- AC2. A return whose probe answers changed (a push, a comment, a finished
  check, a resolved thread, whichever the chosen probe covers, and the gaps
  named) runs the full reread.
- AC3. A probe that fails or is refused falls back to the full reread.
- AC4. Fixture and contract courses for both answers; a live course on
  BPR-Test measures the probe's cost against the full read's.

## Design settled

Still relevant on 2026-12-07: main's return (`refresh_due_on_return`) still
paid a whole quiet reread.

- **The probe** is the GraphQL stamp, not the REST ETag: the ETag misses a
  finished check and a resolved thread, which the Overview and Discuss show.
  `GetPullRequestFreshness` reads `updatedAt`, `headRefOid`, `state`,
  `isDraft`, the first hundred review threads (`isResolved`,
  `comments{totalCount}`) and their `totalCount`, and the first hundred
  `statusCheckRollup` contexts of the last commit, kept only when that commit
  is the head.
- **The baseline** is the accepted snapshot itself
  (`application::freshness_stamp_of`: REST `updated_at`, head, state,
  threads, check runs and statuses the read held), so the first return after
  an open compares with what was shown and costs no extra request.
- **The contract.** A new read operation outside the recorded manifest
  catalogue, one page, authenticated only: signed-out has no answer and reads
  again. The public-path fixture serves it from what its snapshot reads
  served.
- **The rule** (`core::compare_freshness`, `core::confirm_refresh`).
  Unchanged: nothing is read and the update's age starts again. Changed,
  unknown, failed, refused, signed out, or a read already under way: the
  reread runs as before. A rate limit's wait holds the return, and so the
  probe (`refresh_due_on_return`).
- **Gaps** (named in `docs/architecture/github-provider-contract.md`):
  reactions; an edit that leaves `updatedAt` where it was; threads and checks
  past the first hundred (the thread count still moves); a check of a last
  commit that is not the head.

## Evidence

Landed 2026-12-08 on lane `worktree-agent-aa690c10b32bfe49a`.

- **AC1:** `application_open_pull_request_activity_public_path` (dev preset)
  passes: a return five minutes on, with the probe answering unchanged, makes
  one probe and no snapshot read, veils, disables and notes nothing, leaves
  the refresh `updated`, and makes the update current, so an immediate
  second return asks nothing. `application_github_window_read_host`
  (`test_the_freshness_probe_compares_with_what_was_shown`) checks the
  `github.pull_request` line `freshness_probe=unchanged|changed|unknown`;
  `application_release_maintenance` (`test_pull_request_freshness_export`)
  checks that the export keeps it. `core_refresh_feedback` covers
  `compare_freshness`, the names and `confirm_refresh`.
- **AC2:** the same course's second return, after a reply that moved the
  update time, probes once, answers changed and rereads as the application's
  own update, bringing the reply with the file still on screen. The host test
  answers changed for a moved update time and for a resolved thread; the core
  test for a push, a state, a thread count, a resolved thread, a reply, a
  check that finished and a new check.
- **AC3:** the course's third return, with the probe failing, rereads. The
  host test answers unknown with nothing shown, with no answer, and while a
  read is under way (no request is made then).
- **AC4:** `github_paged_read` (`test_freshness_read`) holds the wire shape
  (one POST to `/graphql`), the parsed stamp, a non-head last commit, a
  head without checks, malformed answers and the signed-out refusal;
  `github_read_contract`, `github_anonymous_read_contract`, `gh_cli_transport`
  and `native_https_anonymous_read_contract` admit the operation where they
  should. Live: `python3 tests/scripts/freshness_live_course.py --tool
  <build>/tests/github_contract/reaction_live_course --work <scratch>` on
  MikeMarcin/BPR-Test exited 0 (`freshness-live:OK`) on pull requests 198
  and 199 (199 with the status steps); 197, the first run, stopped at a
  baseline taken inside GitHub's update-time lag, before the course retook
  baselines. All three are closed and their branches deleted. The full read cost 14 requests (10 core,
  3 GraphQL, 1 search) and about 150 KB; the probe 1 GraphQL request and about
  450 bytes. Answers: nothing, unchanged; a pull request comment, changed; a
  reaction, unchanged (a named gap); that comment's edit, changed (the edit
  moved `updatedAt`); a resolved thread, changed; a thread reply, changed; a
  push, changed; a commit status pending, then success, changed each time.
  `updatedAt` did not move for the resolution, the reply or the statuses; the
  thread and check stamps caught them. GitHub moved `updatedAt` a few seconds
  after a reply and after opening, so a baseline taken in that window was
  retaken once; in the product that costs one more reread.
- Hostile (RFC-BPR-0136): `python3 scripts/run_test_suite.py --preset dev
  --tests-regex '^application_open_pull_request_activity_public_path$'
  --jitter-seed N --time-scale 3 --contend 2` passes for seeds 99, 2316 and 7
  (`stress.jitter_seed` as given). Earlier runs found the course waiting on a
  quiet reread while focus had come back to the drawer's comment editor; the
  returns now click into the code before waiting. Two earlier seed-2316 runs
  also stopped in the BPR-1867 writing section ("the comment is still being
  written in the drawer"), before any probe, and the third passed, so that
  section may race under jitter.
- Composition: `application_review_round_trip_composition_contract` passes
  with the production manifest digest resealed (comment in the file);
  `architecture_boundaries` and `test_waits_contract` pass. clang-format 22
  and clang-tidy are clean on the changed files.
