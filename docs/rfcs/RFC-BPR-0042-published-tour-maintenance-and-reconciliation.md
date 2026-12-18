---
id: "RFC-BPR-0042"
title: "Published Tour Maintenance and Reconciliation"
status: "Auto-Verified"
area: "BPR"
milestone: "Review tours"
depends_on: ["RFC-BPR-0029", "RFC-BPR-0041"]
pack_version: "review-tour-v1"
metadata: {"milestone_plan":{"id":"bpr-review-tour-v1","path":"docs/rfcs/plans/bpr-review-tour-v1/milestone-plan.json"}}
---

# RFC-BPR-0042: Published Tour Maintenance and Reconciliation

## Decision

Publication does not freeze a tour. Authors can reopen the current GitHub PR, change Problem/Solution, insert or reorder stops, revise their explanations, and publish explicit updates while preserving existing comment identities and discussions. This is required manual functionality, not an AI extension.

The canonical shared state is what GitHub currently reports. Local drafts and remote editing baselines do not override website edits. The index defines route membership/order across publication batches. Private preparation history and reading progress are not reconstructed as facts from published prose.

## Reopen and refresh

Read the selected root, its ordered destinations, raw bodies and PR description through RFC-BPR-0040. Distinguish Loading, Complete, Partial, Unavailable, Deleted and Conflict. A missing item in a failed or incomplete read is not deleted. Network failure leaves the last observed text available, visibly stale.

For each editable object use three values: last observed remote baseline B, local draft L, and refreshed remote R. If L equals B, accept R into the observed/draft view without a write. If R equals B, keep L as the local proposed edit. If both changed, attempt only an explicitly supported nonoverlapping span merge; otherwise present B/L/R and preserve all versions until the author resolves the conflict. Do not invoke AI to select a winner.

A merge preserves byte-exact unrelated Markdown. Section mapping is checked again after website changes; a stale source offset cannot overwrite a different section. The root index's non-tour prose and each stop's narrative are not collateral damage from refreshing derived navigation. Multiple windows serialize by draft generation and remote entity version; account/profile replacement invalidates pending reads, AI results and publication intents.

A fresh installation can recover the published tour by normal GitHub data alone. It cannot recover discarded drafts, private rationale notes, AI model identity, original prompt text, author-visit receipts, or a deleted root that GitHub no longer exposes. Missing provenance is Unknown, not inferred from writing style. Provide explicit manual index selection/reconstruction from currently available comments without falsely claiming lost historical order was recovered.

## Edit semantics

| Operation | Required behavior |
|---|---|
| Reorder | Preserve remote comments and replies. Publish a revised index and affected human-readable ordinals/navigation. Do not reorder GitHub's timeline. |
| Insert | Create new comments in a fresh pending batch when supported, then join their actual URLs into the existing root index. The route may span several submitted reviews. |
| Revise | Edit only the owned root comment's body, not replies. If meaning changes after discussion, make the correction visible rather than rewriting history deceptively. |
| Remove from tour | Remove membership/navigation; leave the published comment and discussion intact. An optional ordinary note may explain retirement. Deleting shared content is a separate explicitly destructive action, not needed for this feature. |
| Retarget | Preserve original source binding and discussion. If the remote subject cannot be changed, create a replacement comment at the intended destination, link old/new visibly, and update the index. Never relabel the old thread as if it originally referred to the new code. |
| Split/merge published stops | Compose new local candidates; publish replacements and update membership. Do not merge unrelated GitHub threads or erase replies. |

BPR should not automatically change or remove third-party tour links, permissions, thread resolution, viewed-file state or review disposition. Imported tour roots with unsupported ownership are read-only; the author can prepare their own new route without impersonating the original author.

## Update publication order and honesty

Updates are a resumable multi-operation plan, not atomic. Freeze the intended route/content changes, compute the minimal set of affected objects, and preview those changes. Reuse RFC-BPR-0041's durable per-step journal and actor/head observations. Do not issue no-op updates, patch every comment merely because one stop moved, or recreate existing comments to get a new order.

