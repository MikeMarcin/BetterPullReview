---
schema: "implement-rfc.card.v1"
id: "BPR-1809"
title: "Reviewer request follow-ups: remove a request, team reviewers, re-request from People"
status: "Done"
rfcs: []
depends_on: ["BPR-1804"]
priority: "P3"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1809--BPR-1809--e7083e444896.json","kind":"feature","found_by":"BPR-1804 Not done, 2026-10-28","related_cards":["BPR-1804","BPR-1405","BPR-1589"],"frontend_design":"frontend-design:frontend-design loaded before the Qt surface","milestone_plan":{"id":"bpr-1809-reviewer-removal","path":"docs/rfcs/plans/bpr-1809-reviewer-removal/milestone-plan.json"}}
acceptance: [{"criterion":"RF01 core removal","outcome":"pass","revision":"643fbaa9b4f4fc1565f872f3f4eda6e2156a5dce","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_reviewer_request$'","detail":"test_removing_withdraws_an_open_request_once: remove_reviewer takes the login People or the picker shows as requested, refuses busy and not_requested, names one removal effect; finish says removed, not_requested (GitHub had none) or not_removed (GitHub still lists them); decide_reviewer_removal writes only while the observation lists the person. test_the_overlay_hides_a_removed_request_until_a_read_drops_it: a pending removal is shown marked (also for a request only the overlay showed), hidden once confirmed until a read agrees, and a refused or failed removal shows the confirmed request again. No Qt."}},{"criterion":"RF02 REST removal, both connections and servers","outcome":"pass","revision":"643fbaa9b4f4fc1565f872f3f4eda6e2156a5dce","evidence":{"kind":"command","command":"ctest --preset dev -R '^(github_mutation_contract|gh_cli_transport|native_https_transport_contract|native_https_transport_fixture)$'","detail":"test_reviewer_removal_goes_by_rest_exactly: DELETE /repos/{o}/{r}/pulls/{n}/requested_reviewers (github.com) and /api/v3/... (GHES 3.18) with exactly {\"reviewers\":[login]}, revalidated canonically; the 200 answer is held to the designated pull request (id, node, number, base repository) and malformed or foreign answers are refused. gh: gh api --method DELETE --input - with the body on stdin, never in the arguments; a tampered body never launches. Native: a DELETE that carries the body (sendCustomRequest), checked byte for byte with its JSON content type by the loopback origin in the mutation-review-submission course."}},{"criterion":"RF03 written exactly once, never when no request is open","outcome":"pass","revision":"643fbaa9b4f4fc1565f872f3f4eda6e2156a5dce","evidence":{"kind":"command","command":"ctest --preset dev -R '^(live_review_mutation_provider|application_review_mutation_application_host|live_review_submission_provider)$'","detail":"test_a_review_request_removal_is_observed_then_written_once: observed then one DELETE; no open request sends nothing; a 4xx on either connection is refused_by_server and not read back; an answer naming another pull request is refused; a lost answer is read back once (confirmed when the person is gone, not_confirmed when still listed), never sent twice; the coordinator confirms the target first. Host: the removal needs its own one-shot grant (subject remove:<login>), a login and no user or query."}},{"criterion":"RF04 Qt Remove, keyboard, accessible names, no effects","outcome":"pass","revision":"67a0727005eec3fdf9f768b6cdb6ae3d3a086945","evidence":{"kind":"command","detail":"qt_pull_request_overview_page checks the named menu action, keyboard removal, restored request and explanation after refusal, and no action during a pending removal."}},{"criterion":"RF05 composition course on the public-path fixture","outcome":"pass","revision":"67a0727005eec3fdf9f768b6cdb6ae3d3a086945","evidence":{"kind":"command","detail":"application_reviewer_request_contract drives the named action through the window on both fixture servers. Refusal restores the request. Only the explicit retry writes."}},{"criterion":"RF06 live removal on BPR-Test","outcome":"pass","revision":"643fbaa9b4f4fc1565f872f3f4eda6e2156a5dce","evidence":{"kind":"command","command":"python3 tests/scripts/reviewer_live_course.py --tool BUILD/tests/github_contract/reaction_live_course --work DIR","detail":"2026-12-07, MikeMarcin/BPR-Test, through the shipped review_mutation_session over gh api. #195 (owner's pull request) repeats BPR-1804's course. #196, opened by MikeMarcinTest from its fork (branch bpr-reviewer-removal-20261207-140112, deleted; pull request closed): the owner asked for their own review and GitHub added it (writes=1, requested=1, notice requested); the REST removal withdrew it (writes=1, requested=0, notice removed); removing again wrote nothing. gh then showed no request. X-RateLimit-Remaining stayed above 4989. Card item 4 (a successful added request shown live) is shown here. The native HTTPS connection was not run live (loopback evidence only)."}},{"criterion":"RF07 owner look","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"observation","detail":"The owner accepted people-remove on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card."}}]
---

# BPR-1809: Reviewer request follow-ups: remove a request, team reviewers, re-request from People

## Request

[[BPR-1804]] put Request review in Overview's People section. Its card
lists four things it left out. This card holds them so they are not lost.
Each one can ship as its own slice.

## Before this card

- People requests one person through the core's reviewer picker
  (`bpr/core/reviewer_request.hpp`). The write is the GraphQL
  `RequestReviews` mutation, which observes first and is sent at most once. A
  re-request is the picker's Ask again on a person whose review is in.
- Nothing removes a request. GraphQL has no mutation that removes a review
  request. REST `DELETE /repos/{owner}/{repo}/pulls/{n}/requested_reviewers`
  takes its reviewers in a JSON body. The native HTTPS connection sends a
  delete through `QNetworkAccessManager::deleteResource`
  (`native_https_transport.cpp`), which sends no body.
- The picker lists users only. `ObserveReviewers` reads `suggestedReviewers`
  and `assignableUsers`. A team in `reviewRequests` is not shown as a person.
- People's roster rows are read-only.
- The live course (`tests/scripts/reviewer_live_course.py`, BPR-Test #141)
  never showed a request that GitHub actually added. The owner is
  BPR-Test's only collaborator and authors every pull request, and
  `MikeMarcinTest` is not a collaborator, so GitHub dropped them.

## Scope

1. **Remove a requested reviewer.** An open request in People, or in the
   picker, can be withdrawn. Use REST `DELETE requested_reviewers` with a
   `{"reviewers":[login]}` body on both connections. The native connection
   needs a delete that carries a body (`sendCustomRequest("DELETE", body)`
   or something equivalent). The GitHub CLI connection needs
   `gh api --method DELETE --input -`. The write follows the request's rules:
   observe first, a one-shot grant bound to the exact person, at most one
   send, and a lost answer settled by a single read back. The core decides
   whether a removal is needed, which means a request must be open.
2. **Team reviewers.** The picker lists the teams that can be asked
   (`organization.teams(query:)`) and requests them through `requestReviews`
   `teamIds`. This needs the `read:org` scope and an organization
   repository. Without that scope, the picker says teams are unavailable
   and lists no teams. People shows open team requests as teams.
3. **Re-request from a People roster row (optional).** A reviewer row whose
   review is in offers Ask again, with the same transition and write as the
   picker's. Leave it out if the owner finds the picker enough.
4. **Live successful request (optional).** Run the live course on a
   repository that has a second collaborator, and show a request that GitHub
   adds, then removes (item 1). BPR-Test cannot show this unless the owner
   adds `MikeMarcinTest` as a collaborator. Agents must not change
   collaborators, so this waits on the owner.

## Acceptance

- RF01 core: removal decision and transitions, and team rows and standing,
  without Qt.
- RF02 GitHub adapter: the exact REST removal request with its body on both
  connections and both servers (github.com, GHES 3.18), held to the
  designated pull request. The fixed GraphQL documents for teams.
- RF03 a removal is written exactly once and never when no request is open.
  A lost answer is read back once.
- RF04 Qt: Remove on an open request, team rows, keyboard and accessible
  names. No effects.
- RF05 composition course over the public-path fixture
  (`--reviewer-request-probe` or a sibling probe).
- RF06 live course on MikeMarcin/BPR-Test for removal. Teams and the
  successful added request need an organization repository and a second
  collaborator. Until those exist, these items stay pending and the reason
  is recorded.
- RF07 owner look at the changed People and picker surfaces.

## Removal slice (2026-12-07)

Items 1 and 4 are done; item 4 needed no new collaborator. On a pull request
`MikeMarcinTest` opens from its fork, the owner (a collaborator, not the
author) can ask for their own review and GitHub adds it. The live course now
shows a request GitHub adds and then removes.

- People: a person's open request offers **Remove** at the row's end, a quiet
  link-coloured word, keyboard-reachable and named for the person. Pressing it
  marks the row "removing…" at once. GitHub's answer takes the row away, or
  puts it back if GitHub still lists them.
- Picker: a requested row shows Remove on hover. Delete removes the
  highlighted requested person (from the search field only with the cursor
  at its end).
- Write: REST `DELETE requested_reviewers` with `{"reviewers":[login]}` on
  both connections. It follows the request's rules: observe first, a one-shot
  grant for `remove:<login>`, at most one send, one read back after a lost
  answer, and no read back after a 4xx.

### Removal verification on 2026-12-13

At `0696a42e5525` People explains a refusal, an unconfirmed removal or
a request GitHub still lists even with the picker closed. The open picker
gives the same explanation. A new attempt, fresh read, navigation or
withdrawal of the offer clears it.

- RF04 `qt_pull_request_overview_page` first reproduced the silence. It
  passed with the explanation, plain text, keyboard removal, reset paths,
  and no extra gesture, picker creation or file model signal.
- RF05 `application_reviewer_request_contract` now expands People before
  pressing Remove. The old course pressed a hidden button. Both github.com
  and GHES 3.18 fixtures show the restored action and reason after refusal.
  Only another explicit press writes the removal. A repeat sends nothing.
  The threaded reply and composition contracts and architecture boundaries
  passed. The production mutation branch digest is unchanged.
- RF01–03 and RF06 retain the original evidence above. The core, transport,
  REST, provider, host and submission checks passed again. No live write
  was needed for this presentation change.
- RF07 originally required separate judgments for `people-remove` and `picker-remove`.
  The old build is superseded. The new frozen github-com build uses
  the reviewer-request fixture and the Fixture agent. Its own offscreen
  check and both review hosts passed. The frontend-design:frontend-design
  skill was used for the Qt changes.

Session `0a9cd3ef4afc21e0539c7d8427dd3c59` was ready at sequence 6, with no decisions at setup.
External state is `/Users/jaeger/.attended-review-state/bpr-people-20261213.eQH4uqmk/people/state`.
Executable SHA-256 is `eba17643151d476d40372dad71ac458cbfa63d35a0319e74a2d631fb9c5b2583`.

### Remaining scope

[[BPR-2543]] owns item 2, including the team parts of RF01, RF02, RF04
and the organization course. No team result is claimed here. Item 3 is
optional and the picker already offers Request re-review.

## Notes

- Load `frontend-design:frontend-design` before the Qt work.
- Reseal `application_review_round_trip_composition_contract`'s application
  digests when `github_application.cpp` changes. The mutation-branch pin
  moves only if the review mutation composition changes.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Nothing removes a review request yet (no REST DELETE of requested_reviewers in src), and team reviewers are not shown.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Owner review on 2026-12-13

Session `0a9cd3ef4afc21e0539c7d8427dd3c59` returned through event 23.
The reviewed revision was `0696a42e5525b6d43fe4f3d04644495eeef09200`.

- Rejected `people-remove` (`6f7c1f21-c9cb-4ae3-ae53-6871212e45a6`).
- Accepted `picker-remove` (`9a68dd67-0ecb-4a19-83d4-27bd47b9f821`).

The owner preferred a menu for removal on both surfaces. People and
the picker now keep the standing visible. Open the requested person's
context menu for Remove review request, or focus the row and press Delete.
A refreshed picker invalidates its old menu. Delete in a search selection
still edits the search. Team requests are tracked separately in [[BPR-2543]].

The original review session ended. RF07 was reopened for the new People
action. The accepted picker decision remains recorded above.

With the font stretched to 125 percent the original two-line test at
312 pixels failed. Chips now use the space below the avatar. At that
fixed width a role can take three lines. The test requires all lines
to fit, preserves the tooltip and still requires two lines at the same
text capacity as the default drawer.

The application courses first found an extra read or Overview rebuild
under jitter. They now wait for the publication read and thread receipts
before counting work. The counters still require zero extra reads and
zero full Overview builds from Resolve and Request review. Both application
courses passed on macOS normally and with seed 3141874376, time scale 3
and font stretch 125.

## Follow-up on 2026-12-13

The owner’s earlier acceptances stand. The revised question is
`people-remove` in session `5c54016c917eb50098a2852a42518985`
at `/Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/returned/state`.
All six questions were ready and protected at event 18.
The launcher’s offscreen check passed at `2092ff1f4349d5394a6a3affd835e89dcf614708`.
This is a Fixture agent build. No installed agent ran.

`python3 /Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/changes-v003.i0c3156l/launch-github-com.py`

## Revised decisions on 2026-12-13

Session `5c54016c917eb50098a2852a42518985` returned through event 31.
The reviewed revision was `2092ff1f4349d5394a6a3affd835e89dcf614708`.

- Accepted `people-remove` (`d7d333a4-34b6-4f58-a104-2ae053dc20c5`).

The handback at event 31 matches the frozen revision and each candidate fingerprint. The session ended and released the reviewed files at event 32.

RF07 passes for both removal menus. The team portions were split into [[BPR-2543]] on December 7 and remain unverified there.
