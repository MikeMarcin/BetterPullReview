# BetterPullReview Product Contract

Private review conversations are local profile state. In the workbench's
**Private history** panel, the reviewer can inspect immutable revisions and
actor qualifications, select exact sources, and compose a local draft. Publishing
is a separate action through the existing review editor. Local deletion does
not remove GitHub comments. The [operator workflow](../ux/private-review-workflow.md)
explains stale anchors, provenance, split targets, and public-body behavior;
the [RFC-BPR-0023 ledger](../verification/RFC-BPR-0023.md) records the remaining
designated live-publication acceptance gap.

Review Cycles ([RFC-BPR-0053 through RFC-BPR-0061](../rfcs/RFC-BPR-0053-review-cycles-domain-and-local-authority.md)),
a local workbench for reviewing a folder, file or checkout over repeated
rounds with the `bpr cycle` terminal, were retired on 2026-11-20 by owner
decision ([[BPR-2308]]) in favour of local PR drafts (RFC-BPR-0108). Cycle
records an earlier version stored stay in the profile untouched and are no
longer read; nothing in the product opens, shows or exports them.

## Definition

BetterPullReview is an alternative native client for reviewing code contained in GitHub pull requests, and for preparing one's own pull request locally as a local PR draft. It is not a replacement pull-request server, a second collaborative review database, a merge client, or an IDE.

## Authority model

| State class | Authority | Examples |
|---|---|---|
| Shared collaborative state | GitHub pull request | Commits, files, comments, replies, reviews, approvals, requested changes, thread resolution, checks |
| Private retained revision history | Local BetterPullReview Git cache and epoch catalog | Exact base/head objects that BetterPullReview observed, epoch identity and cause, availability, and current-viewer review associations |
| Provider-evidenced update history | GitHub timeline, reconciled in the local epoch catalog | Portable force-push occurrence identity and event time; explicit incomplete or ambiguous history when the read or association lacks evidence |
| Private workflow state | Local BetterPullReview ledger | Read receipts, acceptance receipts, observer rules, Local comments (once private notes; RFC-BPR-0127), local defect classification, AI drafts |
| Derived state | Recomputed from GitHub plus private retained/local state | Selected retained comparison, changed since my review, unread conversation, needs verification, next actionable item |

When local and GitHub state disagree about a shared fact, GitHub wins. A
retained epoch is an immutable private record of a revision BetterPullReview
actually observed, not a claim that the revision is still GitHub's current
head. A force-pushed observed head may therefore remain comparable, while
history that was never observed is never invented.
An evidenced force-push occurrence can appear in the update line without a
retained comparison. Its provider event and head identify the update across
catalogs; the catalogue-local epoch id and ordinal identify retained material
only. A missing original historical base remains unknown. Until cached
historical material is durably imported, that occurrence remains visible with
comparison unavailable, so the line does not promise that every node can move
a comparison handle.

## Public preview

Public preview is a credential-free reading mode for public GitHub.com pull
requests on macOS, Windows and Linux. GHES is refused before an anonymous
request is constructed. Activation sends nothing;
opening or refreshing a target performs bounded REST reads and public Git smart
HTTP for exact selected-file comparisons.

Inline REST comments and their reply groups are observable; GraphQL review
threads and resolution, viewer identity, viewed-file state, account-relative
review associations, triage, and publishing are unavailable. An unobserved
conversation is distinct from an observed empty one. No default viewer or
false resolution state substitutes for missing authority. Sign in leaves this
mode through identity invalidation before authenticated state can be published.

The server-reported rate budget is visible, exhaustion is terminal for the
current read, and a 404 says private or missing without guessing which. A
read's pagination can cost more than the twelve eligible REST operation kinds; the
live-candidate diagnostic's fifteen-request cap is not a production page limit.

## Credential acquisition

A profile is enrolled by one of two paths, and both end in the same platform
credential vault under the same authority key.

- **A personal access token the operator supplies.** RFC-BPR-0002's path, and
  still first-class: it is offered on every profile, including one the device
  grant has already enrolled.
- **The GitHub device grant.** RFC-BPR-0016's path. The reviewer selects it,
  reads a short user code off the screen, and confirms it in a browser they
  already trust. BetterPullReview asks the reviewer to choose no scope, mint no
  token, and move no secret through a clipboard; the requested permissions are
  compiled in and are the minimum the shipped operation catalog justifies.

Successful device sign-in is remembered across orderly quits; manual-token
sessions remain session-only. Tokens stay in the platform vault. Only exact
binding, device-grant provenance, and lifetime metadata persist in the private
state store. Startup validates the stored authority and authenticated account
before restoring a session, and schedules renewal from the remaining lifetime.
Expired or mismatched material requires sign-in. Sign out removes both token
slots and the resumable binding; manual replacement removes the prior grant.

Selecting the device path always produces a typed answer rather than silence.
The reviewer-visible terminals are authorized, denied, expired, disabled,
unavailable, cancelled, and failed ([[BPR-0277]],
`core_device_authorization`). A failed browser handoff is not one of them: the
code and the address stay on screen and the flow completes wherever the
reviewer finishes it ([[BPR-0280]], [[BPR-0516]],
`application_device_authorization_browser_handoff`).

A GitHub Enterprise Server profile answers `device_flow_unavailable` and sends
nothing. An enterprise instance needs an application registered on that
instance, which is an administrator action BetterPullReview does not perform
and does not require; GHES profiles keep the token path. The refusal is
structural — the device routes are admitted only for the GitHub.com server
contract, so no request exists to send ([[BPR-0278]],
`github_device_authorization_contract`). The end-to-end GHES selection is not
separately exercised today and its ledger row stays open under [[BPR-0285]].

## Application architecture invariant

BetterPullReview is implemented as a deterministic functional core inside an imperative shell containing an application host and a Qt presentation adapter. The governing rule is **The core decides. The host performs. Qt presents.**