For insertion, publish new destinations first, then revise affected existing navigation, then update the root index after the destinations exist. For pure reorder, patch affected visible ordinals/footers and publish the new index last. During the sequence some derived navigation may be temporarily stale; the original root remains the authoritative route until its update. BPR must expose progress/partial state and retain old/desired plans. There is no way to make distributed website rendering of all comment edits instantaneously consistent through these separate endpoints.

Keep a valid Tour overview link in every stop throughout the update. It is the website recovery path during a partially completed reorder. Avoid deleting the old destination during replacement. If the root update fails after new comments exist, report the precise partial result and resume from those identities rather than recreating them.

Substantive text changes may use a short visible correction/update note when existing replies would otherwise become misleading. Do not automatically append verbose changelogs to every comment; preserve authors' deliberate wording and ordinary edit history semantics. Do not promise access to a complete version history the provider does not supply.

PR-description edits are narrow body-only operations. Read just before writing, map/merge the requested sections, retain the baseline and proposed complete body, then reconcile the result. Do not invent ETag/If-Match or expected-body compare-and-swap support for a write endpoint that does not document it. Without an evidenced conditional write, disclose the residual concurrent-writer race; local preflight and post-read detection reduce risk but cannot eliminate it. Detected conflict preserves the author's proposed text and never triggers an automatic restoration that might overwrite a newer edit.

## Mixed representation amendment — 2026-11-09

Owner mandate `tour-destination-repairs-r1` ([[BPR-1979]]) extends the same
published tour identity across native line/file comments and permalink
conversation comments. The original submitted review remains the overview root
for a mixed publication. Preserve each stop's actual remote kind, numeric/node
identity, review association, URL and body baseline; a standalone file comment
has its own association and is never relabeled as a pending member.

Reorder, text edits, retirement and later insertion use the existing minimal
body-update plan. Read both review and conversation collections, match each
object by its own kind and actor, patch only affected navigation/ordinals, then
update the original overview last. Previous/Next links cross representations in
route order. A file subject compares its immutable commit/path as a file,
independently of the selected snippet retained in the draft. Local source edits
cannot retarget its existing remote discussion.

Every creation and edit remains witnessed and resumable. A partial mixed
publication/update keeps confirmed identities of both kinds; read-only restart
reconciles them before an explicit preview/Resume. No repost, automatic rollback
or conversion of a previously published compatibility route is authorized.
Recorded mixed-session and composed editor courses qualify this implementation;
existing live-server/native follow-ups retain their original evidence boundaries.

## Revision awareness

A tour is authored against an exact comparison/head. Keep original source identity separate from a mapping onto a later revision. Mapping outcomes include Exact original, Moved with unchanged material, Changed material, Ambiguous, Missing and Source unavailable. Symbol/fingerprint heuristics are suggestions, not authority to silently move a public thread.

After head changes, identify potentially affected stops using existing line correspondence and retained epochs. A byte-identical selected snippet does not prove its explanation is still true; callers/contracts elsewhere may have changed. Mark suspected dependencies or changed context for attention. The author must deliberately reaffirm or revise a stop before publishing new claims against the new revision. Do not rewrite existing published comments merely because GitHub marks them outdated.

Returning reviewers can see locally evidenced changes since their last observed tour version: new/removed/reordered stops, changed text, changed source bindings, or unknown history. This is optional enhanced navigation over normal shared comments. It must not invent what a reviewer saw on another machine, imply unchanged means correct, or auto-mark changed stops read. Missing local history produces “No prior local tour version,” not “Nothing changed.”

## Stop acceptance amendment (RFC-BPR-0106), 2026-11-10

[RFC-BPR-0106](RFC-BPR-0106-a-tour-stop-shows-its-code-and-is-accepted-like-a-file.md) amends Revision awareness: the author's deliberate reaffirmation
is the stop's **Accept**, and a stop needs it again only when its material
changed. The application records what the author accepted (the stop's text,
its destination, and the code at its lines and at each reference its text
makes, at the head then) and compares that code with each new head. A stop
whose ranges are byte-identical there stays Accepted; one whose lines or
referenced lines changed or can no longer be found, or that moved, is
Changed since accepted; text the author did not accept is Not accepted yet.
Publication and update publication require every stop Accepted
([[BPR-2014]]). Acceptance is local and private; nothing of it is published,
and source mapping, repair and what GitHub receives are unchanged.

