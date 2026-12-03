---
schema: "implement-rfc.card.v1"
id: "BPR-2497"
title: "An agent question on a clone behind the head failed with transport failure 1, step 9 until the reviewer pulled by hand: real Git deletes the oversize pack, so the delta's size wall read as unreadable, and nothing recovered"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2497--BPR-2497--75d6c35dc27b.json","kind":"defect","found_by":"owner, 2026-12-03, on macOS: opening the Agent tab on a pull request said the linked clone was missing head 1cbd4c082a09 and fetching the pull request's new objects failed; the log said transport failure 1, step 9; only a manual pull outside the app and deleting caches got past it","related_cards":["BPR-1772","BPR-1873","BPR-1879","BPR-1884","BPR-2295"],"related_rfcs":["RFC-BPR-0092"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
acceptance: []
---

# BPR-2497: An agent delta over the per-file limit read as unreadable and needed a manual pull

## Observed

The owner, 2026-12-03, on macOS. Opening the Agent tab on a sparse review
with a linked clone:

- Card: "The linked clone is missing head 1cbd4c082a09, and fetching the pull
  request's new objects for the agent failed. Resend, or show the log for the
  cause."
- Show the log: "What the linked clone lacks of the head was not fetched for
  the agent: they could not be read (transport failure 1, step 9)."

Resend repeated it. The owner pulled the clone outside the app and deleted
caches in Settings before the question went through.

## Cause

Failure 1 is `unavailable`; step 9 is `clone`. The `gh repo clone --bare
--revision=<head> --reference=<linked clone>` that fetches what the clone lacks
(`acquire_delta`, `src/adapters/github/src/gh_cli_git_smart_transport.cpp`)
ended non-zero.

1. **The delta was over the per-file limit.** The delta is every object
   reachable from the head and from no ref of the linked clone. A clone that
   is behind the base branch lacks everything merged since its last pull, not
   only the pull request's commits, and Git writes it as one pack. The
   acquisition runner caps every file at 32 MiB with `RLIMIT_FSIZE`
   (BPR-1873 kept that cap for the delta), so the kernel stops `index-pack`.
2. **Real Git leaves nothing behind.** When `index-pack` dies, `git clone`
   prints only `fatal: fetch-pack: invalid index-pack output`, exits 128 and
   its `remove_junk` deletes the clone it was writing, the oversize temporary
   pack included. Reproduced with `/usr/bin/git` 2.50.1 under `ulimit -f`.
   `reached_file_limit(root)` then finds no file at the limit, so the size
   wall was reported as `unavailable`: "they could not be read", with
   "Resend" as the advice. BPR-1873 AC7's test used a fake `gh` that left the
   oversize file in place, so it never saw what real Git does.
3. **Nothing recovered.** The question stopped on any delta failure. A pull
   made the clone hold the head, so no delta was needed. That is why only the
   manual pull worked.
4. **The log could not say any of this.** The clone's standard error was
   discarded, so "transport failure 1, step 9" was all there was.

Ruled out on the way, each with real Git and the app's write sandbox: an
unadvertised pull request head, a head a force push left behind (GitHub
serves it; checked live on BPR-Test with a scratch branch, since deleted), a
partial or torn reference clone, `extensions.worktreeConfig`, a large real
clone as the reference. A shallow reference or a linked worktree is refused
by Git, but the clone link only admits a working folder with a `.git`
directory, and a shallow one is now classified as `reference_refused`.

## Change

1. **Git's words, as a class.** `core::classify_git_clone_error` sorts a
   failed clone's standard error into a fixed class (`reference_refused`,
   `authentication`, `connection`, `object_not_served`, `pack_not_stored`,
   `incomplete_pack`, `other`). A clone request opts in with
   `ClassifyCloneError`. The GitHub CLI runner reads the words within the
   request's standard-error limit, filters them for the credential like
   standard output, classifies them, wipes them, and returns only the class.
   No Git text leaves the runner, as `src/adapters/github/AGENTS.md`
   requires. `git_smart_transport_error::GitError` carries the class from
   every clone exit.
2. **A size wall is a size wall again.** In the delta, `pack_not_stored`
   counts as the size limit (`response_limit`) like a file left at the limit.
   `connection` is `network` and `authentication` is `authentication`, so the
   reviewer's words name the connection or the sign-in, not an unreadable
   head.
