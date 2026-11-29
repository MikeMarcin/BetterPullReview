---
schema: "implement-rfc.card.v1"
id: "BPR-2043"
title: "Report a refused update-lifetime start as itself, not as an unopenable profile"
status: "Done"
rfcs: ["RFC-BPR-0035"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2043--BPR-2044--459846f19aa3.json","origin":"live-freeze diagnosis, 2026-11-10, attended session 243efdc0c300f68944464fc350c097ed; evidence in docs/verification/RFC-BPR-0099.md and the v0-5-0-prerelease-targets-v1 handoff (Live-freeze correction)"}
depends_on: []
acceptance: [{"criterion":"AC1 a refused update-lifetime start says what happened and why, as far as the reason says","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"command","detail":"ctest -R application_update_lifetime_refusal_public_path passed: busy, read_only, interrupted and invalid_instruction refusals each print STARTUP_FAILED and the dialog's problem, remedy and profile lines (UPDATE_LIFETIME_REFUSAL_TEXT); core_release_update covers every decision row"}},{"criterion":"AC2 names the folder concerned where the reason allows","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"command","detail":"same course: the three control-folder refusals show 'Update folder: <exact .bpr-update-<digest> path beside the clone>'; the unusable-instruction refusal shows none"}},{"criterion":"AC3 offers no profile reset","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"command","detail":"same course: UPDATE_LIFETIME_REFUSAL_CHOICES is exactly Quit, and no run prints PROFILE_RECOVERY_OFFERED, Clear caches or Reset everything; red check finishing as unavailable fails with PROFILE_RECOVERY_OFFERED:startup-failure"}},{"criterion":"AC4 the profile's own database failures keep the existing dialog","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"command","detail":"ctest -R application_profile_recovery_public_path passed (PROFILE_RECOVERY_COURSE_OK); recoverable_startup_failure unchanged"}},{"criterion":"AC5 a course starts a bundle whose control folder refuses the join","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"observation","detail":"the course clones the registered tests-enabled bundle as BetterPullReview.app and runs it outside the automated-test boundary; a tests-off bundle has no answer seam for the dialog, so the tests-off variant is recorded as a limitation on the card"}},{"criterion":"gates","outcome":"pass","revision":"7dd924d2b plus this commit's diff","evidence":{"kind":"command","detail":"format_check and clang-tidy --warnings-as-errors (22.1.8) on touched C++; application_review_round_trip_composition_contract after manifest reseal; architecture_boundaries, architecture_boundary_contract; application_release_update_public_path, application_profile_multi_window_public_path, application_profile_data_reset_public_path; verify_documentation.py DOCUMENTATION_OK"}}]
---

# Report a refused update-lifetime start as itself, not as an unopenable profile

## Scope and acceptance

When `release_update_installation::join` refuses at startup
(`begin_update_lifetime` in `src/app/src/profile_desktop.cpp`), the app
finishes the initial start as `github_application_startup_failure::unavailable`.
That is reported as `STARTUP_FAILED` and answered with the profile recovery
dialog, "A local database in this profile could not be opened", whose reset
offers cannot fix the cause and could reset a healthy profile for nothing.
Found when a frozen build sealed after its first launch left a read-only
`.bpr-update-<digest>/` beside the bundle: every start failed `admission_lock`
and showed that dialog (established with lldb on the frozen executable).

A refused update-lifetime start says what happened (the installation's update
control could not be joined, and why, as far as the reason says), names the
folder concerned where the reason allows, and offers no profile reset. The
profile's own database failures keep the existing dialog. A course starts a
tests-off bundle whose control folder refuses the join and checks the message
and the absence of the reset choices.

Not scheduled in any milestone; found during `v0-5-0-prerelease-targets`.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. profile_desktop.cpp:567-570 still finishes a refused join as `github_application_startup_failure::unavailable`, so the profile recovery dialog still shows.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Delivery 2026-11-29

Re-confirmed on main `4545470ef` before the change: both refusals in
`begin_update_lifetime` finished as `github_application_startup_failure::unavailable`,
which `main.cpp` answers with the profile recovery dialog.

- Core decides: `core::release_update_lifetime_decision` (join reason,
  whether the start carries an update transaction, whether the accepted join
  named its state root) returns `proceed` or the refusal: `busy`,
  `read_only`, `interrupted`, `unrecorded`, `invalid_instruction`. Same
  conditions as the old inline test; `release_update_lifetime_names_folder`
  says whether the refusal concerns the control folder.
- Host performs: `profile_desktop` finishes a refusal as the new
  `github_application_startup_failure::update_lifetime` and keeps the
  refusal and the control folder
  (`release_update_installation::control_folder`, lexical) for
  `profile_desktop::update_refusal()`. The unusable-instruction refusal now
  posts to the decision lane: refused inside `start`, its completion ran
  before `main.cpp` held the desktop and dereferenced a null pointer.
- Qt presents: `qt::update_lifetime_refusal_dialog` says "BetterPullReview
  couldn’t start", what happened, what to do, "Your profile wasn’t opened
  or changed, so resetting it won’t help.", the update folder where the
  refusal concerns it, and offers Quit alone. `recoverable_startup_failure`
  is unchanged, so database and root failures keep the recovery dialog.
- `docs/development/application-updates.md` says what the message means.

Evidence (dev build, macOS arm64):

- `core_release_update`: every decision row, folder naming and names.
- `application_update_lifetime_refusal_public_path`
  (`tests/end_to_end/update_lifetime_refusal_course.py`): the registered
  bundle cloned as `BetterPullReview.app` into an owner-private scratch root
  and run offscreen outside the automated-test boundary, so it takes the
  update lifetime as an installed copy does. An ordinary start opens and
  makes its control folder; a separate process holding the admission lock
  is refused `busy`; the sealed folder (files 0400, folder 0500) starts on
  the read-only path and writes nothing ([[BPR-2044]]); the sealed folder
  with an update transaction is refused `read_only`; an update transaction
  with no journal is refused `interrupted`; an update instruction to a bundle
  not named `BetterPullReview.app` is refused `invalid_instruction` with no
  folder. Each refusal prints `STARTUP_FAILED`, offers exactly `Quit`, names
  the folder where it should, and never prints `PROFILE_RECOVERY_OFFERED`
  or a reset choice. Red check: finishing as `unavailable` again fails the
  course with `PROFILE_RECOVERY_OFFERED:startup-failure`.
- `application_profile_recovery_public_path`: a damaged profile database
  still gets the recovery dialog.
- `application_review_round_trip_composition_contract`: production app
  manifest digest resealed with a note; full application and mutation-branch
  digests unchanged.

Limitation against the card's wording: the course runs a tests-enabled
clone, not a tests-off bundle. The refusal path is the same code in both
(`begin_update_lifetime` is not testing-gated); what differs is the answer
seam. A tests-off build exposes no way to answer or read the dialog, and an
automated tests-off run offers no dialog at all, so a tests-off course could
observe only the `STARTUP_FAILED` verdict. A tests-off look, if wanted, is
an attended review.
