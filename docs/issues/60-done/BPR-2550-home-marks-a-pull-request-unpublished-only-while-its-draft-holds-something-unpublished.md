---
schema: "implement-rfc.card.v1"
id: "BPR-2550"
title: "Home marks a pull request Unpublished, and offers Open Local Preparation, only while its local draft holds something not on GitHub"
status: "Done"
rfcs: ["RFC-BPR-0108"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","found_by":"owner, 2026-12-07, a live pull request of theirs on Home marked Prepared here after they made and published its tour","owner_decision":"2026-12-07: mark only while something is unpublished; the word Unpublished (\"Yeah, unpublish sounds correct.\")","allocation":"provisional: scripts/allocate_issue_id.py refuses outside the configured main integrator; the coordinator reserves the ID on main and renumbers if it is taken","related_rfcs":["RFC-BPR-0108","RFC-BPR-0110","RFC-BPR-0099"],"related_cards":["BPR-2460","BPR-2507","BPR-2510"],"frontend_design":"frontend-design:frontend-design loaded before the Qt change; the change is the chip's word, its tooltip and its accessible description in the existing chip, no new visual language"}
acceptance: [{"criterion": "AC1: core cases for each unpublished kind and the all-published case", "outcome": "pass", "revision": "lane worktree-agent-a86c7403af7555e76 over main a48ae4733", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_local_draft_publication$'", "detail": "test_unpublished_kinds: the owner's case (associated, the pull request's tour published, no description, no local comment) decides nothing and no words; an unpublished pull request tour (its stops), a published tour's changes (also with every stop removed), the draft's own tour with no pull request tour kept (and beside an empty unpublished one), an unpublished tour beside another account's published one, a description never published from here and one edited after BetterPullReview created the pull request (the one published at creation is not), the author's local comments with a harness's context excluded, and every kind in one sentence; equal inputs decide equally."}}, {"criterion": "AC2: a Home public-path course of the owner's case", "outcome": "pass", "revision": "lane worktree-agent-a86c7403af7555e76 over main a48ae4733", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_local_draft_desktop_public_path$'", "detail": "Real desktop composition, local draft store and tour store: the draft associated with acme/engine#7 is marked 'Not on GitHub yet: 1 local comment.'; the comment removed, no mark and the draft kept; the pull request's tour saved unpublished in the profile's tour store and remembered as its target marks 'Not on GitHub yet: a tour of 2 stops.'; the tour published (review and stop comments bound, no change since), no mark, the draft kept and still the pull request's mark with nothing unpublished. The course seeds the published record Publish... writes rather than publishing through GitHub."}}, {"criterion": "AC3: the chip's word, tooltip and accessible description, and Open Local Preparation only on a marked row", "outcome": "pass", "revision": "lane worktree-agent-a86c7403af7555e76 over main a48ae4733", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_home_list_scale_(100|125|200)|qt_workbench_open_review_from_home_scale_100)$'", "detail": "home_list test_an_unpublished_mark_says_what at 100, 125 and 200: 'Draft, unpublished' and 'Unpublished' drawn whole, the tooltip role and accessible description say what, unmarked rows have no chip or words, an empty map removes the mark. workbench_window test_open_review_from_home_rows: a mark with nothing unpublished neither marks the row nor offers Open Local Preparation, one with an unpublished tour does both; these new checks pass, then the course fails at its older menu-order check, which BPR-2105's Address feedback item broke on main before this lane (11 items, not 10)."}}, {"criterion": "AC4: the product contract and RFC-BPR-0108 record the amendment; the documentation gate passes", "outcome": "pass", "revision": "lane worktree-agent-a86c7403af7555e76 over main a48ae4733", "evidence": {"kind": "command", "command": "python3 scripts/verify_documentation.py --root .; ctest --preset dev -R '^(application_review_round_trip_composition_contract|architecture_boundaries|core_dependency_boundary|core_boundary_contract|core_computation_boundaries)$'; _coding-standard/scripts/format.py; _coding-standard/scripts/tidy.py --warnings-as-errors", "detail": "DOCUMENTATION_OK (MASK skills linked temporarily). The production app manifest digest resealed for window_construction.cpp; the other gates pass. format.py clean on every changed C++ file (clang-format 22.1.8). tidy on the 8 changed sources: clean but for clang-analyzer-core.CallAndMessage at workbench_window_github_presentation.cpp:1843 (QueueLanding in present_follow_state), code this lane does not change."}}]
---

# BPR-2550: Home marks a pull request Unpublished only while its draft holds something unpublished

## Owner report and decision, 2026-12-07

> Why is there a prepared here label on a live PR on my home? I think I
> created a tour for it and published that tour. The pr was already on GitHub
> before I did that. I don't have anything to do with it "here" anymore. So I
> don't know what purpose that tag is serving.

> Yeah I think showing the mark only when there is something unpublished is
> correct. I think the chip label saying prepared here is long and confusing.
> I think we can probably come up with a better word.

Asked about "Unpublished" ("Draft, unpublished" on a GitHub draft): "Yeah,
unpublish sounds correct."

## Cause

RFC-BPR-0108 X02 marked every pull request a local draft was *associated*
with. Choosing or setting up a worktree for an existing pull request
([[BPR-2460]]) associates the worktree's draft with it, and nothing ever
clears an association, so the row said Prepared here forever, even when
everything the author made (here, the tour, published from the pull
request's Tour tab) was on GitHub.

## Change

The owner amendment of 2026-12-07 in
[RFC-BPR-0108](../../rfcs/RFC-BPR-0108-local-pr-drafts.md) and the
[product contract](../../architecture/product-contract.md#the-unpublished-mark-on-home).

- Core: `core::decide_draft_unpublished(draft, tours)` and
  `core::unpublished_words` (`local_draft_publication.hpp`) decide what an
  associated draft holds that GitHub does not: the tour (the pull request's
  own when kept here, unpublished or changed since; else the draft's own),
  the description (differs from the body published from here, or none was),
  and the author's Local comments (a harness's context excluded).
  `core::tour_standing` reduces one kept tour.
- Application: Home's refresh reads the pull request's own tours from the
  profile's tour store (`set_pull_request_tours`) and records the decision
  on each mark (`local_draft_mark::Unpublished`). Every association stays a
  mark, so the tour carry, Address feedback and Open Worktree still find
  the draft.
- App: the store is composed with the window; arriving at Home refreshes the
  marks.
- Qt: only marks with something unpublished reach Home's list; the chip says
  Unpublished or Draft, unpublished, its tooltip and the row's accessible
  description say what, and Open Local Preparation shows only then.

Commits are the worktree's, not the draft's, and are left out of the mark:
Author's push row reads them from Git and GitHub. Home reads neither per row.

## Acceptance

- AC1: core cases for each unpublished kind (tour not published, tour
  changes since publication, the draft's own tour not yet carried, the
  description, local comments) and the all-published case.
- AC2: a Home public-path course of the owner's case: a draft associated with
  an existing pull request, a tour made on the pull request (marked
  Unpublished, with its words), the tour published (no mark, the draft kept).
- AC3: the chip's word, tooltip and accessible description, and Open Local
  Preparation only on a marked row.
- AC4: the product contract and RFC-BPR-0108 record the amendment; the
  documentation gate passes.

## Evidence

In the acceptance above and the
[verification ledger](../../verification/RFC-BPR-0108.md#the-unpublished-mark-owner-amendment-2026-12-07).
No attended look: the owner chose the behaviour and the word
("Yeah, unpublish sounds correct.") before it was built.