## After the pull request moves, 2026-12-18 ([[BPR-2676]])

The owner, 2026-12-18, after a published tour could not be updated once its
pull request had moved, and a tour drafted anew over it stopped at "Step 1,
Stops 1 to 7, added in a pending review, got an answer that could not be
checked": "it seems like it posted it as a single review but then was trying
to update non-atomic."

- **What an update is.** A first publication and an update send their new
  stops the same way: one pending review holding every new line comment,
  submitted once. An update then has what a first publication has not:
  comments already on GitHub. Those are separate writes GitHub offers no
  transaction for, in the order above (new destinations, then the earlier
  comments' navigation, then the tour's own comment last), each recorded in
  the journal before it is sent and read back after, so a stopped update
  resumes from what is there and repeats nothing.
- **What happens to the earlier tour** is the core's decision
  (`plan_tour_update`, `render_tour_update`), unchanged and stated here.
  No published comment is deleted, minimised or resolved by an update. A
  stop published again on other lines keeps its earlier comment, which gains
  "Continued at replacement stop. The original discussion remains here."
  with a link to the new comment; the new comment says "Replaces original
  discussion." with a link back. A stop
  removed from the tour keeps its comment and discussion and loses only its
  route links, keeping Tour overview. The tour's own comment is edited last
  and is what makes the new route the tour: until then the earlier route
  stands whole. A tour whose every stop was removed and written anew is the
  same update: the new stops are one review, and the earlier comments stay.
- **Earlier comments are read where they were written.** After a push GitHub
  moves a review comment to the new head and shifts its line, or leaves it
  outdated with no line (BPR-1538). The update's verification read such a
  comment where the push left it and refused it as no tour comment, before
  any write, with no HTTP status to report: "got an answer that could not
  be checked". Resume and Check status ran the same read and could not
  recover. A comment of a review published before is now held to
  `original_commit_id`, `original_line` and `original_start_line`, which a
  push never changes and which is what the published stop recorded. The
  comments of the review being written are still held to the expected head.
- **A review already pending** on the pull request under the same account is
  found by the first read, before anything is sent: GitHub keeps one pending
  review per person on a pull request, and a tour's new stops are a review.
  The application never adopts that review, and never submits or deletes it
  unasked: it may hold comments the author has not sent.
- **The author is told what to do about it, and can do it here**
  ([[BPR-2680]]). The owner, 2026-12-18, of a banner that said only "You
  have an unsent review on this pull request": "It tells me a problem but not
  how to fix it." The banner now leads with the remedy ("Submit or discard
  your unsent review to publish this tour"), says what the review holds (how
  many comments, whether a summary), why it is in the way, what each choice
  does, and that nothing of the tour was sent. It offers three things:
  **Submit review and publish** posts the review as a comment review, with
  its own summary and no approval or request for changes; **Discard review
  and publish…** asks first, in the application's destructive question,
  quoting the first comments that would be lost and saying it cannot be
  undone; **Open my review on GitHub** stays. After either choice the same
  previewed publication goes on with no further press, and if the tour
  changed meanwhile the section says to preview it again. An empty pending
  review, which GitHub does not take as a submit, is offered Discard only.
  GitHub's node IDs and review numbers are never shown.
- **The write is made for the review the author was shown.** Each attempt
  reads the pull request's reviews first. If the pending review is gone the
  publication simply goes on; if it now holds something else (another
  comment, a summary, a different review) nothing is sent and the banner
  shows it as it is now. A refusal, a lost answer and an unreachable GitHub
  each say what stands, and a lost answer is settled by reading the reviews
  again, so choosing again never submits or deletes twice.
- **A GitHub tour to load is named in words** ("Tour by octo, 7 stops"),
  not by GitHub's node ID of its comment.
- **A stop the agent placed is published as a stop the author placed**
  ([[BPR-2679]]). An accepted fix leaves the stop exactly as Use these lines
  does (the author's choice of lines at the new head, where it was published
  still known), so the update publishes it again by Retarget, with its new
  explanation, and its earlier comment gains "Continued at replacement
  stop". Nothing new is written to GitHub by proposing or accepting a fix;
  only Publish update writes.
