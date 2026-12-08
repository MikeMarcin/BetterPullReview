# RFC-BPR-0108 verification

Mandate `v0-5-0-prerelease-targets-r1`, milestone `local-draft-entry`
([[BPR-2019]], [[BPR-2020]], [[BPR-2021]], closeout [[BPR-2022]]).
RFC_BASE_SHA: `dc5453afa3ba0e1620fe30bf97b17211e09ba4bd`. Product candidate:
`3585dedc7`. Frontend-design was loaded before the Qt surface work. Owner
amendments in force: "If you need it you need it go build it."; "main should
be the source of truth for the tracker"; "Continue working unattended, you can
file reviews but dont block on their results". Debug timings are nongating;
nothing below is a timing claim.

## What was built

| Layer | What |
|---|---|
| Core (`core/local_draft.hpp`) | Draft identity; the remote-chain walk (`step_remote_chain`: hosted remotes end it, one local remote is followed, two are refused, a revisit is a cycle, a fifth hop is refused); target choice from the reached clone's remote default branches (never the branch's upstream, never `origin` among several repositories, never an assumed `main`); the comparison from `merge-base --all` (one base, none, several); the committed change; the candidate's changes with only selected working files; worktree resolution by Git-directory identity and branch (`same`, `branch_switched`, `moved`, `other`); bounded, versioned transitions (candidates, notes, title, target, rebind, association); In preparation and the pull request mark; the stored JSON (glaze) |
| Git adapter | `make_installed_git_local_draft_reader`: the publication catalog's isolated store, read-only: `merge-base --all`, `ls-tree`, `cat-file blob`, with the worktree's objects and each chain clone's as alternates. No config, hook, ref or index of the worktree is read by Git; nothing is fetched or written |
| Application | `local_draft_discovery` (refs, config, index and working files as data through the workspace port; the scan hashes working files as Git would and lists edits apart; `capture_local_draft` reads both sides of every change and re-reads working bytes against what was listed); `open_local_draft` (the one open both the desktop and `bpr draft open` make); `local_draft_workbench` (host, lanes, projection) |
| SQLite | `state/v1/local-drafts.sqlite3`: versioned draft records, content-addressed objects, pins; a write names the version it read; 1 GiB and 64-draft bounds refuse with the amounts; discard removes the record and objects only it named |
| Qt | (2026-11-13: `local_draft_view` deleted; the draft is shown in the pull request window, see below) `local_draft_view` (title, source-into-target identity with exact commits in its tooltip, Candidate chooser, Refresh, Discard…, Close; Changes, Not committed, Notes, the diff); Home's author entry (Prepare Pull Request…, In preparation) above Home's sections; Review Cycles moved below them; the prepared chip and Open Local Preparation on a pull request row |
| App | `local_draft_desktop` in every window; `bpr draft open [PATH] [--context TEXT]`, run here under the profile's lease or forwarded to the owning desktop (owner channel operation `local_draft`); the attended look `--attended-local-draft PATH` |

Thresholds (AC07 asks for them to be recorded): 64 drafts, 32 candidates per
draft, 4096 changed paths and 512 included working files per candidate, 16 MiB
per kept file (a larger side is named and its bytes are not kept), 256 MiB per
candidate, 1 GiB in the store, 512 notes of 16 KiB, four local-remote hops; a
working-tree scan stops at 200,000 entries or 2 GiB read and says so.

## Criteria

