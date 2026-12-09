---
schema: "implement-rfc.card.v1"
id: "BPR-2591"
title: "A pull request opened into its worktree can publish its tour"
status: "Done"
rfcs: ["RFC-BPR-0110"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"origin":"Owner in chat, 2026-12-08: \"I don't even see how to publish a tour anymore\"","reservation":"docs/issues/_reservations/BPR-2590--BPR-2591--c8f1a156a9cb.json","related_cards":["BPR-2460","BPR-2507","BPR-2590"],"owner_decision":"attended session e64a709fb9ded6f26b7834b09b1452bb, 2026-12-09: publish the stops on pushed code and keep the rest local, listed as not published; \"Warn first and offer to push.\"","rfc_amendment":"RFC-BPR-0110, Owner amendment (2026-12-09): a draft on GitHub publishes its tour (X04, AC08)","frontend_design":"frontend-design:frontend-design loaded before the Qt work; a native QMessageBox warning and the head's existing Publish… button, no new visual language; the copy was read against the rendered warning, and 'the other 1 stop' became 'the other stop'","owner_step":"none: the owner decided the behaviour, no taste call remains, and every criterion is proven by automated courses"}
acceptance: [{"criterion":"AC1: with a pull request opened into its local worktree (the draft associated with it), Author's tour offers Publish… on its title row while the window holds that pull request; a draft not on GitHub still offers none (RFC-BPR-0110 X04 as amended 2026-12-09)","outcome":"pass","revision":"5c7eef626","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_local_tour_publish|application_local_tour_publish_desktop_public_path)$'","detail":"qt_local_tour_publish test_head: a local tour without the window's Publish has no actions; with tour_local_words::Publish the head shows Publish… alone on the title row beside Close tour, enabled, with the window's tooltip, and its press calls the window, not the panel's own publication; with no stop it is disabled; without local words the head is the pull request's own decide_tour_head. application_local_tour_publish_desktop_public_path (real workbench window, real local_draft_desktop, real Git worktree): no Publish… before association, in the drawer or the tab; after associate_for_look(7) the tab's head offers Publish…, its tooltip naming pull request #7 (render local-tour-publish-offered.png)."}},{"criterion":"AC2: the core decides deterministically which stops publish: only stops whose lines correspond exactly in the pull request's head commit (read from the worktree's commits, never its working files) go onto the pull request's tour, accepted where they were accepted; the rest stay in the local tour unchanged, each with why","outcome":"pass","revision":"5c7eef626","evidence":{"kind":"command","command":"ctest --preset core-only -R '^core_local_draft_tour$'","detail":"test_publish_pushed_stops: of three stops, the two at the head publish in route order, renumbered 1 and 2, anchored at the head (zero-based lines), the accepted one still accepted and the other not; the third is kept as uncommitted (its file is an included working file), or as not_pushed on a committed candidate; equal inputs give an equal plan; the plan's tour restores onto the pull request's tour draft through core::apply; an unread head publishes nothing and keeps every stop as head_unavailable; replaced stops are counted; a published tour, another's tour and an empty local tour are blocked; the reason names are stable."}},{"criterion":"AC3: before publishing, when any stop would stay local, the author is warned first: the kept stops are named with why; Push First is offered when the push is offered and a kept stop is on commits not pushed; then Publish N Stops and Cancel. Push First runs Author's own push and reads the pull request again. Nothing is asked when every stop is on pushed code","outcome":"pass","revision":"5c7eef626","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_local_tour_publish|application_local_tour_publish_desktop_public_path)$'","detail":"qt_local_tour_publish: '1 of 3 stops is on code pull request #42 doesn’t have yet', each kept stop listed with its reason; Push First (the default), Publish 2 Stops and Cancel answer push_first, publish and cancel; no Push First when only uncommitted stops stay; an untitled stop and the replaced stops are named; with nothing to publish and no push the only button is Close. Desktop course, with one stop on the pushed commit and one on a local commit: the warning asks with Number 7, Publishing 1, Kept 'Cache returns three' as not_pushed, and PushOffered (render local-tour-publish-warning.png); Cancel carries nothing; Push First carries nothing and runs the real push (the bare GitHub stand-in's feature/cancel equals the worktree's head), then calls the pull request's Refresh once; at the pushed head Publish… asks nothing and carries both stops at that head."}},{"criterion":"AC4: publishing writes only the stops on pushed code onto the pull request's tour and lists the rest as not published, kept local","outcome":"pass","revision":"5c7eef626","evidence":{"kind":"command","command":"ctest --preset dev -R '^application_local_tour_publish_desktop_public_path$'","detail":"Publish 1 Stop hands the window's Apply a tour holding exactly 'Search returns two' at src/search.cpp line 0 of the pushed head, still Accepted, with Kept ['Cache returns three']; local_tour_kept_notice says 'Not published, kept in your local tour: “Cache returns three” (commits not pushed).'; the local draft still holds both stops. github_application::publish_local_tour restores that tour at the pull request tour's current revision (a refusal is worded by local_tour_carry_refusal_words), leaves the local draft for the pull request's tour with Publish… open, and shows the notice. That last part is held by the composition digest and the boundaries gate, not by an app course of its own."}},{"criterion":"AC5: the touched rows, the composition contract and the gates pass","outcome":"pass","revision":"5c7eef626","evidence":{"kind":"command","command":"ctest --preset dev -R '^(application_review_round_trip_composition_contract|architecture_boundaries|qt_review_tour_publication_working|qt_workbench_tour_way_out|application_local_draft_publication_desktop_public_path|core_tour_stop_acceptance)$'; python3 scripts/verify_documentation.py --root .; python3 scripts/verify_test_waits.py","detail":"The composition manifest digest is resealed over main at 971cbfa8d (3d8fb1ca…cd90). The existing carry (application_local_draft_publication_desktop_public_path) still anchors at the head and carries without lines at another head. DOCUMENTATION_OK; TEST_WAITS_OK."}}]
---

