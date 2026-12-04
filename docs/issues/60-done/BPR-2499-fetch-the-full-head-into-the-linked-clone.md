---
schema: "implement-rfc.card.v1"
id: "BPR-2499"
title: "Fetch the full head goes into the reviewer's linked clone's object store, under a private ref, so it survives a restart and the agent's next copy finds the head in the clone"
status: "Done"
rfcs: []
depends_on: ["BPR-2498"]
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2499--BPR-2499--12cefe953778.json","kind":"feature","found_by":"owner, 2026-12-03, after BPR-2498: \"A fetch isn't the same as changing the actual checked out code tree, it's just adding stuff to the .git folder which should be fine.\"","related_cards":["BPR-1873","BPR-1884","BPR-2497","BPR-2498"],"related_rfcs":["RFC-BPR-0092"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
acceptance: []
---

# BPR-2499: Fetch the full head into the linked clone

## Why

[[BPR-2498]]'s Fetch the full head held the pack it fetched only in the
transport's private temporary root, so a restart lost it and the reviewer's
own later pulls fetched it all again. The owner, 2026-12-03: "A fetch isn't
the same as changing the actual checked out code tree, it's just adding stuff
to the .git folder which should be fine." So the fetch now goes into the
linked clone's object store.

## Change

The core decides, the host performs, Qt presents.

1. **Transport.** `git_smart_transport_port::fetch_into_linked_clone`
   (`git_smart_linked_clone_fetch_request`) replaces the delta's
   `WithoutFileLimit`, which is gone, with the held pack and
   `received_delta`. `gh_cli_git_smart_transport` first reads the clone with
   credential-free local Git (`rev-parse` of its top, common folder,
   shallowness and object format; `extensions.partialclone`; promisor packs)
   and refuses a shallow or partial clone, another object format or a folder
   that is not a clone's top as `clone_unsuitable`. A lock over what it writes
   (`refs/bpr/pull/<n>/head.lock`, `packed-refs.lock`,
   `reftable/tables.list.lock`) is `clone_busy`; a lock is never removed. A
   clone that already holds the head skips the network. Otherwise the same
   `gh repo clone --reference` as before runs on the kept clone's runner into
   the temporary root (no per-file limit, stopped only by its cancel), then
   this process copies the received, self-contained pack into the clone's
   pack folder, index last (`add_received_packs`, now shared with
   [[BPR-1884]]'s kept clone), and local Git runs `update-ref --no-deref
   refs/bpr/pull/<n>/head` with an empty `core.hooksPath`,
   `core.logAllRefUpdates=false`, `gc.auto=0` and `maintenance.auto=false`.
   That `update-ref` opts into `ClassifyCloneError`, so a lock another
   command took meanwhile is `core::git_clone_error::locked`, then
   `clone_busy`. Once the pack is being added the fetch runs to its end, so a
   stop never leaves a pack unnamed.
2. **Choices.** A private ref, not unreferenced objects: Git's pruning keeps
   a referenced head, and the reviewer's own fetches offer it as a have. One
   ref per pull request, `refs/bpr/pull/<number>/head`, the namespace the
   kept clone already uses; a moved head replaces it and the old head's
   objects become Git's to prune. No branch, tag, remote-tracking ref,
   `HEAD`, index, working tree or configuration is written, no hook runs and
   no automatic maintenance starts.
3. **Host.** `epoch_application_host::fetch_full_head` checks the review's
   copy holds the head, then asks the transport to fetch into the clone; the
   held delta (`held_full_head`, `FullHead`) is removed, and the next
   question's copy finds the head through the existing read-only
   `HeadFromClone` path. New `managed_clone_failure::clone_busy` and
   `clone_unsuitable`; the `head_fetch` line ends `locked` or `unsupported`
   for them (both now clone-scan failures). Git's words still leave the
   runner only as their class.
4. **Core and Qt.** `full_head_fetch_state` gains `busy` ("Your linked
   clone is busy", Fetch the full head again) and `unsuitable` ("Your linked
   clone cannot take the head", no fetch); the card and the tip say the fetch
   goes into the clone's Git objects and leaves files, branches and settings
   alone. A stop over the limit offers the fetch again while busy and Resend
   when unsuitable. `clone_link_host` maps the job's failure to the state.
5. **Boundary and documents.** `architecture_boundaries` refuses
   `WithoutFileLimit` anywhere, a `fetch_into_linked_clone` call outside the
   host's one call in `epoch_host_review_reads.cpp` (and the port, the
   provider's guard and the transport), a transport `update-ref` outside
   `refs/bpr/pull/`, and a linked-clone fetch without the hook, reflog and
   maintenance settings. `src/adapters/github/AGENTS.md`,
   `docs/architecture/system-architecture.md`, `product-contract.md` and
   `ai-agent-boundary.md` state the single allowance and quote the owner;
   every other path still only reads the linked clone.

## Acceptance

- AC1. Core: `busy` and `unsuitable` cards and the stop's choices are as
  above; `git_clone_error::locked` classifies Git's lock words; `head_fetch`
  lines ending `locked` and `unsupported` are clone lines and read back.
- AC2. Transport, real `/usr/bin/git` under the BPR-2497 fixture (one
  incompressible 40 MiB file the clone lacks), into a linked clone with a
  working tree, an edited and an untracked file, a branch, a remote-tracking
  ref, a `reference-transaction` hook and `core.logAllRefUpdates=always`: a
  stopped fetch is `cancelled`; a ref or packed-refs lock is `clone_busy`,
  kept and nothing written; a shallow clone, a partial clone and a folder
  inside the clone are `clone_unsuitable`; the fetch adds a pack over 40 MiB
  and `refs/bpr/pull/17/head` at the head, `fsck --connectivity-only`
  passes, every other file of the clone outside `objects` and `refs/bpr` is
  byte-identical, `HEAD`, the branch and the remote-tracking ref are
  unchanged, no hook ran, no reflog or `gc.pid` was written; a second fetch
  names the head again.
- AC3. Host: `fetch_full_head` asks the transport to fetch the session's
  head into the linked clone and asks for no delta, logs
  `action=head_fetch failure=none`, and the next materialization lends the
  head from the clone and fetches nothing; network, sign-in, busy, unsuitable
  and malformed failures are `connection_failed`, `sign_in_refused`,
  `locked`, `unsupported` and `fetch_failed` in the result and the log, with
  no path in the detail; a stop is `cancelled`. A question's own delta never
  writes the clone.
- AC4. Clone link host and Qt: a busy fetch ends `busy`, an unsuitable one
  `unsuitable`; the Agent tab's busy card offers the fetch again, which calls
  the window, and the unsuitable card offers nothing.
- AC5. `architecture_boundaries` refuses each case in Change 5, and the
  kept clone's runner keeps at most three callers, all in the transport.
- AC6. Format and tidy on the changed C++ files, the touched suites and
  `python3 scripts/verify_documentation.py --root .` pass.

## Verification

Run on macOS in the dev preset at the commit that adds this card.

| Check | Result |
|---|---|
| `ctest --preset dev -R core_chat_notice`, `core_operation_diagnosis` (AC1) | Passed |
| `ctest --preset dev -R gh_cli_git_smart_transport` (AC2: fake `gh`, real `/usr/bin/git` 2.50.1, a 40 MiB file over the limit) | Passed |
| `ctest --preset dev -R application_epoch_host` (AC3) | Passed |
| `ctest --preset dev -R application_clone_link_host`, `qt_agent_full_head_fetch`, `qt_agent_turn_fix` (AC4) | Passed |
| `tests/scripts/architecture_boundary_tests.py` (169 tests); `ctest --preset dev -R architecture_boundaries` (AC5) | Passed |
| `app_better_pull_review` builds with the window's unchanged wiring | Passed |
| `coding-format-check` (`format_check.py`) and `clang-tidy --warnings-as-errors` on the changed files (AC6) | Passed |
| `scripts/verify_documentation.py --root .` (AC6) | Passed but for the placeholder ID, which waits for the reservation on main |

## Owner look

Not required for acceptance: the visible change is two card states and
wording on BPR-2498's card, and no committed fixture yet serves a review whose
delta is over the limit.

The ID BPR-2499 is a placeholder: the integrator reserves an ID on main with
its counter and receipt and renames this card and its `[[BPR-2499]]` tags.
