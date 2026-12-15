---
schema: "implement-rfc.card.v1"
id: "BPR-2628"
title: "A pull request reread during tour publishing revokes the mutation lease the running publication holds, so its next request is refused locally as unavailable and the tour stops partway with no reason shown"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2628--BPR-2628--88536d9e1d8b.json","amends":"BPR-2265","found_by":"owner, 2026-12-14, build 0.6.0 build.156 Release on macOS, a GitHub Enterprise Server host: a 7-stop compatibility (conversation comment) tour stopped twice, at step 8 of 15 the second time, with 'Step 8, the tour's index comment, was not sent.' Root cause traced from the session log and source","related_cards":["BPR-2265","BPR-2263","BPR-1572","BPR-1378"],"related_rfcs":[]}
acceptance: []
---

# BPR-2628: A reread during tour publishing revokes the running publication's lease

A tour published as conversation comments (the non-atomic compatibility
form, 15 steps for 7 stops) stops partway. The publication itself causes
it: each comment it posts changes the pull request, the app rereads the
pull request, and accepting the reread revokes the mutation lease the
running publication still holds. The next request is refused locally,
before it is sent.

The page showed:

```text
Publishing stopped at step 8 of 15
Step 8, the tour's index comment, was not sent.
7 steps are on GitHub and stay there. 8 steps are not sent.
[Resume] [Check status]
```

No reason is given, and step 8's row shows as not sent rather than failed.

## Observed

The owner, 2026-12-14, on a pull request they authored, on a GitHub
Enterprise Server host. The session log shows two attempts at the same
tour, both under one `tour_attempt`:

**First attempt (11:25–11:26).**

- Stops 1 to 7 were posted (`create_issue_comment`, HTTP 201 each).
- After the seventh, a freshness probe answered `freshness_probe=changed`,
  a reread ran (`refresh_cause=return`), and the snapshot was accepted
  (`epoch.started` and `epoch.succeeded`, then `tour_observe_imports`).
- Less than 1 ms later the publication's next read failed:
  `tour_stage=list_issue_comments failure=unavailable tour_http=0`, then
  `verification` and `terminal`, `tour_state=partial`.

**Second attempt (15:20–15:21).**

- The publish passed `journal_read`, `credential_scope`,
  `list_issue_comments` (200) and `identity_check` (200).
- During the identity check a pull request reread completed and was
  accepted (`github.pull_request.succeeded`, four epochs).
- Verification then succeeded, and `create_issue_comment` for the index
  comment started and failed in the same millisecond:
  `failure=unavailable duration_ms=0 tour_http=0`.
- No `admission` trace was logged between the start and the failure, so
  the transport refused the request before it reached the admission
  callback. Nothing was sent.
- Two further presses of Resume logged `failure=busy` at
  `tour_stage=admission` while a reconcile pass (`tour_stage=recovery`)
  from the first press was still running. It ended `tour_state=partial`.

## Cause

### Every accepted snapshot replaces the lease

Accepting a snapshot calls `renew_review_mutation_transport()`
(`src/application/src/github_window_read_host.cpp`, around line 802). That
revokes the window's review mutation lease and acquires a new one (around
lines 696–720). The lease says what revoking means
(`src/application/include/bpr/application/review_mutation_port.hpp`,
around line 182): "whether this exact accepted-snapshot authority remains
live".

### A running publication keeps the lease it started with

[[BPR-2265]] made each submission, tour and reply factory read the window's
current lease through `application::publication_lease` at every call, so a
new attempt after a reread gets the new lease. A publication already
running does not. `review_submission_session` takes `Lease` when it is
constructed (`src/adapters/github/src/review_submission_session.cpp`,
around line 90) and checks it before every request:

```cpp
if (!Lease || !Lease->active() || !valid(Configuration) || !validate_outbound_review_mutation_request(aWire)) {
	return github_mutation_wire_error{ };
}
```

(`review_submission_session.cpp`, around line 238.) A default
`github_mutation_wire_error` carries `unavailable` with no HTTP status and
`definitely_not_sent`, which is what both attempts logged.

### The tour causes the reread

A tour publication posts or edits one comment per step and takes a few
seconds per step. Each write changes the pull request, so the window's
freshness probe reports a change and rereads it. A multi-step tour is
therefore likely to be revoked by its own writes. A single-request review
submission rarely sees a reread start and finish inside one request.

### The banner has no reason

The workflow builds the stopped banner from `LastFailure`
(`src/app/src/review_submission_workflow.cpp`, around line 1593). The
refusal inside the session does not reach it, so the banner falls back to
"was not sent" and the step row is `not_sent`, not `failed`.

### Why the tests did not catch it

The [[BPR-2265]] courses reread the pull request between attempts, then
publish. No course rereads while a staged tour publication is between
steps.

## Options

These are the directions found so far. None has been chosen.

### A. Keep the lease across a reread that changes no authority

`renew_review_mutation_transport()` keeps the current lease when the new
snapshot has the same application session, profile, profile revision,
host, account and pull request as the one that took it. It revokes when
any of those changes. The running session already rechecks head, target
and identity before every write (`verify_staged`, `identity_check`), and
[[BPR-1572]] already turns a moved pull request into a conflict, so a
reread that changes only comments or timestamps has nothing to revoke.

### B. The running session follows the window's lease

The session reads `publication_lease` before each request, as factories
do since [[BPR-2265]], and accepts the newer lease when its binding (host,
account, target) is unchanged. A changed binding still stops the
publication.

### C. Stop cleanly and say why

Keep the revoke, but have the session report a lease it found revoked as
its own failure (`connection_lease_inactive`). The banner then says the
connection was replaced and offers Resume. This does not stop the tour
from cutting itself off. It only explains it. It is worth doing with A or
B, not instead.

## Chosen

A and C (2026-12-14, the implementing agent under the coordinator's "find
the root cause and fix it"). A removes the cause with the smallest change
of authority: the lease binds only the profile, credential context and
transport, none of which a same-identity reread changes. C names the
reason when a lease is really revoked under a running publication. B is
not needed once A holds.

## Acceptance

- AC1. A staged tour publication completes when pull request rereads are
  accepted between its steps and during one of its reads, with the same
  host, account and head.
- AC2. A reread that changes the account, profile, host or target still
  stops the running publication before its next write, and no write is
  sent on a revoked authority.
- AC3. When a publication stops because its lease was revoked, the banner
  names the reason, and the step's row shows as failed, not as not sent.
- AC4. A course rereads the pull request mid-publication: after a stop's
  `create_issue_comment` and during an `identity_check`, for a
  compatibility tour and for a native review tour.
- AC5. `core-only`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner step

Publish a tour of five or more stops as conversation comments on a pull
request you authored, and confirm it reaches "Published" with one press
and no Resume.

## Out of scope

- Resume presses refused as `busy` while a reconcile pass runs. That is
  expected, but the button could show it is busy.
- Freshness probe or reread policy beyond what the chosen option needs.
