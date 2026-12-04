---
schema: "implement-rfc.card.v1"
id: "BPR-2487"
title: "Launch profile owner look, adopted-document amendments and closeout"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2485", "BPR-2486", "BPR-2488", "BPR-2495"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "owner-look-and-closeout", "origin": "RFC-BPR-0134 proposed card DRAFT-0009, filed 2026-12-02", "stage": "4", "criteria": ["AC13", "AC14"]}
acceptance: [{"criterion":"AC13","outcome":"pass","revision":"30763d2bf","evidence":{"kind":"observation","detail":"Owner accepted all five candidates (failure-card-fix, find-a-command-line, import-launch-profile, antigravity-test-table, antigravity-fix-flow) with no notes in attended review 70b579ad105310bd95febac4d4ac53ef, revision launch-fix-v001, handed back 2026-12-04T15:36:41Z, on the frozen tests-on build of 30763d2bf with the fixture agent entries only; the Agent tab, Launch Options tab and test window were accepted in BPR-2483's early look (launch-options-v001/v002)."}},{"criterion":"AC14","outcome":"pass","revision":"086b2ff00","evidence":{"kind":"command","command":"ctest --preset dev (architecture_boundaries); ctest --preset core-only; python3 scripts/verify_documentation.py --root .","detail":"architecture_boundaries passed in the full dev run; core-only 416/417 with designated_live_macos_capsule_contract failing under load and passing alone; verify_documentation DOCUMENTATION_OK; amendments a4002618d."}}]
---

# BPR-2487: Launch profile owner look, adopted-document amendments and closeout

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0009, stage 4); milestone `owner-look-and-closeout` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The owner's attended look on a frozen tests-on build with the fixture agent entries (one question per surface); the amendments to `ai-agent-boundary.md`, `security-threat-model.md`, RFC-BPR-0107, RFC-BPR-0092, RFC-BPR-0132, RFC-BPR-0131 and `settings.md` the RFC names; closeout.

[[BPR-2495]] (2026-12-03) added an Antigravity agent's test table (its seventh column, Restrictions, listed fact by fact) and its fix flow (the settings folder first after `acp`, the review agent last). The test-table and fix-flow looks show them too, on a frozen tests-on build with a custom Antigravity agent whose launcher is the fixture `agy` with `--fixture-quirk folder-must-follow-acp`.

## Acceptance

- **AC13:** The owner, on a frozen tests-on build with the fixture agent entries, accepts the Agent tab, the Launch Options tab, the test table and the fix flow (attended review, one question per surface).
- **AC14:** `architecture_boundaries`, the `core-only` preset and `python3 scripts/verify_documentation.py --root .` pass.

## Checkpoint (2026-12-03)

frontend-design:frontend-design loaded for the look. The owner had already
accepted the Agent tab, the Launch Options tab and the test window in
[[BPR-2483]]'s early look (revisions launch-options-v001/v002); "Test every
kind of run" was dropped by RFC amendment `076b39af0`. This look asks what no
one has seen yet, one Accept/Reject each.

- **Amendments (AC14):** `a4002618d` amends `ai-agent-boundary.md` (the
  host-made folder placeholders, Check through the run's path, a Launch
  profiles section), `security-threat-model.md` (form, never meaning; the
  hardening and "not qualified as written" residuals), RFC-BPR-0107
  (version 5), RFC-BPR-0092 (Check), RFC-BPR-0132 (the web search
  expectation), RFC-BPR-0131 (rendered through the catalogue, the check at
  each start, a custom agent speaking its ACP) and `settings.md` (Fix, Find).
  `verify_documentation.py` passes.
- **Look:** `--attended-launch-fix-look FOLDER` (`a18dcb7bf`, `2e6dc9e5c`,
  `30763d2bf`) adds Fixture agent (Work Claude) and (Team Claude), launchers
  that need `-p` first written with print mode late, and Fixture agent
  (Antigravity launcher), the folder after the restrictions through
  `--fixture-quirk folder-must-follow-acp`; `team-launch-profile.bprsettings`
  is the import file. `BPR_ATTENDED_LAUNCH_FIX_CAPTURE` drives every surface
  offscreen and saves it.