# BPR-2591: A pull request opened into its worktree can publish its tour

Since [[BPR-2460]] and [[BPR-2507]], a pull request opened into its local
worktree shows in Author as a local draft. The draft's tour has no Publish by
design (RFC-BPR-0110 X04), Create Draft PR… is not offered because the pull
request exists, and the pull request's own tour is hidden. So there is no way to
publish. The fix lies in `local_draft_desktop.cpp` (`tour_shown()`) and
`window_tours.cpp` (`carry_local_tour`). Open question: stops anchored to
code the pull request's commits lack.

## Owner decision, 2026-12-09

Attended session `e64a709fb9ded6f26b7834b09b1452bb`: publish the stops on pushed
code and keep the rest local, listed as not published. Owner note: "Warn first
and offer to push."

## What changed

RFC-BPR-0110 carries the dated owner amendment "a draft on GitHub publishes its
tour" (2026-12-09). X04 and AC08 now allow Publish… on a local draft that is
already on GitHub while the window holds its pull request.

- **Core** (`bpr/core/local_tour_view.hpp`): `plan_local_tour_publication`
  decides which stops are on pushed code. A stop is on pushed code when its
  lines correspond exactly in the pull request's head commit.
  - The plan's `Tour` is the pull request's private tour draft holding only
    those stops. They keep route order, are renumbered from one, and stay
    accepted where the author accepted them.
  - `Kept` names every other stop with why: `uncommitted`, `not_pushed` or
    `head_unavailable`.
  - `Block` refuses an empty local tour, a pull request tour already on
    GitHub, and one that is not the viewer's.

  The old carry and the plan share one stop-carrying helper.
- **Host** (`local_draft_workbench::plan_tour_publication`): reads the stops'
  files from the pull request's head commit in the worktree's own objects
  (`list_tree_of`, `read_blob`), never the working files. It runs on the
  effect lane and hands the core's plan back on the decision lane.
- **Qt**:
  - `tour_local_words` gains `Publish` and `PublishTip`. Given them, the local
    tour's head offers Publish… on the tab's title row (disabled with no
    stop), and pressing it asks the window instead of opening the panel's own
    publication. Without them a local tour still has no Publish.
  - `local_tour_publish_question.hpp` builds the warning as a native
    `QMessageBox`, for example "1 of 2 stops is on code pull request #7
    doesn't have yet". It lists each kept stop with why. Its buttons are Push
    First, Publish N Stops and Cancel; Push First appears only when the push
    is offered and a kept stop is on commits not pushed.
  - After publishing, the pull request's tour says "Not published, kept in
    your local tour: …".
- **Composition**:
  - `local_draft_desktop` offers Publish… when the draft is on GitHub and the
    window gives it the pull request's tour (`set_pull_request_tour`). It asks
    the host for the plan and warns only when a stop would stay local.
  - Push First runs Author's own push. When the push completes, the window
    reads the pull request again.
  - Publish hands the plan's tour to the window. `github_application` writes
    it onto the pull request's tour draft as a restore at the draft's current
    revision, and refuses with words when the tour moved meanwhile. It then
    leaves the local draft for the pull request's tour, with Publish… open
    (RFC-BPR-0099 publishes from there), and lists the kept stops.
- **No unasked carry for an associated draft.** `local_draft_mark` gains
  `AssociatedOnly`. The automatic carry onto an empty pull request tour now
  skips a draft that is on GitHub only by association, so its unpushed stops
  never reach the pull request without lines. A draft BetterPullReview
  published keeps the carry.

## Decisions made on the lane

- **When the warning appears.** It appears only when a stop would stay local.
  When every stop is on pushed code, Publish… carries them all with no dialog
  and opens the pull request's publication, where RFC-BPR-0099 asks for the
  final Publish tour.
- **Default button.** Push First is the default when it is offered, because
  it is what the warning recommends. Otherwise Publish N Stops is the default.
  Escape cancels.
- **A published tour.** A pull request tour already on GitHub is refused,
  not overwritten: its stops are bound to GitHub, and a restore would
  renumber them.
- **Unpublished stops already there.** A pull request tour that already
  holds unpublished stops is replaced, and the warning says how many.
- **When Publish… is offered.** Only while the window holds the draft's pull
  request (repository owner, name and number). A draft opened from Home with
  no pull request loaded keeps X04's head with no Publish.

## Residual risks

- The step in `github_application` that writes the stops, leaves the local
  draft and opens the pull request's Publish… runs in no automated course of
  its own. The desktop course stops at the window's `Apply`. The step reuses
  the existing restore and the tab's own `trigger_head`.
- The desktop course runs on macOS and Linux only (`NOT WIN32`): Author's push
  runner is not qualified on Windows. There Push First is never offered,
  because Author's Push is not.
- After Push First, the stops become publishable only once the pull request
  read shows the pushed head. A slow read leaves the warning in place until
  it arrives.