- **Checked against GitHub itself.** `tests/end_to_end/tour_update_live_course.py`
  is a hand-run course on the designated test repository: it opens a pull
  request, and after the author has published a tour from a `freeze --live`
  build it pushes a commit that moves, edits and removes the toured lines and
  reads back what GitHub did to the tour's comments; after the author's
  update it checks that the earlier comments stayed and the new ones stand
  on the new lines. It is not a `ctest` row and never runs unattended.
  `tests/end_to_end/tour_leftover_live_course.py` is the same kind of course
  for a review left pending ([[BPR-2680]]): it leaves the author a pending
  review with two comments, has the application discard it or submit it from
  the banner, and reads back that the review is gone or submitted, the tour
  is one further submitted review, and nothing is left pending.

## Persistence and privacy

Persist only bounded local drafts, canonical remote identifiers, relevant body baselines/desired updates and recovery step state under the correct profile/account. Document the extension from metadata-only ledger assumptions and include it in storage/privacy inventories, purge and retention behavior. Shared GitHub comments are never deleted by profile purge or uninstall. BPR local loss cannot damage them; local unsent work may be lost and must not be presented as server-backed.

Recovery of a known pending update is read-first. On restart show what may already have changed remotely, what is confirmed, and what remains unresolved. No remote edit resumes on launch or refresh without an explicit Resume command. Unknown pending reviews or comments edited by another client need reconciliation, not automatic takeover.

## Owner-amended terminal scope — 2026-09-27

Owner amendment `r2-20260927-close-implemented-scope` accepts this RFC's
verified implementation using the named production-port fixtures, real local
storage/process/editor checks and seven exact accepted Mac candidates. The
[r2 mandate](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md) records the
owner instruction, original criteria and transfer of every unmet qualification.
BPR-1222 retains GitHub.com live evidence; BPR-1223 retains GHES evidence;
BPR-1224 retains other native stations; BPR-1225 retains installed-provider/model
evidence; BPR-1226 retains deferred predecessor acceptance. These are standalone
Blocked follow-ups outside this RFC's amended terminal gate.

Auto-Verified records the amended implementation scope. It supplies no live
server, website, other-platform, installed-model or predecessor verdict. Exact
production Tour operations remain unavailable until separately qualified. The
original verification prescriptions below still govern those follow-ups. All
credential, source-identity, publication and no-implicit-effect boundaries remain
normative; no capability is enabled by this documentation amendment.

## Acceptance criteria

- **AC42-01:** Existing GitHub tour content repopulates all editors without AI; website changes are reflected without replacing conflicting local drafts.
- **AC42-02:** Pure reorder preserves remote IDs/replies and only updates affected index/navigation text; a published tour can span several batches.
- **AC42-03:** Insert/remove/retarget/split/merge preserve prior shared discussion and correctly distinguish remote subject immutability from local order.
- **AC42-04:** B/L/R reconciliation preserves non-tour text, handles source-span drift, and reports concurrent update races honestly.
- **AC42-05:** Partial update/restart/ambiguous-write tests reuse confirmed destinations and never silently duplicate or roll back shared comments.
- **AC42-06:** Head changes, historical sources, renamed files and ambiguous mappings produce visible author-attention states without invented reanchoring.
- **AC42-07:** Cold reimport and local-purge courses preserve shared tour usability; unknown provenance/history remains unknown.
- **AC42-08:** Production-port maintenance fixtures preserve the shared route and replies through completed updates, and BPR reader deltas never mutate review status; actual website-only continuation remains explicitly unqualified.

## Verification

Exercise a mixed-client course: publish → reply on website → edit on website → refresh in BPR → reorder and insert → interrupt the update → reopen and reconcile → finish → cold import on an empty local profile. Count individual remote creations, edits and submissions independently. Complete the manual course before the AI milestone; do not let a missing model/provider block it. Each claimed live host/transport needs direct evidence rather than extrapolation from an in-memory fixture.