| Criterion | Evidence | Result |
|---|---|---|
| AC01 | `local_draft` (real repositories by the build's Git, the product's workspace source, Git reader and store through `open_local_draft`): a primary clone whose `main` moved after the branch opens with source `feature/search-results`, target `acme/engine main` from `origin/HEAD`, the merge base recorded apart from the target tip, only the branch's two changes, both sides' exact bytes kept, and HEAD, index, `git status` and every ref byte-identical; a linked worktree and an isolated `clone --shared` clone open the same way. `application_local_draft_desktop_public_path` (real window and composition): Home's Prepare Pull Request…, signed out, to the draft page with "feature/search-results into acme/engine main", the title row's Local draft badge, the exact diff on the first screen, checkout unchanged. The shipped composition (dev app, offscreen, `--attended-local-draft`) reached `ATTENDED_LOCAL_DRAFT_SHOWN` on the generated worktree. Negative control: comparing against the target tip instead of the merge base fails the course at "only the branch's changes" | Pass |
| AC02 | `local_draft`: a modified tracked file and an untracked file are listed apart, an ignored one is not, nothing enters a candidate unselected; a selected file enters with its exact working bytes, origin `working` and the qualification "includes working files"; a filtered or over-bound file cannot be selected. `core_local_draft`: selection rules. Desktop course: the Not committed list, ticking a file offers Refresh, the successor shows the working bytes (italic) | Pass |
| AC03 | `local_draft`: an isolated shared clone resolves through its primary clone to the hosted remote, and the target tip is the hosted remote's, not the primary's local `main`; a `--no-local` clone that lacks the hosted tip reads it through the chain's objects; a cycle of local remotes is the `remote_chain` recovery and creates nothing; a fork with `origin` and `upstream` asks which (`several_repositories`) and the chosen parent compares correctly; no common history is `no_common_base`; a tip the objects lack is `target_unavailable`; no `refs/remotes/origin/HEAD` asks for the branch (`no_default_branch`); a detached head is `detached_head`; the tracking branch never sets the target; each leaves existing drafts as they were. `core_local_draft`: chain, fork, several bases | Pass |
| AC04 | `local_draft`: a successor candidate keeps the first; a write against the older version is `stale`; an external edit after capture does not move kept bytes, and bytes that changed since listing are refused (`changed`); a new store over the same profile reads candidates and notes back; a branch switch makes another draft and leaves the first; a moved folder is `moved` and nothing is rebound; another repository at the same path is not resumed. Desktop course: restart keeps two candidates and the note | Pass |
| AC05 | Desktop course: after a restart, the harness handoff (`local_draft_desktop::open_location` with context) resumes the same draft, adds the context as a harness note and makes no second draft. `bpr draft open` from a terminal (no desktop): created a draft (JSON result, context as a note), the second run resumed the same identity, a clone with no hosted remote answered `not_ready`/`remote_chain`, a plain folder `not_git`. Nothing publishes | Pass, except that `bpr draft open` forwarded to a running desktop (owner channel `local_draft`) has no course: it is built and runs the same `open_local_draft`, then shows the draft |
| AC06 | Desktop course: Prepare Pull Request… on Home signed out, above Home's sections; Review Cycles keeps File › Open Project… and its Home section, now below; `application_review_cycle_desktop_public_path` passes unchanged. In preparation opens by double-click or Return; the page opens on Changes with the title out of the tab order until clicked | Pass for reachability and keyboard; the look is the owner's ([Owner look](#owner-look)) |
| AC07 | `local_draft`: discard removes the draft and its material; the worktree, its branch and its working edits are unchanged; at 64 drafts a new open answers `full` with 64 of 64 and nothing is evicted. `core_profile_data_reset` and `sqlite_profile_data_reset_files`: `local-drafts` and `local-draft-git-v1` are review data, removed (and copied when asked) by Reset review data and Reset everything. Desktop course: Discard… removes the draft and leaves the worktree byte-identical | Pass; `application_profile_data_reset_public_path` was not run (its binary was removed for disk) |
| AC08 | `core_local_draft`: an associated draft leaves In preparation and is found for its pull request. Desktop course: an associated draft is not listed In preparation and its pull request (`acme/engine#7`) is in Home's prepared set, which the row's chip ("Prepared here", or "Draft, prepared here") and its Open Local Preparation item read; a resumed draft opens on Changes with no chat | Pass for the set, the list and the opening state; a queue row drawn with the chip has no course, and an association is recorded only by a verified read that this milestone does not compose (see [Limits](#limits)) |

## Runs

At `3585dedc7` (dev preset, Debug): `core_local_draft`, `local_draft`,
`core_profile_data_reset`, `sqlite_profile_data_reset_files`,
`application_review_cycle_desktop_public_path`,
`application_local_draft_desktop_public_path` (6/6). clang-format 22 on every
changed C++ file; clang-tidy (warnings as errors) on the eight new
translation units. Documentation gate: `DOCUMENTATION_OK`.

## Limits

- Association: `associate_draft` admits only a pull request whose head is the
  draft's branch and whose base is its target; nothing in this milestone reads
  a pull request to offer one. The publication RFC (RFC-BPR-0111) creates the
  pull request and records the association.
- Committed material is kept in the store when the candidate is captured, so
  a candidate stays readable after a rebase or garbage collection.
- `core.autocrlf` is noticed as a qualification, not applied; a filtered
  tracked file is not compared (the count is in the Not committed tooltip).
- A bare primary clone on the chain is unreadable through the workspace port
  and is the `remote_chain` recovery.

## Owner look

Filed, not waited on (session in the [handoff](../issues/_checkpoints/v0-5-0-prerelease-targets-v1/handoff.md)).

## Owner verdicts (attended session 5f049205ae4d7f19c1593afa81ea39df, handed back 2026-11-12T06:21:00Z)

- `BPR-2021-draft-page`: **Accept** (decision `6974c627-dede-4ab8-9c5a-5ef4b1f554a6`, 2026-11-12T06:17:03Z, actor human), no note
- `BPR-2021-home-author-entry`: **Reject** (decision `6f6e8d54-e3f0-4f34-9c4a-b3491e9643f0`, 2026-11-12T06:20:58Z, actor human), the owner: "Seems like a waste of vertical space to have it like this."

Root `/Users/jaeger/local-draft-v001.h8pe0ibf` removed with `freeze_attended_build.py remove` and the host
stopped (2026-11-12). The coordinator: a redesign from mockups comes first;
no new look is filed until then.

## Owner redesign, 2026-11-12: the pull request window and Home 1

Amendment in the [RFC](../rfcs/RFC-BPR-0108-local-pr-drafts.md#owner-amendment-2026-11-12-the-pull-request-window-and-home-1);
[accepted design](../design/local-draft-pr-window-v1/README.md). The draft
page is laid out as mockup A: the title row's modalities (Overview, Review;
Discuss and Threads wait), the bar (candidate pop-up with Refresh and
Discard…, branch into target or, in author state, the branch with ahead and
behind and the comparison, the view picker, Create Draft PR…), Files and
Local Changes at the left, Status, Notes and Tour at the right, the status in
the window's status bar. Home variant 1: Prepare Pull Request… in the Open
row, one 26 px row per draft, no band and no visible title. Courses:
`application_local_draft_desktop_public_path`, `_tour_`, `_publication_` and
the new `application_local_draft_author_desktop_public_path` pass; the window
suites pass at three scales. Native renders (Cocoa, off screen, light and
dark) were made from the author course. Not built: the accepted PR-window
Tour panel bound to a local draft's tour (the Tour drawer tab hosts the local
tour editor), the Status tab's three-step strip (it hosts the publication
area), a capped Home list with Show All, and Address feedback opening a pull
request into author state (RFC-BPR-0122).

## Owner verdicts (attended session 6d00826a4d9c2ee08fe91321c2c1d521, handed back 2026-11-13T03:52:51Z)

Owner words verbatim. The frozen root `/Users/jaeger/local-draft-pr-window-v002.lyqc133b`
(from `be709f8e6c6a`) and host 75022 were removed after hand-back.

- `local-draft-pr-window`: **Reject** (decision `8fe04b44`, 2026-11-13T03:50:35Z, screenshot attached in the session)
> This whole local draft view just looks kind of amateur compared with the PR view, I thought we chose to stick with the PR view and just augment it. This seems like we tried to rebuild it and didn't do a great job.
- `home-1`: **Accept** (decision `753d927e`, 2026-11-13T03:41:14Z, screenshot attached in the session)
> Looks good except there's something weird with selection. I can select both local draft and recently viewed and escape doesnt clear selection of either.
- `view-picker-and-edit`: **Reject** (decision `a4b84680`, 2026-11-13T03:52:47Z, screenshot attached in the session)
> Seems like we have no syntax highlighting. This useless files tab doesn't even update the file in the edit pane.
- `local-changes-commit-push`: **Reject** (decision `2c74ac41`, 2026-11-13T03:49:58Z, screenshot attached in the session)
> I don't know why Local Changes tab doesn't show up untless I go to a drop down and say show local changes. That drop down option seems unnecessrry just have the tab always. I also don't know why we don't have the search tab for find in files.
>
> I actually don't know what this files tab is for, seems just strictly worse than the files tab we already have for PRs. And strictly worse than the Local Changes tab.
> The average user won't need htis information, can hide it behind a disclosure.
- `agent-commit-message`: **Reject** (decision `016d90c7`, 2026-11-13T03:39:45Z, screenshot attached in the session)
> Nib isn't using agent accent color. And I think it belongs next to commit not subject.
>
> This tooltip box feels extra long. Actually severaal tooltip boxes feel super long.

What follows: the separate local-draft page is replaced by the pull request
window itself, with author-state additions only (round "local draft in the PR
window", 2026-11-12). Home 1 is accepted except the selection fault, which the
same round fixes.

## Local draft in the pull request window (2026-11-13)

The owner's rejects of session `6d00826a…` ("I thought we chose to stick with
the PR view and just augment it") are answered by deleting the separate page.
A local draft, and a pull request opened by its author on their worktree (a
draft associated with it), is shown in the window's own review surface:

| Surface | Now |
|---|---|
| Files | The pull request's Files tree, fed the shown candidate's files; Overview's files the same |
| Search | The pull request's Search tab and search host over the candidate (`local_draft_search`) |
| Diff | The pull request's diff viewer (`diff_workbench`), syntax colours by the packaged definitions; a comparison identity from `core::local_presentation_key` |
| Overview | The pull request's Overview page, with an author panel (title, description, publish steps) where a pull request's status stands |
| Drawers | Notes and Tour tabs of the window's tray hold the draft's notes and local tour; Comments waits for the pull request |
| Status bar | The window's status bar: file, candidate, uncommitted and to push |
| Review bar | Candidate pop-up and branch with ↑/↓ where Updates stands; Create Draft PR… where Compose review stands; the epoch control, progress track, Comment and Explain this file wait |
| Author state | Local Changes is always a tab beside Files and Search; the picker's Edit (syntax colours, follows the file chosen in Files, Local Changes or Search); working files behind a disclosure under Files; Stage Change and Unstage Change on the code's menu |

Deleted: `local_draft_view` (the page, its bar, Files list, Not committed list,
drawers and centre) and `local_diff_view`.

Runs (dev, Debug, macOS): `core_local_presentation`,
`application_local_draft_{desktop,author_desktop,publication_desktop,tour_desktop}_public_path`,
`qt_local_draft_window`, `qt_workbench_window_scale_100`,
`qt_composed_github_scale_100`, `application_source_pr_find`,
`application_source_pr_search_scope`, `application_review_cycle_desktop_public_path`,
`application_explain_file_public_path`, `local_changes`,
`application_agent_chat_composition_contract`,
`application_returning_review_latest_public_path`,
`application_review_round_trip_composition_contract` (app pin resealed),
`architecture_boundaries`, `test_network_isolation_manifest`, clang-format 22.

Known gaps: the Tour tab hosts the local tour editor, not the pull request's
Tour panel bound to a local tour; a pull request opened from Home is not yet
put in author state by itself (the author state comes with the draft
associated with it).

## Owner verdicts (attended session 767b92339e278ea303b3836f21426fd3, handed back 2026-11-13T06:41:17Z)

Owner words verbatim; every candidate accepted. The frozen root
`/Users/jaeger/local-draft-in-pr-window-v003.3yt_ouf8` (from `af839e73d89c`)
was removed with `freeze_attended_build.py remove` and host 84895 (its
`tailscale serve` child 84904) stopped with the attended-review `stop` after
hand-back.

- `draft-in-pr-window`: **Accept** (decision `51643c6c`, 2026-11-13T06:33:59Z).
- `agent-commit-message`: **Accept** (decision `235f1314`, 2026-11-13T06:33:28Z).
- `home-selection`: **Accept** (decision `b7424cc4`, 2026-11-13T06:37:31Z).
- `edit-view`: **Accept** (decision `76d9f77e`, screenshot attached in the session)
> Something weird with the underrail here but otherwise seems good.
- `local-changes-commit-push`: **Accept** (decision `162785d5`)
> I think "Local Changes" should just be "Changes"
>
> The folder icons in changes probably make it look better here than they do in the files tab and probably also in overview, maybe we should add them there too.. although they probably need to be styled to match the OS folders since blue is defintely a mac thing.

What follows: [[BPR-2021]] (AC06 now passes) and [[BPR-2062]] are Done, and
[[BPR-2022]] closes RFC-BPR-0108. The notes are follow-up [[BPR-2156]]
(Backlog): the tab named Changes, folder icons in Files and Overview styled
per platform, and the Edit view's underrail. [[BPR-2065]] stays In Progress:
its AC06 (a stopped or timed-out push observed and not repeated; a review
submission completing while a push is in flight) has no course yet.

## The Unpublished mark (owner amendment, 2026-12-07)

[[BPR-2550]] builds the amendment to X02 and AC08's mark: a pull request's
Home row says Unpublished (Draft, unpublished), and offers Open Local
Preparation, only while its associated draft holds something not on GitHub.

| Check | Evidence | Result |
|---|---|---|
| Each unpublished kind and the all-published case | `core_local_draft_publication` (`test_unpublished_kinds`): the owner's case (associated, the pull request's tour published, nothing else) decides nothing and no words; an unpublished tour of the pull request's, a published tour's changes (also with every stop removed), the draft's own tour with no pull request tour kept, an unpublished tour beside another account's published one, a description never published from here or edited after BetterPullReview created the pull request, the author's local comments (a harness's context excluded), and all of them in one sentence | Pass |
| The owner's case on Home | `application_local_draft_desktop_public_path`: a draft associated with `acme/engine#7` is marked with "Not on GitHub yet: 1 local comment."; with the comment removed it is not marked and is kept; a tour saved in the profile's tour store as the pull request's, unpublished, marks it "Not on GitHub yet: a tour of 2 stops."; published (review and stop comments bound, no change since), the row is not marked, the draft is kept and is still the pull request's mark with nothing unpublished | Pass |
| The chip, its words and the menu | `qt_home_list_scale_{100,125,200}` (`test_an_unpublished_mark_says_what`): Draft, unpublished on a GitHub draft, Unpublished otherwise, each drawn whole; the tooltip role and the accessible description say what; an unmarked row has no chip or words; an empty map removes the mark. Open Local Preparation reads the same decision (`workbench_window_github_presentation.cpp`); its menu course was not rerun | Pass, the menu by inspection |

The tour is read from the profile's tour store, where a published tour's
record is the one Publish… writes; the course seeds that record rather than
publishing through GitHub. Commits are not part of the mark.