- The Qt-free core owns compact interaction state, semantic policy, transitions,
  request identity and stale-result decisions under the [external-determinism contract](deterministic-functional-core-imperative-host-qt-presentation-adapter.md#21-external-determinism).
  Internal timing or layout variation is compatible with that contract;
  application effects and semantic observations remain explicit.
- The host owns GitHub, Git, SQLite, AI processes, clocks, jobs, caches, persistence, cancellation, and lifecycle.
- The Qt adapter owns widgets, actions, models, focus, layout, accessibility, themes, and event translation.
- GitHub, the private retained-revision catalog, and the local workflow ledger remain authorities for their respective state classes; neither a widget nor raw cache topology becomes a competing authority.
- Effects and asynchronous completions cross the boundary as typed requests and events, while Qt receives incremental projections and semantic deltas.

## Interoperability invariants

- Published actions use normal GitHub API primitives under the acting user's identity.
- A GitHub-only collaborator can understand and respond to every published action.
- No BetterPullReview marker, bot, label, status check, hidden HTML metadata, or custom syntax is required.
- GitHub IDs are canonical identities for published comments, threads, and reviews.
- BetterPullReview must tolerate comments, edits, deletions, replies, resolutions, and reviews created by other clients.
- Uninstalling BetterPullReview may lose private workflow state but cannot lose or corrupt shared review history.

## Reading a file when the earlier revision is unavailable

If the selected earlier version cannot be read, Review can still show a
verified later file. The left pane explains how to recover. The later file
uses its original line numbers and has no change marks or change navigation.

A plain comment on this view uses the current PR head and the exact path and
line on screen. GitHub's file patch determines whether the line can take
the comment. If GitHub cannot attach it or its patch is unavailable, the
draft is kept and **Post on file** explicitly posts a comment with a link to
the head line. The partial view never supplies a base anchor or moves a
retained comment.

## Local maintenance and removal

Settings → Storage & privacy provides a local diagnostic preview/export and
explicit diagnostic cleanup/profile purge. Diagnostic export saves only the
exact previewed classified metadata to a new local file, a `.zip` archive
whose one entry is that text; it uploads nothing.
The readable log and external OS crash reports have separate privacy limits.

Help → Diagnostics opens the same profile Settings while signed out. Help also
offers anonymized and identifying export actions directly. Each presents a
frozen preview with Save and Cancel, without requiring Settings navigation. Recording
starts On, Standard and Anonymized. Detail and identity privacy are separate
persistent choices, with an explicit disclosure before Include locally. Off
stops new records and recent context after acknowledgement, preserving existing
files. Clear local diagnostics resets the ring and removes the admitted profile
logs under the logger barrier; it preserves external exports and the profile's
other state. Refused or partial cleanup is visible. This immediate diagnostic
control is distinct from the stopped-profile prepared maintenance below.

Preparing destructive maintenance stops the selected profile and drains its
producers before capturing an exact inventory. Confirmation applies only to
that inventory; cancellation does not resume the profile. Purge deletes known
credential bindings before their metadata and requires recovery after an
irreversible failure. Shared registry/updater state, updater draft recovery,
sibling profiles, exports and documented empty roots/locks remain. Uninstall
removes program files, not all local data or reviews already on GitHub.

The [operator guide](../development/storage-and-diagnostics.md) and
[maintenance contract](release-maintenance.md) distinguish these implemented
controls from pending native vault, crash and full-removal acceptance. The
[corporate security packet](../security/corporate-security-overview.md) describes
the current release posture; no pending platform behavior is promised here.

## GitHub CLI profile milestone

RFC-BPR-0015's amended first read milestone has a qualified macOS fixture
path. Native HTTPS remains the default. The tests-disabled macOS composition
has explicit
CLI read opt-in on the selected GitHub.com or GHES host, with a chosen-account connection question,
observed `/user` identity, pre/post-request account checks and a read-only lease.
It invokes the configured `gh` directly with bounded arguments, input, output
and time; account discovery and API use require `gh` 2.96 or later
(including later majors)
because the account inventory uses `gh auth status --json hosts`
(every account on each host; `--active` only for the default choice).
Older versions are refused before account status runs and the UI requires an
upgrade. BetterPullReview never passes `--show-token`.
This is a version check, not proof of an official executable's provenance.
The r2 trust-boundary amendment permits a bounded exact-repository `gh` Git
operation for objects; `gh` may internally launch Git and its shell credential
helper. Every macOS `gh` launch must run under OS-enforced file-write denial,
with a narrowly owned temporary object-store exception only for the bounded
clone; an unavailable boundary refuses the CLI profile. This covers `gh`'s
possible first-use global configuration migration, which a post-request check
cannot prevent. BetterPullReview must not read the helper's token exchange or
change global authentication. Full Git comparison requires `gh` 2.96 or later
(RFC-BPR-0015's account and API floor) and Git 2.49 or later
(`clone --revision`), not one exact vendor or banner. Before any credentialed
`gh` use, bounded write-denied local `gh api --help`, `gh repo clone --help`
and `gh auth git-credential --help` probes must show the flags and usage the
app invokes, and `git clone -h` must show the required clone options. A failed
check and an unsupported tool reach the comparison as distinct typed reasons.
Capability admission retains actual clone and exact-object validation. Native
qualification evidence remains installation-specific. The 32 MiB per-file
ceiling and supervised 96 MiB/128-entry temporary-store abort threshold
remain; the aggregate threshold is not a hard disk quota. The reviewer's
Fetch the full head after an agent's delta over that limit is the one
exception and the one write to a reviewer's linked clone ([[BPR-2498]],
[[BPR-2499]]; owner, 2026-12-03: "A fetch isn't the same as changing the actual checked out code tree, it's just adding stuff to the .git folder which should be fine"): it adds the
head's objects to the clone's object store under `refs/bpr/pull/<number>/head`
and nothing else, and refuses a busy, shallow or partial clone. For every validated PR shape, a
sparse-capable CLI connection retains the exact base/head commit trees and
loads only the selected file blobs. A small PR does not imply a small repository
history; connections without sparse support keep complete acquisition. A complete
live or historical read requires a repository size within 32 MiB, verified
haves used by upstream negotiation, or a transport that can use the linked clone ([[BPR-2291]], [[BPR-2364]]).
When none is available, the review loads selected objects or reports the
history limit before asking the host. Local
refs reflect the accepted API snapshot, not fresh remote advertisement. A tests-disabled macOS fixture
now renders a full PR diff through the CLI profile; an isolated build with
the process adapter removed from composition visibly refuses the same healthy
fixture. A macOS native read-only probe now verifies one official `gh` HTTPS clone of a
small owner-controlled private repository through `gh auth git-credential`;
`gh` reports a keyring token source and a matching Keychain item exists.
The probe does not bind the precise Security API calls, credential generation,
or concurrent account selection. The private repository name and objects
were not retained. On macOS, the opted-in CLI profile now routes whole-review and
right-side inline-comment publication through the existing mutation admission,
strict exact-account/head/content admission and one-use grants from the ordinary
review/comment gesture, plus
server reconciliation. The acquired credential stays fixed across checks and dispatch; an ambiguous
attempted write is not posted twice. Fixture actions
exercise this path; no live PR was written. Windows and Linux remain
unavailable. Mac qualification is recorded by BPR-0787. RFC-BPR-0014 is now
Auto-Verified, and RFC-BPR-0015 became Auto-Verified on 2026-09-23 through
BPR-0788. The product owner approved the pending review of the CLI
authority and protocol changes made after that qualification. That
approval is an owner decision, not an independent reviewer's report.

Tour Publish is a bounded grouped-confirmation extension: the preview binds one
immutable plan to the exact actor, head, sources, prose and allowed returned-link
slots. Each journaled write consumes its own one-use child grant. Stop or an
identity/draft change revokes remaining authority; restart reconciles read-only
and needs an explicit preview and Resume. Compatibility comments are explicitly
non-atomic, and an optional description edit is a separately named operation.
These Tour operations remain unavailable on an unqualified host/transport.

RFC-BPR-0078's `strict-cli-publication-r2` amendment permits one transient
credential inside the GitHub adapter for each chosen-account operation. The connection
checks its installed `gh` version and four required help topics once. Its lanes
share a successful check while the executable identity is unchanged. Stock
`gh auth token --hostname HOST --user LOGIN` runs under write denial and a private,
token-free configuration; its bounded sensitive output never enters a generic
process result. Missing or inaccessible named credentials share the fixed
`credential_unavailable` refusal before any API or network Git launch. Tool
failure remains distinct, and a possibly transmitted write remains indeterminate.
One immutable owner supplies `GH_TOKEN` or `GH_ENTERPRISE_TOKEN`, selected by
stock-gh hostname classification, to that operation's identity validation, API
calls and gh-owned Git/helper descendants. Subsequent operations acquire afresh;
there is no ambient-account or native-transport fallback. Login and retained
numeric account checks still refuse a misbound credential before a write.

BPR creates no durable credential copy: no token enters arguments, retained
outputs, SQLite, private configuration, object stores, recovery records or a BPR
vault. Owned buffers are overwritten after queued work and descendants drain,
including quarantine. Qt, OS and stock-child copies, swap and crash dumps are
outside precise-erasure claims. Removing the named item after acquisition cannot
replace bytes already held; server revocation may still reject them. Global gh
account/configuration is unchanged. The configured executable, system trust,
redirect behavior and helper processes remain trusted surfaces; private per-call
configuration excludes the owner's ambient socket/configuration settings.
[Strict qualification](../verification/RFC-BPR-0078.md) records native scope and
negative controls. Read opt-in grants no publishing authority. RFC-BPR-0013 keeps a 250-record limit for commits returned by the pull-request
endpoint. A larger reported total is accepted only when that endpoint
returns exactly 250 records ending at the accepted head. The UI names the
reported total and returned count separately; this does not establish that
any particular private pull request can render.

## Review-tour preparation

Authors can prepare and privately save an ordered source tour without AI. A
tour is only its stops ([[BPR-2274]], owner 2026-11-18): it has no Problem or
Solution and no fixed sections. The [operator workflow](../development/review-tours.md)
describes editing, exact source/fallback subjects, cold import, website
conflicts and partial recovery. Publishing a tour posts its stops and never
writes or edits the pull request description; text an earlier build put in a
description stays as GitHub has it. **Draft Description**, beside the
description in Author's Workflow tab ([[BPR-2281]]), drafts or rewrites the
description from the pull request's title, description and change with the
**Description writing** system prompt; it publishes nothing. Its answer is
title-free Markdown (Summary, What changed, How to test) that lands in the
description editor as one undoable edit, to edit and save. The
original title, draft status and other PR-management state have no tour
mutation operation. Production Tour publication is on by the
[owner amendment of 2026-10-09](../issues/40-parked/BPR-1222-qualify-live-github-review-tours.md#owner-amendment-2026-10-09-publication-on-and-files-changed-links);
each publish still needs its typed or dialog confirmation of the exact plan, and
operations the BPR-Test course did not try stay listed as untried there.

An explicit tour writing action may replace one captured local editor span as
one native undo transaction. It grants no publication authority. Outline entries
have no generated bodies and require visible per-stop author completion.

Tour chats receive a versioned BPR guide and coherent source/preparation/proposal
facts on each explicit send. Shared core decisions distinguish confirmed source
bindings from Ready and publication eligibility; Qt and prompt serialization do
not infer confirmation from a destination path. Confirmed author-selected sources
alone do not produce an attention warning. Text and ordering preserve bindings;
new/split/retargeted sources use their actual evidence. Display numbers returned
by an agent resolve through the submitted snapshot's stable stop IDs, with changed
targets refused. No agent flag grants source confirmation, Ready or publication.

## Editing the description

The pull request's author can edit its description (body only) in Overview:
Edit opens the app's Markdown editor in the reader's place, and nothing is
sent until Save ([[BPR-1774]]). Author's Workflow tab holds the same editor
above the checklist, with Draft Description beside it ([[BPR-2280]],
[[BPR-2281]]). A body changed on GitHub since editing began is
never overwritten: the editor says so and offers GitHub's newer text. The
mutation's contract is in the
[provider contract](github-provider-contract.md#normalized-provider-surface).

## Editing my comments

A comment I wrote and published can be edited in place: a review-thread
comment, a pull request comment or a review's overall body
([[BPR-1775]]). Edit is in the post's tools and its body menu in the
conversation views (Pull request, Discuss, File and Review), only on my own
posts in a signed-in session. The reply's frame holds the Markdown editor on
the comment's exact text; nothing is sent until Save. A comment changed on
GitHub since editing began is never overwritten: the editor says so and offers
GitHub's newer text. Blank text is refused; deleting a comment is not offered.

My draft reply appears after the other replies in its thread, with my name,
the full comment body, and its Draft reply state. Edit opens the saved text
in the reply editor. The platform's Undo and Redo affect typing and editing.
Loading the draft and saving edits leave that history alone ([[BPR-2174]]).

## Requesting reviewers

People in Overview's Status drawer has Request review in a signed-in session
whose connection can request reviewers ([[BPR-1804]]). It opens a people
search: the people already on the review first (a request open or a review
in, [[BPR-2601]]), then GitHub's suggested reviewers, then everyone GitHub lets
be asked on the repository, narrowed as the query is typed. Each person shows
whether they are requested, have reviewed, or neither; the author is never
listed. Choosing someone already requested says so and sends nothing.
Choosing someone who has reviewed says so, sends nothing, and offers Request
re-review beside the picker's line; only that button asks them again.
Choosing anyone else asks GitHub once, and the picker
says what GitHub answered, including when GitHub did not add someone who
cannot review the repository. People then shows the request through the
ordinary read. Up and Down move through the people from the search field,
Return chooses and Escape closes. The mutation's contract is in the
[provider contract](github-provider-contract.md#normalized-provider-surface).

To search for a team, type the repository owner and a slash, then the
team's name or slug ([[BPR-2543]]). A leading @ is optional. A team appears
as organization/slug with a group avatar. Searching for people and showing
an existing team request need no organization directory lookup. If GitHub
reports insufficient scope for that lookup, the picker explains which
access to check.

A person's or team's open request in People offers Remove review request
in its context menu ([[BPR-1809]], [[BPR-2543]]). Focus the row with Tab
and press Delete for the same action. The picker offers it on requested
rows too. People marks the request as removing until GitHub answers.
A refusal or unconfirmed change restores the row with an explanation
beside it or in the open picker. The app sends no withdrawal if GitHub
already shows the request gone.

## Publishing a draft

A draft pull request says so wherever its name is shown: a grey Draft chip
after the name in the title row and before the title in Overview, and Home's
row chip ([[BPR-1852]]). For the pull request's author, in a signed-in
session whose connection can change it, **Ready for review** ends Overview's
title line, and Pull Request > Mark Ready for Review does the same; once it is
ready, People has **Convert to draft** (Pull Request > Convert to Draft).
Pressing one asks GitHub once: the chips change at once and GitHub's answer
confirms them, without a re-read of the pull request, and a refusal puts them
back with the reason in the defect ink. Nothing is offered on a closed or merged pull request, or to anyone
but the author. The mutation's contract is in the
[provider contract](github-provider-contract.md#normalized-provider-surface).

## A worktree for my pull request

A pull request read from GitHub (github.com or a GHES host) that the viewer
opened has, in Author's Workflow tab, a row for its worktree on this
computer ([[BPR-2460]]). The tab says the pull request is on GitHub, by its
number, and never offers to create it: the publish steps are a local draft's.
While no worktree is recorded the row says **Not checked out on this Mac**
and offers two ways:

- **Choose Existing…** asks for a folder where the pull request's branch is
  already checked out. BetterPullReview reads it as it reads any worktree,
  changes nothing in it, and accepts it only when one of its remotes names
  the pull request's head repository (and one its base), it is on the pull
  request's head branch, and its head is the pull request's or ahead of it.
  Any other folder is refused with the one thing that is wrong and what to
  do: choosing fetches and moves nothing. A folder refused because it lacks
  the pull request's head or is behind it offers **Fetch and Update** beside
  the reason ([[BPR-2633]]; owner, 2026-12-15, after a merge made on GitHub:
  "It had no recovery mechanism even though it could offer to run git pull
  for me"). On that press the author's own Git fetches the pull request's
  head (its branch from the head remote, or a fork's `refs/pull/N/head`
  from the base), then fast-forwards the checked-out branch to it with
  `merge --ff-only`, no hook and no autostash, only when no tracked file has
  uncommitted changes, no merge or rebase is in progress and the move is a
  fast-forward; the folder is then judged again and, accepted, becomes the
  worktree. Diverged history, uncommitted changes, an unfinished merge or
  rebase, a failed fetch and a fast-forward Git refuses are each refused by
  name with the branch, index and files as they were; nothing is reset,
  merged into or discarded. The row's tip shows both commands.
- **Set Up a Worktree…** asks for a clone of the repository and where the
  worktree goes (beside the clone unless another folder is named; the folder
  is named for the clone and the pull request's number). The dialog shows the
  exact commands before anything runs. Set Up Worktree then runs them through
  the author's own Git, with their configuration and credentials: one fetch
  per remote of the pull request's head branch and its base branch, with no
  tags and no submodules, and one `git worktree add` on the pull request's
  branch. The clone's hooks do not run for either, nothing is forced, the
  clone stays on its own branch, and a branch of that name the clone already
  has is used only when it is GitHub's or ahead of it, never moved.
  BetterPullReview does not clone a repository: it needs a clone.

An accepted folder becomes the pull request's worktree: its local draft is
associated with the pull request, targets the pull request's base, and the
window shows it in Author. Opening the pull request again offers **Open
Worktree** instead. Setting a worktree up is available where the author's
own Git runs: macOS, Linux and, since [[BPR-2603]], Windows.

A pull request on GitHub is never called a local draft, whatever worktree it
has ([[BPR-2684]]; the owner, 2026-12-18: "it is on GitHub already so I don't
understand why it says local draft in my title header"). In its worktree the
title row names the pull request, by repository, number and title, and wears
the Draft chip only while GitHub says it is an open draft. A draft with no
pull request is named by its title and wears a chip saying **Local**, the
Draft chip's own shape, in the same place; its tooltip says it is only on
this computer.

The pull request's per-file progress stays with it there (the owner: "my
accept and read States for each file and controls seem to be completely
missing"). Each file in the worktree's Files wears the pull request's Seen,
Read or Accepted mark for its path, and the review bar keeps Seen, Read and
Accept in Review and in Author, on the pull request itself too. In the
worktree they act on the pull request's file at the path in front. They rest
and say why until the pull request is read, for a file committed here and not
pushed ("This file is not in the pull request on GitHub yet: there is no
review progress to keep for it."), and while the file's progress is being
read. Being scrolled through in a worktree marks nothing read. A local draft
with no pull request keeps no file progress and shows no track.

Author finds the clone the way agent setup does ([[BPR-2510]]): the clone
linked for the agent's review of the repository, otherwise the clones in
Settings' clone folders whose remotes name it. In those clones it looks for a
worktree already on the pull request: one on its head branch, or on a branch
of any local name that tracks it; otherwise one on a branch at the pull
request's head commit. When it finds exactly one, the row says where it is
checked out and offers **Use Found Worktree** in place of a set-up: that one
press uses it, judged as a folder Choose Existing… names is, with no dialog
(owner, 2026-12-08: "it finds my worktree but then it's a bunch of clicks to
use it"). When several qualify the row offers **Use Found Worktree…**, and the
dialog opens on that clone, says how they were found and lists them with
**Use This Worktree**; the author chooses, nothing is chosen for them. **Set Up a
Worktree…** is offered only when no worktree on the pull request is found, so
a second one is never added. The author can still name another clone.

A clone of the base repository serves a pull request from a fork: its branch
is fetched from the base remote as `refs/pull/N/head`, and the new local
branch tracks nothing BetterPullReview guessed. A branch behind or diverged
from GitHub's is still refused and never moved unasked; the refusal names
where it is checked out, and Fetch and Update fast-forwards one that is
behind.

A remembered worktree is checked before it is reopened: if its folder is gone
or it is on another branch, the row says so in plain words and the clones are
looked in again.

### Branch history in a local draft

In the whole-tour chat for a local draft, **History** offers **Merge
target in**, **Squash commits…** and **Rebase onto target** ([[BPR-2070]]).
The draft must describe the checked-out branch at its committed head.
Save or discard editor changes and commit tracked edits first. The
worktree grant is specific to this agent and draft. Squash and Rebase
ask again for this operation when the branch has published commits.
That warning explains why a later Push may refuse the rewritten branch.

The chat records the previous head. The Git report gives a copy button,
identifies an unfinished operation, counts commits and compares content
for a squash, or names files changed on both sides for a merge or rebase.
The agent’s account is separate. Review the result and press **Refresh**
to capture it. A verified identical squash keeps the candidate and its
notes, checks and tour. A changed result creates a new candidate. These
actions never push, reset the branch or offer to revert a commit by
restoring a file.

### Update from target

With the pull request's worktree open, Author's Workflow has an **Update from
<target>** row just before the push row, with **Update with Agent**
([[BPR-2602]], RFC-BPR-0115's owner amendment of 2026-12-09). The press is a
change run in that worktree: after the change-run grant, the selected agent
fetches the target branch through the author's own Git and remotes, merges it
in, resolves conflicts and commits the merge, following Settings → Prompts'
**Update from target**. It never pushes; the row says "Merges <target> here;
you push it". While it runs the row shows **Push when the merge finishes**,
off for each new run and changeable until it ends, where the push will show up,
as GitHub's auto-merge choice does (owner, 2026-12-10: "check box is right
after you start the merge. Where the push will show up... like github
auto-merge option"). When the merge finishes cleanly GitHub's branch is read
again; with the choice off, Author's **Push** is offered and the author
presses it; with it on, BetterPullReview presses that same Push for this run.
Push sends only a fast-forward and never forces: when GitHub's branch moved
meanwhile nothing is pushed and the row says so. A merge that did not finish
(conflicts left, uncommitted files, nothing merged) offers no push. Overview offers no update action. When GitHub reports
a merge conflict, Overview's Status offers **Update from target with agent**
as a shortcut: it brings Author forward on Workflow and starts the same run.
The row and the shortcut are absent where the author's Git is not qualified
(Windows), where the pull request has no worktree of its own yet (Open
Worktree is not offered), and to anyone but the author.

### The Unpublished mark on Home

A pull request whose local draft holds something GitHub does not have says
**Unpublished** in its Home row's chip (**Draft, unpublished** on a GitHub
draft), and its row menu offers **Open Local Preparation**. Both appear only
then (RFC-BPR-0108 X02 as the owner amended it on 2026-12-07, [[BPR-2550]]);
once everything is published the row has neither, and the draft is kept, so
Open Worktree and Address feedback still find it. The core decides from the
draft and the pull request's own tours kept on this computer, on each arrival
at Home:

- **The tour.** The pull request's own tour when one is kept here: not
  published (its stops), or published with changes since (each change). With
  none, the draft's own tour, which waits to be carried onto the pull
  request and published from the tour's tab.
- **The description.** The draft's description when it differs from the body
  BetterPullReview published when it created the pull request, or, for a pull
  request it did not create, whenever the draft has one.
- **Local comments.** The author's own, which are only on this computer.
  Context an authoring harness handed over is not counted.

Commits are the worktree's, not the draft's, and are not part of the mark:
Author's push row says whether they are on GitHub. The chip's tooltip, and the
row's accessible description, name what is unpublished: "Not on GitHub yet: a
tour of 2 stops and 1 local comment."

### Address feedback

A pull request the viewer authored that is **Returned** (a reviewer's change
request stands, or an unresolved review conversation's latest comment is
someone else's) offers **Address feedback** on its Home row (on hover and
focus, and in the row's menu) and at the end of its Overview title line and in
Pull Request > Address Feedback, decided from the same facts
(RFC-BPR-0122, [[BPR-2105]]). Nobody else's pull request offers it. It is an
entry to the Feedback workflow described below. Home's row menu and the
Overview control also offer **Without an Agent**. If the pull request's only
items are failed required checks on the head, Overview offers **Fix the
failure**. Opening Feedback sends nothing to GitHub.

With a local draft already associated with the pull request it opens that
draft in Author with its **Feedback report** in front. With none it opens Author on its
**Workflow** tab and opens no folder chooser by itself ([[BPR-2632]]): the
worktree row and This update offer **Choose Existing…**, **Set Up a
Worktree…** and, when one is found, its use. A folder given there while the
pull request is shown is judged exactly as Choose Existing… judges any; an
accepted folder's draft opens on Feedback, and a refused one leaves the reason
in Author, where another folder can still be given. Showing another pull
request drops the press.

Feedback is a **report in a document tab** ([[BPR-2634]]; the owner,
2026-12-15: "for address feedback I'm finding the drawer super constraining,
I have to scroll forever to get to the bottom, I think it needs to move to a
document tab report style"). The tab is named **Feedback on #N**, stands
where the comparison stands, keeps the reading width of the agent's review
report and follows Text zoom. A window has one. It opens from the
**Feedback** row of Author's Workflow (below), shown only for a draft
associated with a pull request, with **Open Feedback Report**. Beside the
report the drawer holds the report's **Chats**. Showing
code from the report (a cited line, Show lines, a file) opens the file's own
tab in front of the report's, in Author, and the report's tab stays in the
strip ([[BPR-2643]]; the owner, 2026-12-15, rejecting a report that closed
for its code: "It should not close the report it should stay open in
author.").

Author's drawer beside the code is **Workflow** and **Agent**
([[BPR-2653]]; the owner, 2026-12-16: "I'm not sure that the tour drawer tab
or feedback drawer tab justify their existence anymore. Both could just be
opened from a button in workflow I think.", and "in author that is, in
review tour tab is still fine."). It has no Tour tab and no Feedback tab.
Two rows of the Workflow checklist open the two documents and say where
each stands:

- **Review tour**, under Prepare: "Not started", "Draft, 2 stops, 1 to
  accept" or "Published", with **Prepare tour** or **Open tour**, which
  opens the tour's tab.
- **Feedback**, at the head of On GitHub, for a draft associated with a pull
  request: the stage and what is left ("The feedback, 4 to answer", "The
  proposal, 4 to answer, 3 undecided", "Changes and replies, 4 to answer,
  all decided", "Published"), the read's counts in its tooltip, and **Open
  Feedback Report**. While the branch must be recovered before feedback can
  be answered, the row is marked stopped and says how the branch stands and
  what to do under it.

Each document's own chats are in the drawer beside it, as before: **Chats**
beside the Feedback report, **Tour** beside the tour's tab. Review keeps
Comments, Tour and Agent, and a tour is followed there: Start tour, a
tour's link or Open in tour asked for in Author puts the window in Review.
A stop's place pressed in the tour's tab opens its file's tab in Author,
with no follower beside it; the tour's tab stays one press back.

A local draft's file is a **document tab** ([[BPR-2642]]; the owner,
2026-12-15: "If I click open first file it goes to review tab, not author,
and then I have a file open without a document tab"). A window has one such
tab; it names the file the draft shows, and closing it leaves no file open,
with **Open first file** offered as on a pull request. Asking for a draft's
file keeps the mode that reads it: Author stays Author and Review stays
Review, and from Overview or Discuss the file is read in Review. Author's
left drawer has **Files**, **Search** and **This update**, opening on This
update; its Edit view stands where the comparison stands, under the tabs.

The Edit view numbers its file's lines and finds and replaces in it
([[BPR-2672]]; the owner, 2026-12-18: "In Author mode, edit file on disk
doesn't have line numbers. Doesn't have find and replace or just find in
file."). The gutter is a review pane's: the code font, the theme's gutter
colours, and the comparison's marks at its edge. **Find** (Cmd+F, Ctrl+F)
opens the pane's Find bar over the file: a count, every match marked, the
one in front selected, Next and Previous wrapping, Match Case and Whole
Word, Escape to close. **Find and Replace** (Option-Cmd-F; Ctrl+H on Windows
and Linux), or the chevron on the bar, adds the replacement with **Replace**
and **Replace All**; each is one step of the editor's undo, and nothing is
written until Save. A file that cannot be edited can be found in and not
replaced in. Regular expressions are not offered there. Syntax colours
follow edits ([[BPR-2675]]): a line typed in or replaced keeps its colours at
once, and the edited text is classified again once typing pauses.

Author's diff follows its worktree and says when it is not current
([[BPR-2674]]; the owner, 2026-12-18: "I am currently looking at the diff of
a file and it doesn't match what's on GitHub. It matches an earlier commit
and refreshing doesn't seem to update what I'm seeing in the app."). In a
pull request's worktree a file picked in **Files** is compared against the
merge base with the file on disk on the right, the bytes the Edit view
reads, and the draft captures its branch again when the branch's head moves.
A local draft with no pull request keeps its capture until the author's
Refresh. The window's **Refresh** reads the draft's worktree and GitHub's
branch, and coming back to the application reads the worktree.

A diff that is current has nothing over it ([[BPR-2677]]; the owner,
2026-12-18, of the line [[BPR-2674]] stood over every diff to name both
sides by commit: "This is garbage ux"). When the captured diff is behind its
branch, or GitHub has commits the branch lacks, one row stands between the
document tabs and the code: the warning mark, a bold headline with no commit
in it and a second line under it in the secondary ink that names the commits
short, in the words of the card the owner chose ([[BPR-2682]]: "This diff is
behind your branch." over "This diff shows your branch at 05dfd00. It is now
at e688cbf.", and "GitHub has commits your branch does not." over "Your
branch is at bdf0cca. GitHub's is at 24d5ac6."), and one push button,
**Refresh** or **Fetch and Update**, which is greyed while something runs. Diverged
history, a draft that keeps as many captures as it may, and a file with
uncommitted changes a captured diff does not show are said the same way with
no button. Over the Edit view, which shows the file on disk, only what GitHub
has is said. The status line says "Up to date" only when nothing is left to
commit, push, capture or fetch.

The report's tab belongs to **Author** ([[BPR-2639]]; the owner, rejecting
the first look on 2026-12-15: "And why does this feedback document table
follow me out of author into discuss and review? I can't even figure out how
to close it."). Leaving Author for Overview, Review or Discuss takes the tab
out of the strip and the report off the page; returning to Author brings it
back if it was open when Author was left, and a report the author closed
stays closed. A report that stood behind the code when Author was left comes
back behind the code ([[BPR-2643]]). Opening the report
from any mode enters Author. It closes three
ways: the tab's own close control, **Close report** at the end of the
report's title row, and **Close Tab** (Ctrl+W, Cmd+W on macOS). Every
document tab, a file's, an agent report's, Feedback's and the tour's, has
that close control drawn on it at rest, not only under the pointer.

The tour's tab belongs to **Author** too ([[BPR-2644]]; the owner, rejecting
the tour's tab on 2026-12-16: "The tour tab closes but tour tab stays open in
review and discuss when it should be author only.", which corrects
RFC-BPR-0133's "the author who chooses Review with the tab in front keeps the
tab and its chats"). It leaves and returns with the mode by the same rule as
Feedback's report: back if it was open, in front or behind as it was left, at
its place after the code tab it stood after; a tour's tab the author closed
stays closed; opening the tour from any mode enters Author. A reader's
following of a published tour is the drawer's Tour tab in Review and is
unchanged.

The report can be searched and walked ([[BPR-2643]]; the owner, 2026-12-15:
"I wish cmd+f find worked on this page", and "I wish I could jump to next
not decided. Right now it seems I have no way to even know that there is one
that wants my answer still unless I'm looking at it."). **Find** (Cmd+F,
Ctrl+F) finds the words on the report's page with the pane's Find bar: a
count, the match in front marked and scrolled to, Next and Previous wrapping,
Match Case and Whole Word. The counts' row says how many items have no
disposition (**3 undecided**, or **All decided**), and **Next undecided**
(Option-D, Alt+D) goes to the next of them in the report's order, with the
keyboard on its disposition, beginning again at the top after the last. An
agent's proposal does not decide an item; the author's disposition does.

The report says how
the worktree's branch stands to the pull request: **At the pull request's
head** or **Ahead of the pull request**, naming the commits, or, when it is
behind, apart, or lacks the pull request's head, a recovery task naming both
commits. Nothing moves a branch or fetches to make them agree, and opening
changes nothing in the worktree.

Below that, the report lists its **items** ([[BPR-2106]]): one for each
unresolved review conversation whose latest comment is someone else's, one
for each submitted review that requested changes or commented with summary
text, and one for each required check that failed on the head. GitHub cannot
resolve a review itself, so a review whose conversations (each thread holding
a comment it submitted) are all resolved is settled and not listed
([[BPR-2665]]); one with a conversation still open, outdated or not, stays,
and one with no conversation of its own is listed by its summary as before.
Each shows who
raised it and the conversation or summary through the safe Markdown reader.
Conversations whose latest comment is the author's are listed apart as
waiting on the reviewer; resolved ones are only counted. An item is named by
its conversation, review or check, so a refresh keeps it: a conversation
resolved on GitHub leaves the list, and one the author had replied in or
chosen a disposition for that gains someone else's comment is marked **New
reply**. A conversation is placed on the latest candidate only when the lines
its first comment was written on are there unchanged, at the same place or
exactly one other (the local draft's line mapping); **Show lines** then opens
them. Otherwise it says the lines changed, are in more than one place, or that
the file was deleted, and shows the lines as the reviewer saw them. No place
is guessed. GitHub's outdated mark is shown where GitHub gives it. Each item
takes a private **disposition** (Fix, Reply only, Won't change or Already
addressed; a failed check Fix or Not from this change), kept with the draft
like a note: choosing one sends nothing to GitHub.

**Evaluate feedback** (RFC-BPR-0123, [[BPR-2108]]), in the agent accent beside
the counts, asks the chosen agent one read-only question about every item, or
only the items the author selected ([[BPR-2607]]: an item's leading **Select**
box, or a click on its card; the press then says **Evaluate N selected**, and
the selection was for that press): a tool-free run over the captured
candidate, on the draft's own `feedback` conversation, briefed by the built-in prompt `flow.local-draft.feedback-evaluate`
(Settings › Prompts › Flows and Features) and its fixed response rules. The reviewers' and
checks' words go after the question as marked quoted data, JSON strings in one
fenced block, and are kept on no turn; a conversation that instructs the
agent changes neither the question, the prompt, the run's path nor its grant.
For each item the agent proposes a disposition or **Needs your answer**, with
its reason, a plan for Fix and the lines it cites, shown on the item in the
agent's ink as the agent's. A `path:line` or `path:first-last` in the reason or
plan that names a file the candidate changes is a link that opens those lines
of the candidate ([[BPR-2607]]); the link names its place in a list, never an
address. An item asked about and not answered says **Not
evaluated**; a comment after the evaluation is marked on the proposal. No
disposition changes until the author presses **Accept** on an item, or
**Accept all (N)**, which takes the proposal of every item the author has not
decided and keeps a disposition set by hand. The latest evaluation is kept
with the draft and a new one replaces it; Stop ends a run and keeps the last.
The agent resolves nothing, posts nothing and marks nothing Done.

Each item also offers a suggestion ([[BPR-2634]]): the same question about
that item alone. The answer is a proposal on the item, with its reason, and
it joins the evaluation, so every other item keeps what it had. The report
offers one ask for every item (the owner: "Should also be one ask for all"):
one request for the open items that have neither a disposition nor a
suggestion made for their latest comment. Neither changes a disposition:
Accept, Accept all (N) and the disposition menu do. One request runs at a
time and the core names it; an answer for any other request is dropped, an
item the answer leaves out reads Not evaluated, and a run that fails or is
stopped leaves every suggestion as it was.

Where the two asks stand and what they are called is the owner's correction
of 2026-12-15 ([[BPR-2639]]), rejecting the first look: "These feel like the
wrong questions in the wrong place. I would put it as a smaller AI glyph
almost like enhance but different next to the answer dropdown in the top
right corner where it's asking. Ask for all doesn't sound good either. Like
"Address all" in blue maybe. I also don't much see the point of ask again
for all." So an item's ask is a small glyph button (a spark with a tick,
in the agent accent) immediately left of the item's disposition menu, at the
card's top right corner. Its name and tooltip are **Suggest an answer**,
then **Suggest an answer again** once the item was asked about; while the
agent is asked about the item the glyph is a stop square and a press stops
the question. The report's ask is **Address all**, at the right end of the
counts' row, its words and glyph in the agent accent on a wash of it. Its
tooltip says how many items it asks about; while its request runs it reads
**Addressing N items…**. It is shown while some item is left to ask about.
There is no asking every item again: an item's own glyph asks about that
item again. **Accept all (N)** stays in the report's foot: the asks propose
and change nothing, Accept all takes what was proposed, and an author who
wants no run keeps a way to take every proposal at once.

Each item offers **Chat**: the side chat the agent's review report opens on
a finding, about this item (the conversation and its lines, the review's
summary, or the failed check). It is read-only, kept with the pull request
and listed in the drawer beside the report. For a conversation or a review
it can draft a reply, and **Use** puts that with the pull request's unsent
replies. Nothing is sent to GitHub.

Feedback is a workflow of four **stages** (RFC-BPR-0145, [[BPR-2571]]): The
feedback, The proposal, Changes and replies, Published. A strip at the top
marks the current one and holds its decision. The core decides the stage
from what exists: changes not pushed or draft replies not sent put it at
Changes and replies; otherwise an evaluation current for some item at The
proposal; otherwise The feedback. It is not a mode. At The feedback the
decision is **Address feedback** (**Fix the failure** when the only items are
failed required checks): with no current evaluation and an agent set up it
starts Evaluate feedback and is drawn in the agent accent; its menu's
**Without an Agent**, or no agent, opens the items and starts nothing. A press
from Home, the pull request's header or Pull Request › Address Feedback is
decided the same way once the items are read; Pull Request › Address Feedback
Without an Agent never starts one. An evaluation prepared beforehand is
current, so the press opens on the proposal. The proposal's only stage
buttons are **Implement** and **Iterate…**. Whether Implement can be pressed
is the core's decision (`core::decide_feedback_implement`, [[BPR-2683]]):
whenever it cannot, a line over its row says why and what to do, names the
items in the way and offers the one action that mends it (**Go to the
first**, or **Fetch and Update**); a reason is never left in a tooltip alone.
With nothing to fix, Implement drafts the replies, and a capture that is
behind the worktree does not hold a feedback fix. An item proposed Needs your
answer has a one-line place to answer, kept with the evaluation: Return keeps
the answer, and the report stays where it was read with the keyboard in the
field. Iterate… opens a
one-line field under the strip, never a dialog; clicking an item's card (or
Space on it) makes the words about the selected items. Return sends them as a
further read-only turn of the evaluation's conversation: my words are the
question, and the last proposal, my earlier words and answers and the
dispositions I set go as quoted data with the reviewers'. The revision
replaces the proposal, marks **Changed** where it differs from the round
before, and leaves every disposition as it was.

### Publishing the response

On **Changes and replies**, [[BPR-2574]] uses the worktree comparison
from each feedback run to list the files to commit. The agent's account
of which item a file addresses is separate. It cannot add a file to
the commit. The selection follows the draft across rounds on the same
local head. Revert removes a file. A file that the comparison could
not establish as changed stays out.

Without an agent, set a disposition and write the reply as usual.
For a hand-written fix, choose the files to include and write the commit
subject. Every file starts unchecked. A staged rename includes its old
path. A selected file whose contents changed after the preview requires
a new press. Other staged work remains staged.

**Push and post replies** runs the author's Git, including its hooks.
The one-time Git permission in RFC-BPR-0114 still applies to a new
draft. With permissions already given and a current evaluation on an
associated draft, the three presses are **Address feedback** on Home,
**Implement**, then **Push and post replies**. With nothing to push the
last button reads **Post replies**. When pushing, the app first observes
the new head on GitHub before sending any replies, resolutions or review
requests. The record of each step lets Resume skip confirmed writes.

### The replies view

Every unsent draft reply of the pull request is read together on one
**Replies** sheet over the window (RFC-BPR-0145 AC07, [[BPR-2573]]; the
owner's design-round choice B). It opens from Feedback's **Replies** and from
the Overview's title line (**3 replies**), on a pull request the viewer
authored or one they review. Each reply shows who raised the conversation, its
file and line, the comment it answers (the latest that is not the viewer's),
the code that comment is on from the file's patch, and, on the viewer's own
pull request, the item's disposition; beneath, the draft, editable where it
stands. The code wears the comparison's syntax colours, code font and gutter,
classified by the same highlighter by the file's path, with the commented
line marked; a file no definition reads is in plain ink. The sheet is as long
as its replies, up to the window's height. **Hold back** keeps a reply a draft that is not sent with the rest
(kept with the draft, so it survives a restart) and **Send with the rest**
lets it go; **Discard** asks once and deletes it. The sheet is a presentation
of the draft roster, not a second store. An edit is saved when the keyboard
leaves the reply; Tab walks each reply's words, Hold back and Discard in
order (where the platform tabs to every control; otherwise the words); Escape
or Done closes the sheet. Nothing here is sent to GitHub, and no reply needs a
press of its own to be sent.

## Discuss: one page for the conversation (RFC-BPR-0146)

The window's modes are Overview ⌘1, Review ⌘2 and Discuss ⌘3, and Author ⌘4
on my own pull request or local draft. A pull request, my own included, opens
in the mode Settings › Review's "A pull request opens in" names (Overview by
default); loading or reading it again never switches to Author by itself, and
the setting's Author choice opens my own pull request in Author and anyone
else's on Overview ([[BPR-2689]]). A local draft has Discuss once its
pull request exists and the window has read that pull request's conversation,
as Address feedback leaves it; until then Discuss's segment and ⌘3 are
disabled and say why ([[BPR-2652]]). Discuss is the one page for the whole
pull request's conversation, with two layouts of the same conversations:
**Tree**, one line per post on rails, grouped by file (the page that was
Threads), and **Cards**, each thread a card that reads and answers in place.
One bar serves both, the same widget in either layout: Find a thread, the
quick filters the reviewer chose in Settings, a Filters menu holding every
filter, a pill for each filter on and not quick, Clear filters, the counts,
Collapse all, Expand all and the Tree | Cards switch. Every filter means the
same in both layouts, and both list the same conversations, save the runs of
bot comments Cards folds under Hide bots. ⌘J switches the layout in Discuss
and opens Tree from Overview or Review; ⌘F finds a thread while Discuss
shows. The layout and Discuss's filters are remembered for the profile and
taken when a window opens a pull request; the quick filters are a profile
setting every open window follows. Nothing here reaches GitHub beyond what
Reply, Quote, Resolve and the composer already send. The
[workbench specification](../ux/workbench-specification.md) holds the
detail.

## Explicit non-goals

- Creating, changing PR metadata other than the explicitly previewed description body, review requests chosen in People and the author's draft state, merging, closing, or rebasing pull requests.
  Updating a babysat pull request's branch with a merge of its base, under the
  conditions and limits of [RFC-BPR-0139](../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md),
  is the one exception; merging, closing and rebasing remain non-goals. It
  happens without a press only where the owner turned Merge the base in on
  for that pull request (owner, 2026-12-07). A GitHub write otherwise is an
  explicit gesture under a one-shot user grant bound to the accepted pull
  request and the acting account; babysitting's acts use a second kind, the
  babysitting grant, given by turning one act on and bound to one pull
  request, one account and that act. The review-mutation host refuses every
  operation presented under it.
- Replacing GitHub notifications for all repository activity.
- Running builds, tests, repository scripts, hooks, filters, or arbitrary code.
- Maintaining a hosted BetterPullReview account or synchronization service.
- Requiring repository administrators to install a GitHub App.
- Automatically publishing AI output or automatically changing review disposition.

## Architectural acceptance tests

1. **Uninstall test:** the review remains fully usable in GitHub after BetterPullReview is removed.
2. **GitHub-only collaborator test:** a non-user can understand and continue every published thread.
3. **Mixed-client test:** a thread can be created, replied to, resolved, reopened, and edited across multiple clients.
4. **Database-loss test:** deleting the local database loses no shared review content.
5. **Identity test:** published actions appear under the actual user identity.
6. **Server-truth test:** refresh corrects local shared-state disagreement in favor of GitHub.
7. **No-adoption test:** BetterPullReview remains valuable when only one participant uses it.

## Source-line comments

A reviewer selects one current/right source line in a text file already changed
by the pull request and uses the ordinary draft and Publish action. The exact
head, changed-file membership, retained path/blob/line and acting identity are
revalidated before the write. Painted diff geometry supplies no server capability.

The semantic source anchor is distinct from GitHub's remote LINE or FILE subject.
An ordinary file review comment can carry a visible immutable code permalink
followed by the reviewer's byte-preserved prose. Its valid link reconstructs
placement from GitHub after local database loss; removing or invalidating that
link restores honest file-level placement. GitHub IDs and server edits remain
authoritative. The comment and visible link survive uninstall without a private
service or hidden marker. The designated GitHub-only collaborator course is
accepted and its external reply was read by the signed app at the same source
line. Actual desktop uninstall remains unobserved, separately from the passing
reconstruction fixtures.

The [review round-trip contract](review-round-trip.md#semantic-source-line-publication-policy-rfc-bpr-0022)
owns representation selection and recovery. Native writes are attempted under
unknown capability. The owner-approved classifier2 contract admits only the designated PR2, exact
base/head, actor and profile2 with revalidated immutable source and recorded
provider-patch proof. All other scopes remain unknown; generic422 cannot enable
fallback. Earlier unresolved attempts remain GET-only.
The [RFC-0022 ledger](../verification/RFC-BPR-0022.md) records this limitation
and the GitHub.com-only owner amendment; native GHES is unobserved.

## Remembered CLI connection contract (RFC-BPR-0071)

The implementation remembers a successful explicitly chosen CLI connection per BPR profile and canonical server, together with observed numeric identity, stable connection identity/revision and selected order. Read trust explains reuse until sign out or replacement. Durable metadata carries no token, live lease or publication grant. Startup and exact-host navigation may validate only that saved host/login, with current checks and an exact numeric-account comparison before private content. No inventory or fallback authority is permitted. Sign out disables reuse including older device resume; Forget removes the choice. Failed replacement preserves the old choice. Save failures are session-only, disable failures are reported, and unreadable/malformed/newer metadata cannot authorize CLI execution. Manual tokens remain session-only. The [RFC-BPR-0071 qualification ledger](../verification/RFC-BPR-0071.md) binds composed macOS restart and refusal evidence to the implemented source; native package and vault qualification retain their existing scope.

## Insights (RFC-BPR-0086)

A profile’s Insights window reports local observations without spending GitHub
budget or starting Git work. Its fixed content size survives tab, range and
snapshot changes. The first milestone supplies storage accounting and explicit
empty states for subsequent statistics views. The [Insights contract](../ux/insights.md)
records commands, measurement scope, budgets and profile data lifetime.

Conversational Agent-tab and per-agent tour chats retain native session metadata
and verified private workspaces across normal reopen. New session keeps history;
Reset tour detaches its chats and Undo restores their associations. These actions
are separate from accepted tour text, source confirmation, Ready, publication and
profile purge. Explicit Transcript replay creates a linked generation from saved
answered prose, with visible omissions and no prior tool/filesystem state. Every conversation for the same exact PR authority and base/head uses one shared
private file/Git workspace, including different agents, tour stops, New session and
replay. Native handles and conversational memory remain separate. One BPR turn
uses that tree at a time; a competing turn refuses as busy. Changed source
bindings retain separate trees, and conflicting legacy trees are preserved with
an explicit New session path to the shared tree. Unsupported backends use a labelled
empty replay generation when starting fresh. Failed saves,
uncertain sends and unsafe storage admission remain visible and preserve existing
ownership. [RFC-BPR-0096 qualification](../verification/RFC-BPR-0096.md) scopes the
actual installed versions, permissions, retention limits and remaining gaps.

[[BPR-2101]] adds three optional cleanup events for agent files. A saved
merge, closure without a merge or explicit removal from Home may retire
idle files of that exact pull request. Each option starts off. The app
preserves files for active turns, pending proposals and workspaces with
local changes or uncertain ownership. A conversation retired this way
keeps its transcript and loses native continuation. New session is
available. The [Insights and Settings contract](../ux/insights.md)
records the limits and the treatment of incomplete observations.
