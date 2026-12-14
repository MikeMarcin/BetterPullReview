---
schema: "implement-rfc.card.v1"
id: "BPR-2112"
title: "Publish response, in order"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: ["BPR-2106", "BPR-2066"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC08","AC09"],"milestone_plan":{"id":"address-review-feedback-v1","path":"docs/rfcs/plans/address-review-feedback-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2105--BPR-2114--75fe99c5f481.json","imported_from":"docs/rfcs/assets/address-review-feedback-v1/cards/DRAFT-0008-publish-response-in-order.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The desktop preview fixes the files, commit message, push, replies, resolutions and requests. A changed plan needs another press."}},{"criterion":"AC02","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The response contract and the live course on BPR-Test #221 confirm the hosted head before replies. The refused push sent no replies."}},{"criterion":"AC03","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The author Git contract commits only the included paths, preserving unrelated staged changes. Refused commits stop publication."}},{"criterion":"AC04","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The response and two-window courses cover a failed reply, readback after a lost answer and a retry that cannot duplicate a write."}},{"criterion":"AC05","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The desktop course verifies the requested reviewer, skipped draft and ticked resolutions. Readback reports octo-reviewer."}},{"criterion":"AC06","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The posted items leave Feedback and the held reply remains available. A new reviewer comment reopens the item."}},{"criterion":"AC08","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"command","detail":"The two-window course submits an unrelated review while publication is running. The desktop course preserves the completed steps under the next plan."}},{"criterion":"AC09","outcome":"pass","revision":"0d4b65854c00c7b8c9109bd45ab4533e56f776f9","evidence":{"kind":"observation","detail":"The owner accepted the plan, successful publication and refused push on the three recorded frozen candidates. All fingerprints and revisions matched."}}]
---

# Publish response, in order

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0124](../../rfcs/RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC08`, `AC09`.

The preview as an exact finite plan; push first under RFC-BPR-0114, observation of the hosted head, then replies, ticked resolutions and ticked review requests; the stop on a failed push; resume of only the remainder; read-before-resend after a lost answer; Done items; and RFC-BPR-0099's reporting. The implementation records whether replies reach GitHub singly or as one review. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

A local bare repository and the GitHub fixture cover the order, a refused push, a reply that fails midway and a lost answer. One live course on `MikeMarcin/BPR-Test`: the test account reviews, the owner account pushes a fix and publishes replies, and the course closes what it made. The owner's look (AC09) is an attended review on a frozen build.

## Draft boundary

The implementation, checks and returned decisions are recorded below.
See the
[implementation entrypoint](../../rfcs/assets/address-review-feedback-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. The address-review-feedback-v1 pack (RFC-BPR-0122 to 0124) is not built; no Address feedback control in src. These RFCs do not depend on the Rejected RFC-BPR-0109.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Amendment A8 (owner-confirmed 2026-12-07)

Changed most: the result page is the preview, and the one press makes the commit of the files the workflow's runs changed and the author did not revert, through the author's own Git, before the push; Re-request review is ticked for reviewers who requested changes; held-back replies are not posted (RFC-BPR-0124 AC01, AC03, AC05 and AC09 as amended, P26). Published with the import of [babysit-pr-v1](../../rfcs/assets/babysit-pr-v1.LIVE_IMPORT.md#amendment-a8) and the [plan amendment](../../rfcs/assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07); the workflow on top of it is [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md).

## Implementation (2026-12-11)

Push and post replies lives on Feedback's result page (RFC-BPR-0145's
Changes and replies stage), which is the preview.

- **Core** (`bpr/core/feedback_response.hpp`, `feedback_response_record.hpp`).
  - `plan_feedback_response` builds the exact plan:
    - the commit of the run's files that are still uncommitted, with every
      other uncommitted path named as left out;
    - the push, when there is a commit to make or one GitHub lacks;
    - every unsent reply, held back or not;
    - a box per listed conversation to resolve, none ticked unless the author
      ticks it;
    - a box per reviewer, ticked by default for those whose latest review
      requested changes (`default_rerequest`).
  - `begin_feedback_response` records every step in order: commit, push,
    observe, each reply not held back, each ticked resolution, each ticked
    request.
  - `settle_response_step` stops the response at a failure or a lost answer;
    every later step is then not run.
  - `resume_feedback_response` marks done what a read of GitHub finds done and
    sends only the rest. After a lost answer it refuses until GitHub has been
    read. It refuses when a reply to send was edited since the press.
  - `response_reply_text` adds `Fixed in <commit>.` to a fixed item's reply.
  - `apply_feedback_response` moves an item whose reply was posted into
    `feedback_list::Done` until the reviewer comments again.
  - The record is kept on the draft (`local_draft::FeedbackResponse`). A step
    still running when the draft was written reads back as an unknown
    answer.
- **Commit of exactly these files.** `local_commit_request::Only` asks for a
  commit of exactly the named paths. `decide_commit` refuses a path with no
  change (`not_changed`). The host stages those paths. The author's Git then
  runs `git --literal-pathspecs commit --only -- <paths>` with the author's
  identity, signing and hooks. Whatever else is staged stays staged.
- **Qt** (`workbench_window_feedback_response.cpp`).
  - The response part shows the plan:
    - the commit's subject and description, editable, with its files and
      what is left out;
    - the push;
    - each reply as it will be posted, held-back ones marked;
    - the tick boxes.
  - The press is **Push and post replies**, or **Post replies** when there is
    nothing to commit or push.
  - After the press each step reads waiting, running, done, failed or not
    run, and a stopped response offers **Resume**.
  - The window sends each step through its dispatches and settles it on the
    answer, on its own turn. Nothing blocks the window.
- **Worktree steps.** `local_draft_desktop` maps commit, push and Check Again
  to the worktree's `local_changes_host`. A push is never forced. It is
  decided on a fresh read of GitHub's branch.
- **GitHub steps.** `github_application`'s `window_feedback_response.cpp`
  handles the observe, reply, resolve, request and read steps.
  - **Observe** reads the pull request again until its head is the pushed
    commit, for at most six reads.
  - **Each reply** goes through the existing reply path. The draft's words
    must be the ones the press authorized, plus the commit. The commit's
    reference is added to the draft by an edit. Then come `begin_publish`,
    the commit-reference check, `ReviewMutationHost->publish` with the reply
    bound to its thread, and `complete_publish` or `fail_publish`.
  - **Resolve** and **Request** use the conversation's Resolve and People's
    review request, through the same mutation host.
  - **Read** finds each reply already in its conversation (the author's
    comment with the posted words), each resolved conversation and each
    requested reviewer.

**Singly or as one review:** replies reach GitHub **one by one**, each an
ordinary reply in its conversation (`draft_standing::reply`, "sent on its
own, never in a review"). This is the existing reply path, as RFC-BPR-0124
asks to record.

**Run files, provisional for [[BPR-2574]]:** the files are:

- the last change run's changes that were not reverted;
- every file the fix report names for an item it changed;
- minus any file reverted in the last run;
- intersected with the worktree's uncommitted paths.

BPR-2574 owns the rule that establishes how run files are told apart from the
author's other uncommitted changes.

**Limits:**

- A reply to a review summary is a pull request comment draft. It is not in
  the replies view, so this press does not post it.
- After a lost answer, a reply the read finds on GitHub is marked published
  (`begin_publish`, then `complete_publish`), so it is never sent again.

## Verification (2026-12-11)

These rows pass on branch `worktree-agent-ae050fa6816419806`. They were run on
a6ea41132, and the branch was then rebased onto e59fd0d73, which changes no
C++ (the pins print the same):

- core rows: `core_feedback_response` (new), `core_local_changes` (commit of
  named paths), `core_local_draft`, `core_feedback_items`,
  `core_feedback_workflow` and `core_feedback_result`;
- `application_feedback_response_desktop_public_path` (new) and
  `application_feedback_result_desktop_public_path`;
- `qt_drawer_surfaces_fit_scale_{100,125,200}` (the response part at 280 and
  760 px, with long paths in its tick boxes);
- `architecture_boundaries`, `test_network_isolation_manifest`, and
  `application_review_round_trip_composition_contract` (resealed);
- `verify_test_waits.py`.

`application_feedback_response_desktop_public_path` runs on a real Git
worktree whose branch lives in a local bare repository. That repository
answers GitHub's address. The fixture agent implements the feedback. A
course-held GitHub answers the observe, reply, resolve, request and read
steps. The course covers:

- **AC01.** The page shows the plan: the drafted, editable subject; exactly
  the run's files; `my-notes.txt` named as left out; the replies in the
  replies view's order, the held-back one shown.
- **AC03.** A pre-commit hook refuses the commit, and nothing is committed,
  pushed or posted.
- **AC02.** GitHub's branch moved on, so the commit is made and the push is
  refused. It is never forced, and nothing is posted.
- **AC02.** Resumed, GitHub's head is observed at the commit before the first
  reply.
- **AC03.** The commit holds exactly the run's files. The author's file stays
  uncommitted and unchanged.
- **AC01.** A fixed item's reply ends `Fixed in <commit>.`.
- **AC04.** A refused reply leaves the earlier reply posted and the later
  ones not run. Resume sends only the remainder. After a lost answer, Resume
  reads GitHub first and does not send that reply again. Each reply is
  posted once; the held-back one never.
- **AC05.** Re-request review is ticked by default for the reviewer who
  requested changes. Resolve is unticked until the author ticks it. Both run
  last, in order.
- **AC06.** The posted items are Done and leave the list.
  `core_feedback_response` also covers Done after the reread (the
  conversation ends with the reply) and the reviewer's new comment bringing
  an item back.
- **AC08.** Each step reads waiting, running, done, failed or not run. While
  a reply waits on GitHub, another gesture on the window is answered.
- With nothing to push, the press reads Post replies.

The renders are `feedback-response-*.png` in the course's
`BPR_LOCAL_DRAFT_RENDER_DIR`.

The Qt work loaded `frontend-design:frontend-design` first.

## Implementation (2026-12-11, second round)

The app's GitHub steps are now pressed through by a fixture course, across
two windows, and live on `MikeMarcin/BPR-Test`. Pressing through them found
two defects that stopped a reply on a conversation that is not outdated. Both
are fixed:

- **The application host refused it.** `validate_thread_reply` in
  `review_mutation_application_host.cpp` admitted a thread-bound reply only
  when the thread was written on a commit other than the head ([[BPR-1745]]:
  outdated threads only). Draft replies ([[BPR-2110]]) binds every reply to
  its thread, outdated or not, and so does this card's reply step. A reply
  to a conversation written on the head was refused as `unsupported` before
  GitHub was asked. The host now admits it.
- **The session refused GitHub's answer.** GitHub answers a reply on a
  current conversation on the thread's line, on the head (BPR-Test#220:
  `line` 1, `commit` the head). The session's two checks
  (`reply_observation` and `thread_comment_observation`) required no line
  and the thread's own commit. So the reply was written but read back as not
  ours (`undesignated_target`), and a resume could have sent it again. Both
  checks now accept a line when the commit is the head. An answer with no
  line keeps the thread's own commit. A line on any other commit is still
  never confirmed.

Smaller changes in `window_feedback_response.cpp`:

- **Resolve** asks with the connection's thread capability, as the
  conversation's own Resolve does. It used to pass an unknown capability,
  which is refused before GitHub is asked.
- **Resolved** means resolved as read, or resolved by this window's Resolve
  and confirmed by GitHub since (`resolved_on_github`). A read can land
  before the resolution it follows. Resolve again then answers done without
  asking, and the read before resuming counts it.
- **A reply's draft is settled with retries**
  (`settle_response_draft`). The draft is published, unsent again, or, after a
  lost answer the read found, begun and published. A newer read can take the
  draft store's turn first. The change is then asked again, at most four
  times. Under jitter, a single attempt left a found reply as an unsent
  draft.

**Fixture GitHub.** `ThreadOriginalCommits` gives each recorded thread comment
the commit it was written on, as GitHub does. `stage_reply_refusal` and
`stage_reply_answer_lost` refuse the next reply, or write it and lose the
answer.

**Courses.**

- `--feedback-response-course` (`fixture_feedback_response_course.cpp`,
  row `application_feedback_response_contract`). It presses the window's own
  bound `feedback_response_github`, the dispatch its press calls, over the
  `github-com` fixture. Two replies are drafted as Feedback drafts them.
- `feedback_response_across_windows_public_path_tests.cpp` (row
  `application_feedback_response_across_windows_public_path`) covers AC08
  across windows.
- `tests/scripts/feedback_response_live_course.py` is the live course. It
  drives `cli_reply_live_course --response` and `--response-again`: the
  response's GitHub steps in the press's order through one application
  host, over the app's own gh path.

The tests-on app cannot run its own steps live. Without a fixture it
composes no mutation host, and `verify_live_mutation_isolation.py` keeps the
live provider out of every test binary. So the live course runs the same
host and session the app composes, not the window.

## Verification (2026-12-11, second round)

Branch `worktree-agent-a5fe5a64ff6b2d0c5`.

**`application_feedback_response_contract` passes**
(`FEEDBACK_RESPONSE_EVIDENCE:1111111111`). In order:

- Observe answers done at once for the head GitHub shows. For a head GitHub
  does not show, it reads the pull request again six times, then fails:
  "GitHub does not show the commit pushed; nothing was posted".
- A reply whose words differ from the press's is refused ("the reply changed
  since you pressed"), and GitHub is not asked.
- A refused reply fails with GitHub's refusal. One submission is made and
  nothing is written. The draft is an unsent reply again.
- A reply written but with its answer lost reads unknown. GitHub has it.
- The read before resuming finds that reply in its conversation, and not the
  other one. It marks the draft published and sends nothing.
- The fixed item's reply is posted once, bound to PRRT_fixture_3, and ends
  `Fixed in <head>.`. Its draft is published.
- Resolve resolves PRRT_fixture_1 once. Asked again, it answers done with no
  second resolution.
- Re-request review asks for octo-reviewer once. A login with no review
  fails without asking ("@nobody-reviewed has not reviewed this pull
  request"). Asked again, it answers done and nothing is written: the session
  reads first, and the request is open.
- The last read finds both replies and the resolution. GitHub received
  exactly two replies.

**`application_feedback_response_across_windows_public_path` passes (AC08
across windows).** One profile has two windows.

- The second window opens #18 and offers Approve.
- The first opens #17 and compares review.cpp. Its reply on review.cpp's
  conversation is drafted, and the reply step is sent through the window's
  own dispatch.
- GitHub writes the reply, and the answer is held on #17's window.
- Approve on #18 is then sent once and confirmed while #17's reply step is
  still running (`review-completed-while-publishing=1`).
- Released, the reply step answers done, its draft is no longer unsent, and
  GitHub received one reply and one review.

**Live on `MikeMarcin/BPR-Test` (#221, 2026-12-11), passed.**

- The owner made a branch, a file and the pull request.
- The test account (`MikeMarcinTest`, its token per command, never
  `gh auth switch`) requested changes, with comments on lines 1 and 3.
- The owner pushed a fix to line 3, and the driver read until GitHub's head
  was the pushed commit (2 reads).
- `--response` then ran as the owner:
  - The fixed item's reply, ending `Fixed in <head>.`, was posted on the
    outdated line-3 conversation.
  - The other reply was posted on the current line-1 conversation. Each was
    written once and confirmed, and its journal record is `succeeded` and
    thread-bound.
  - Resolve resolved the first conversation.
  - Re-request review asked for MikeMarcinTest (`written=1`).
- `--response-again`, a new process over the same journal, answered both
  replies from the journal as duplicates. Nothing was written.
- Read back: each reply once, by the owner. The first conversation is
  resolved and the other is not, and MikeMarcinTest is requested.
- The driver closed the pull request and deleted its branch.
- Three earlier runs stopped and cleaned up the same way:
  - #218: wrong tool path.
  - #219: the tool built the old modes' requests before choosing a mode.
  - #220: found the session defect above.
- All four pull requests are closed, and no `bpr-feedback-response-course/`
  branch remains.
- `X-RateLimit-Remaining` went from 4996 to 4953, against a floor of 500.

**Unchanged rows that share the changed paths also pass:**

- `application_feedback_response_desktop_public_path`;
- `application_feedback_result_desktop_public_path`;
- `application_feedback_fix_desktop_public_path`;
- `application_threaded_reply_contract`;
- `application_reply_draft_contract`;
- `application_review_mutation_application_host` (a thread written on the
  head is now admitted by the thread);
- `live_review_mutation_provider` (a current thread's reply answered on its
  line, on the head, is confirmed; one answered on a line of another commit
  is not);
- `live_review_mutation_outdated_reply_recovery`.

**Gates:**

- `architecture_boundaries` and `test_network_isolation_manifest` pass.
- `application_review_round_trip_composition_contract` passes, with the
  production manifest digest resealed and the mutation branch unchanged.
- `verify_test_waits.py` and the clang-format 22 check on the changed files
  pass.

**Hostile, jitter seed 2112.**

- The across-windows row passed under `--jitter-seed 2112 --time-scale 3
  --contend 2`.
- The fixture contract ran out of the fixture rows' fixed 40 s budget under
  jitter. Every step it reached was correct. It reads the pull request about
  a dozen times, so it now has its own 150 s budget. Two real races were
  then found and fixed: the draft settling and the Resolve read above.
  It then passed under `--jitter-seed 2112` (54 s of its 150 s), and the
  rows above passed again unjittered.

## Owner decision (2026-12-12)

Accepted: replies (Push and post replies, and Draft replies) may go to current conversations as well as outdated ones. This loosens BPR-1745's "outdated conversations only" rule. A reply read back on any commit other than the head or the conversation's own is still refused.

## Direct verification on 2026-12-13

[[BPR-2066]] is Done. The earlier missing request on readback was a
fixture defect. The REST fallback now includes the requested reviewer.
The composed course observes exactly `octo-reviewer` after the request
and verifies that a retry writes nothing twice.

A second regression occurred when the next draft was held back. Its
preview replaced the completed steps. The new desktop check failed in
that state. With `8c08dc199`, Last response published keeps the completed
steps below the next preview. Three replies are Done and the held draft
stays out of the write. On refusal the local commit exists, the remote
head is unchanged and no reply, resolution or review request was sent.

The macOS dev checks for core response decisions, the response contract,
the desktop, two windows and architecture boundaries passed. After the
fixture correction, the reviewer and response contracts passed. The
composition gate detected the changed sources. After checking the files
and updating the digest it passed again. The reviewer and response
contracts and the desktop course also passed with jitter seed 2112,
time scale 3 and font stretch 125. I inspected the three result pages
offscreen and used frontend-design:frontend-design for the Qt changes.
The live observations above are from the earlier run.

## AC09 review on 2026-12-13

Each launch starts a fresh disposable worktree and a local bare remote.
The Fixture agent and the desktop course are bound to the frozen build
at `0d4b65854c00c7b8c9109bd45ab4533e56f776f9`. The course SHA-256 is
`0ee2ca23818f0a0399930d24d7fa1c61caefaeb10e3a96c2bdf10ddf563df81d`. The three launcher checks
passed offscreen. Each decision has its own short session. All three
were ready and protected at event 3.

- `feedback-response-plan` in session `2c47ab87c120e6cec24d7a14ad98fde9`
  at `/Users/jaeger/.attended-review-state/bpr-response-20261213.KIJBDmdU/response-plan/state`.
- `feedback-response-published` in session `e629a9306d3517d2bc107e158228a843`
  at `/Users/jaeger/.attended-review-state/bpr-response-20261213.KIJBDmdU/response-published/state`.
- `feedback-response-push-refused` in session `3d5733f357024b7241c6b5251869c532`
  at `/Users/jaeger/.attended-review-state/bpr-response-20261213.KIJBDmdU/response-refused/state`.

## Returned decisions on 2026-12-13

Session `2c47ab87c120e6cec24d7a14ad98fde9` returned through event 6.
The reviewed revision was `0d4b65854c00c7b8c9109bd45ab4533e56f776f9`.

- Accepted `feedback-response-plan` (`4eb9c23b-5b84-4de0-9ad2-590975c7eff1`).

Session `e629a9306d3517d2bc107e158228a843` returned through event 6.
The reviewed revision was `0d4b65854c00c7b8c9109bd45ab4533e56f776f9`.

- Accepted `feedback-response-published` (`30ec66f2-f7f2-4a30-8e39-5091b49d055b`).

Session `3d5733f357024b7241c6b5251869c532` returned through event 6.
The reviewed revision was `0d4b65854c00c7b8c9109bd45ab4533e56f776f9`.

- Accepted `feedback-response-push-refused` (`84157a5c-a6a4-4187-8bee-69f5bcc42301`).

Each decision matched its candidate fingerprint. All three sessions released their resources at event 7. The review hosts stopped and the frozen build was removed.