- **Found and fixed on the way:** the failure card was wider than a 280 px
  drawer (`qt_drawer_surfaces_fit`, `application_composed_drawer_fit`), and
  Try this fix after a sign-in failure was refused as "may have been sent"
  (`a9c5ff21f`); the Antigravity public path now also runs the Claude card,
  tried and kept. Two unpinned Windows-uncontained registrations
  (`957cf0a0b`) and the production app manifest pin (`9147c5445`) were
  repaired from the full run.
- **Frozen build:** `/Users/jaeger/bpr-2487-launch-fix-v001.sptn8u0y` from
  `30763d2bf`; its `--check` and a capture `--check` both reached
  `ATTENDED_LAUNCH_FIX_SHOWN:agents=3`, fixture agents only.
- **Attended session** `70b579ad105310bd95febac4d4ac53ef`, state
  `/Users/jaeger/.attended-review-state/launch-fix-v001-2026-12-03/state`,
  cursor 10, served over Tailscale (host pid 17196); revision
  `launch-fix-v001`: `failure-card-fix`, `find-a-command-line`,
  `import-launch-profile`, `antigravity-test-table`, `antigravity-fix-flow`.

Full runs (owner request, before the look): `ctest --preset dev` at
`e164b0b97`..`a4002618d` (mixed tree, -j 6 under the jobserver), 1140/1153;
`ctest --preset core-only` 416/417 (`designated_live_macos_capsule_contract`
failed under load, passed alone). Real failures fixed and rerun green:
`test_network_isolation_manifest` (`957cf0a0b`), the drawer fit courses
(`a9c5ff21f`), `application_review_round_trip_composition_contract`
(`9147c5445`), `application_thread_words_public_path` (`0bd3c52ae`, BPR-2429's
Reset row said "conversations"); `live_mutation_isolation` timed out under
load and passed on the rerun. A 210-test rerun over agent, drawer, launch,
reset, contract and isolation selectors after the rebuild: 204 pass. Debug
timing courses, nongating and not credited:
`application_large_review_responsiveness`, `_launch`, `_active_work`,
`_pathological`, `_history`. `application_agent_finding_dif_context_contract`
is intermittent ("dif-showed-comparison", 2 failures in 8 runs; it passed in
the full run before these changes). `architecture_boundaries`, clang-format 22
and clang-tidy on the changed files pass.

Next: read from cursor 10, record each verdict here, rework any Reject in a
new revision, stop the host with the attended-review `stop`, remove the root
with `freeze_attended_build.py remove`, then finish the card and close
RFC-BPR-0134 (status, index) on the full evidence.

## Owner verdicts (AC13)

Session `70b579ad105310bd95febac4d4ac53ef` was handed back 2026-12-04T15:36:41Z
(cursor 21). Every candidate at revision `launch-fix-v001` was accepted with
no note: `antigravity-fix-flow` (decision `918e3cde`), `antigravity-test-table`
(`6a382a67`), `failure-card-fix` (`2e2a1e48`), `find-a-command-line`
(`e8e51380`) and `import-launch-profile` (`b71c5039`). With [[BPR-2483]]'s early
look (the Agent tab accepted in launch-options-v001; Launch Options and the
test window accepted in launch-options-v002), the owner has accepted the Agent
tab, the Launch Options tab, the test table and the fix flow. The host was
stopped with attended-review `stop`, and the v001 root was removed with
`freeze_attended_build.py remove`. The two roots of failed freezes,
`bpr-2487-launch-fix-v001.971rjshp` and `.b7pcupgp` (configure timed out
downloading Git's archive, before a marker was written), wait on the owner.

## Closeout

RFC-BPR-0134's criteria map to done cards: AC01, AC15 [[BPR-2479]]; AC03
[[BPR-2480]]; AC12 [[BPR-2481]]; AC08 [[BPR-2482]]; AC02, AC04, AC05, AC17
[[BPR-2483]]; AC07 [[BPR-2484]], [[BPR-2495]]; AC09, AC10 [[BPR-2485]],
[[BPR-2495]]; AC06, AC11 [[BPR-2486]]; AC16 [[BPR-2479]], [[BPR-2488]]; AC18
[[BPR-2488]], [[BPR-2495]]; AC19 [[BPR-2488]]; AC13 and AC14 here. Every
criterion passes. [[BPR-2500]] and [[BPR-2501]] are recorded follow-ups, not
criteria of this RFC.