3. **The log names the error.** The delta's detail ends
   `(transport failure N, step M, git <class>)`. The workspace line gains
   `delta_failure=<too_large|connection|sign_in|failed> delta_git=<class>`
   when a delta was asked for and not used. A line without a failed delta is
   unchanged.
4. **The question recovers without a pull.** When the delta cannot be
   fetched, the workspace is made from the pull request's files, the same
   PR-only workspace a review with no clone gets (BPR-1873 AC5). The turn's
   footer already says the agent sees only this pull request's files.
   Cancel, and a head the review's copy no longer holds, still stop the
   question. When the pull request's files cannot be read either, the
   delta's own failure is reported as before.

## Acceptance

- AC1. A delta clone that real Git ends at the per-file limit is
  `response_limit` at `clone`, never `unavailable`. One that ends with only
  `fatal: fetch-pack: invalid index-pack output` is `response_limit` with Git
  class `pack_not_stored`. A cut connection is `network` with class
  `connection`.
- AC2. A failed clone's Git words reach the log only as a fixed class. The
  class survives describe/parse, is written only beside a delta failure, and
  a delta failure always names it.
- AC3. A delta that cannot be fetched (too large, failed, connection) still
  answers the question from the pull request's files, borrowing no clone,
  and the workspace line says `delta_failure=…` and `delta_git=…`. A
  cancelled delta makes no workspace.
- AC4. When the pull request's files cannot be read either, the delta's own
  reason and detail are returned, with `step 9, git <class>` in the detail.
- AC5. `core-only`, `architecture_boundaries`, the touched suites, the format
  and tidy gates on changed files, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner question

This card keeps the approved 32 MiB per-file wall on the delta and falls back
to the pull request's files. The question is answered, but with weaker
context, until the clone is pulled. The alternative is to fetch the delta
without a byte wall, as the kept clone does (owner, 2026-11-05: "a cancel and
a progress would be better"), so a clone that is behind still lends the full
head. `architecture_boundaries` currently allows only the kept clone to drop
the wall, so that is the owner's decision, not this card's.

## Verification

macOS, dev preset, at the commit that adds this card.

| AC | Check | Result |
|---|---|---|
| AC1 | `gh_cli_git_smart_transport`: real `/usr/bin/git` under the runner's real 32 MiB `RLIMIT_FSIZE`, a delta holding one incompressible 40 MiB file: `response_limit` at `clone`. With the old classification restored, the same check fails ("never transport failure 1") | pass; fails on the old code |
| AC1 | `gh_cli_git_smart_transport`: fake `gh` modes reproducing Git's exact words: `fatal: fetch-pack: invalid index-pack output` with the clone removed is `response_limit`/`pack_not_stored`; `early EOF … index-pack failed` is `network`/`connection`. Fails on the old classification | pass; fails on the old code |
| AC2 | `core_operation_diagnosis` > `test_workspace_delta_trace`: every class from Git's real lines, connection and authentication ahead of `index-pack`; `delta_failure`/`delta_git` round-trip, only together, never `none` | pass |
| AC2 | `github_cli_process_runner`, `gh_cli_transport`: the runner's opt-in leaves every other request unchanged | pass |
| AC3 | `application_epoch_host` > `sparse_agent_workspace_borrows_the_clone_and_fetches_only_what_it_lacks`: too large, failed and connection deltas each answer from the pull request's files, no clone borrowed, log `source=pull_request_files … clone=1 … delta_failure=… delta_git=…`; a cancelled delta makes nothing | pass |
| AC4 | same test: with the pull request's files unreadable too, each delta failure keeps its reason, and the detail ends `step 9, git pack_not_stored)` | pass |
| AC5 | `architecture_boundaries`, `architecture_boundary_contract`, the core-only preset built whole and its 205 `core_*` rows (`ctest --preset core-only -R '^core_'`), `_coding-standard/scripts/format_check.py` and `tidy.py --warnings-as-errors` on the 13 changed C++ files, `verify_documentation_tests.py` | pass |
| AC5 | `python3 scripts/verify_documentation.py --root .` | pass except `NEXT_ID`: this card's ID was not allocated on main (see below) |

The ID BPR-2497 is main's next free number when this card was filed (main
gave BPR-2496 to another card meanwhile). `allocate_issue_id.py` refuses to
reserve outside the configured main integrator. The integrator reserves it on
main with its counter and receipt, or renumbers this card and its
`[[BPR-2497]]` tags.
