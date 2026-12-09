---
schema: "implement-rfc.card.v1"
id: "BPR-2541"
title: "The hostile test profile and the pre-merge policy"
status: "Done"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535", "BPR-2536", "BPR-2537", "BPR-2538", "BPR-2539", "BPR-2540"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC06", "AC07"]}
acceptance: [{"criterion":"AC06","outcome":"pass","revision":"3ae814347","evidence":{"kind":"command","detail":"python3 scripts/run_test_suite.py --preset dev --profile hostile --contend 1 --jobs 4 (macOS dev tree, at origin/main 3ae814347): 278/278 pass, exit 0; selection.json and timings.json record stress {\"time_scale\": 3.0, \"contend\": 1, \"jitter_seed\": 894544249, \"font_stretch\": null}, worker_pids [60353] (gone after the run); the nine _wide rows are excluded_disabled (BPR-2546 to BPR-2549). The seven hostile rows whose sources changed on main up to 3d6cffc0b (personal_discovery, personal_discovery_cli, home_waiting, home_waiting_cli, home_own_activity, home_next_move, babysitting) rerun on 3d6cffc0b with seed 894544249, time scale 3, --contend 1: 7/7 pass."}},{"criterion":"AC07","outcome":"pass","revision":"3d6cffc0b","evidence":{"kind":"command","detail":"tests/AGENTS.md carries 'Wait on state, never on time (RFC-BPR-0136)' and 'Hostile before merge (RFC-BPR-0136, owner decision 1, 2026-12-07)'; CONTRIBUTING.md names the hostile profile's conditions and links docs/development/release-test-profiles.md#hostile-pre-merge-profile; src/adapters/qt/AGENTS.md carries 'Presentation preserves what the user is holding (RFC-BPR-0136)' (BPR-2539). python3 scripts/verify_documentation.py --root . -> DOCUMENTATION_OK."}}]
---

# BPR-2541: The hostile test profile and the pre-merge policy

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md).

## Scope

`tests/release_test_profiles.json` gains `hostile`: public-path and Qt layout rows with jitter (a run seed or `--jitter-seed`), the wide font for layout rows, `BPR_TEST_TIME_SCALE=3` and `--contend 2`; `run_test_suite.py --profile hostile` runs it on macOS and records seed, time scale and contention. Policy in `tests/AGENTS.md` and `CONTRIBUTING.md`: every feature with a public-path course runs it once under jitter, and once with the wide font if it lays anything out, before it merges (owner decision 1, 2026-12-07); the card names the seed. Debug timings stay nongating.

## Acceptance

- **AC06:** `run_test_suite.py --profile hostile` runs on macOS and passes on the tree, recording seed, time scale and contention.
- **AC07:** `src/adapters/qt/AGENTS.md`, `tests/AGENTS.md` and `CONTRIBUTING.md` carry the rules; the documentation gate passes.

## Progress (2026-12-07, macOS dev tree, not yet claimed: its dependencies are open)

Profile, runner options, documentation and the pre-merge policy are on the
lane (`0f804f8a4`, `1c469ca70`). AC07's documentation part is written and
the documentation gate passes. AC06 does not pass yet:

- `python3 scripts/run_test_suite.py --preset dev --profile hostile --jobs 4`
  ran 283 rows, seed 766395317, time scale 3, two workers: 64 failed. 50 of
  them were the wide font, which that run applied to every row; the profile
  now stretches only the `_wide` rows (`1c469ca70`), and the nine `_wide`
  rows are BPR-2540's classified layout defects, waiting on the owner.
- 14 public-path courses fail under jitter alone and pass plain and under
  contention with time scale 3 alone. Twelve fail under every seed tried
  (766395317, 1, 3): `profile_window_review_restoration`,
  `remembered_connection`, `commit_filter`, `follow_up`,
  `update_lifetime_refusal`, `finding_edit`, `profile_multi_window`,
  `file_open_while_loading`, `file_open_while_loading_failure`,
  `discuss_busy`, `prompt_facts`, `markdown_images` (each
  `application_<name>_public_path`). Two fail only at 766395317:
  `home_own_activity` ("and it stays the one unread comment") and
  `conversation_read` ("durable read completion keeps the immediate reply
  editor, local text and caret"). Several hold ratcheted fixed or local
  waits (`tests/test_waits_ratchet.json`); each needs a diagnosis as a
  course wait or a product race before AC06 can pass.

## Remaining work (owner, 2026-12-07: stop here; the jitter fixes are not started)

AC06 waits on these 14 courses, each to be fixed as a course-wait migration
or, if a product race, a product fix with a regression test (reported as a
product race). Each passes plain and under contention with time scale 3;
each fails under `--jitter-seed`:

| Course (`application_<name>_public_path`) | Seeds failing | Failure seen | First read |
|---|---|---|---|
| `file_open_while_loading` | 766395317, 1, 3 | "the first file chosen during the load says it is loading that file, not No file open" | Course wait: `choose` runs 20 event turns and checks at once; the plate still reads "Fetching the base and head commits…" because the host's answer is late. Wait for the file's words or the clone's release |
| `file_open_while_loading_failure` | 766395317, 1, 3 | same | same course, `--clone-fails` |
| `markdown_images` (`setup_destination_public_path_tests.cpp`) | 766395317, 1, 3 | seeds 1, 3: "avatar traffic is observed separately from body images"; 766395317: "the restart's independent avatar request is observed" (60 s wait expired) | First is a course wait (snapshot before avatars load). The restart one is open: the restart sees no avatar fetch at all; check whether the first run cached every avatar, so the restart has nothing left to ask for |
| `conversation_read` | 766395317 only | "durable read completion keeps the immediate reply editor, local text and caret" | Possible product race (editor rebuilt by a late presentation, RFC-BPR-0136's present-while-editing rule); not yet diagnosed |
| `home_own_activity` | 766395317 only | "and it stays the one unread comment" | Not diagnosed |
| `commit_filter` | 766395317, 1, 3 | "Mark read on the second diff reads only it" (state wait expired) | Not diagnosed; ratcheted waits in the file |
| `profile_multi_window` | 766395317, 1, 3 | "New Window remains usable after initial retirement" (state wait expired) / ctest timeout | Not diagnosed; ratcheted waits |
| `profile_window_review_restoration` | 766395317, 1, 3 | "Home over a resumed reading keeps its read and offers Return to it" | Not diagnosed; ratcheted waits |
| `remembered_connection` | 766395317, 1, 3 | ctest timeout (120 s) | Not diagnosed; ratcheted waits |
| `update_lifetime_refusal` | 766395317, 1, 3 | "an ordinary start opens and is refused nothing" | Not diagnosed |
| `discuss_busy` | 766395317, 1, 3 | "files are named over their threads, and resolved threads fold into their rows" | Not diagnosed; ratcheted waits |
| `follow_up` | 766395317, 1, 3 | child exit 1 (no expectation line captured) | Not diagnosed |
| `finding_edit` | 766395317, 1, 3 | child exit 1 | Not diagnosed |
| `prompt_facts` | 766395317, 1, 3 | child exit 1 | Not diagnosed |

Reproduce one: `python3 scripts/run_test_suite.py --preset dev --tests-regex
'^application_<name>_public_path$' --jitter-seed 766395317 --output-dir
<new directory>`. After these, rerun `--profile hostile` (the `_wide` rows
are left out as `DISABLED`) for AC06, then BPR-2542.

## Progress (2026-12-08, macOS dev tree, claimed)

The card's 14 courses are fixed. Four of them were product races. Each race has a regression test:

| Course | Diagnosis | Commit |
|---|---|---|
| `markdown_images` | **Product race.** Avatars asked before the window held a pull request were answered failed, and Qt kept them refused. They now wait for the window's facts. Regression: `application_markdown_image_host` (`avatar_waits_for_the_window_facts`). | `c566d7919` |
| `conversation_read` | **Product race.** A reply typed before the saved replies were read was never saved. Regression: the course holds the review-submission lane while the reply is typed. | `8ad453112` |
| `home_own_activity` | **Product race.** A refresh whose read state was not composed yet wrote 0 over Home's unread count. Regression: the course holds the review ledger across a refresh. | `3eff20e77` |
| `follow_up`, `finding_edit` | **Product race.** A side-chat run retired while a history probe still held the agent host, so the retirement went unannounced and the next round never started. Regression: `application_agent_invocation_host` (`test_a_retirement_held_by_a_probe_is_told_when_the_probe_answers`). It fails with the re-announcement disabled. | `afd04b68a` |
| the other nine | Course waits: `commit_filter`, `discuss_busy`, `profile_window_review_restoration`, `profile_multi_window`, `prompt_facts`, `file_open_while_loading(_failure)`, `update_lifetime_refusal` (its run budget scales), `remembered_connection` (hang bound 480 s). `public_path_poll.hpp` `wait_until` now scales its budget. | `bd8e0f18f` |

The 14 rows pass under seed 766395317. The composition manifest digest was resealed over main at `e72ec4f30` (`2cf96b998`).

Two full runs of `--profile hostile --contend 1 --jobs 4`, at time scale 3, have each found four more failures:

- **Seed 3198691808: 271/275 pass.**
  - `release_maintenance`: a course wait (`33549d19b`).
  - `report_draft_reveal`: a timeout; its hang bound is now 480 s (`33549d19b`).
  - `profile_data_reset`: "the agent session and its transcript are gone". It passes on a rerun with the same seed, so it is intermittent and not diagnosed.
  - `review_seen`: still failing; see below.
- **Seed 1818949721: 272/276 pass.** The failures are in the remaining-work table.

AC06 is not met yet.

## Progress (2026-12-08, second round)

The five courses of the earlier remaining-work table are fixed, and two
full hostile runs found four more, also fixed. Three of the nine were
product races; each has a regression test that fails with its fix
reverted.

| Course (`application_<name>_public_path`) | Diagnosis | Commit |
|---|---|---|
| `review_seen` | **Fixture inconsistency**, not a product race. Personal discovery served head `aaaa…` for the recorded pull request, which opens at `HeadOneOid`, so the recorded Seen head never matched. Discovery now serves the head the pull request opens to. | `a1fd5447a` |
| `enhance_comment_note`, `profile_data_reset` | Course waits. Enhance reads the saved prompts, not the page's edit. The course's own store read needs the restarted profile's stores. | `44f3bdf14` |
| `remembered_connection` | **Two product races.** (a) A GitHub CLI setup's gh check was dropped or failed when a session was being established. (b) The same account established again was taken as the setup's success, from a stale baseline. Regression: the course holds the window's own `/user` read. Reverted, it fails "once it settles, gh's accounts are listed for Connect" (both fixes) and "the CLI setup still lists gh's accounts for Connect, phase 11" (the baseline fix alone). | `ce69cb5d5` |
| `conversation_read` (last round's regression) | The regression waited on "Saved locally.", which opening the reply already shows, so it passed with `8ad453112`'s fix reverted. It now waits for Send. Reverted, it fails: Send never offered and the editor emptied. `home_own_activity`'s regression fails reverted, as required ("a refresh that cannot read the read state keeps Home's unread count"). | `48c3dcae2` |
| `open_pull_request_activity` | **Product race.** The reread composed the review again while the drawer draft's last typed edit was unanswered, then presented the same draft at the same revision. `review_draft_editor` read that as "changed in another window", the body went read-only, and the resume opened the draft in Discuss. The editor now keeps the text writable and sends the edit again (its existing Flush). Regression: `qt_review_draft_editor` (`test_a_recomposition_at_the_same_revision_keeps_an_unanswered_edit`); reverted, it fails "presented again at the revision it was typed on, the text stays writable". The course failed 10 of 15 contended runs under seed 3141874376 and passed 4 of 4 after. | `554d1ca32` |
| `check_failure` | Course wait. It asked before the Agent tab's saved conversation was loaded, and the window refused, as designed ("Saved conversation is still loading"). Failed 3 of 3 contended runs, passed 3 of 3 after. | `27d833a61` |
| `home_oversized` | Course wait. A fixed, unscaled 300 ms before a layout check is now a wait on the layout. Passed 3 of 3 contended runs. | `c1e4b7595` |
| `enhance_comment_note` (again) | Course wait. Enhance's prompt list takes a saved edit only when the projection arrives, after the page says it is saved. A press in between opens the stale menu, so the course closes it and presses again. Failed 2 of 2 contended runs, passed 3 of 3 after. | `ba28d839d` |

The composition manifest digest is resealed over main at `3da81d0f0` (`a01cfa40c`).

The full runs were `python3 scripts/run_test_suite.py --preset dev --profile hostile --contend 1 --jobs 4` at time scale 3:

- **Seed 3141874376: 276/278 pass.** The failures were `open_pull_request_activity` and `check_failure`.
- **Seed 3201842015: 276/278 pass.** The failures were `enhance_comment_note` and `home_oversized`. Both were fixed, then rerun alone under that seed with two contention workers.

AC06 is not met: no full hostile run has passed yet. The coordinator stopped the rounds here, at a committed boundary.

## Remaining work (2026-12-08, second round)

The four full runs so far failed 4, 4, 2 and 2 courses, each a different course. None of the fixes above failed again in a later run. One more full run with a new seed is the next step. If it passes, it is AC06's evidence and BPR-2542 follows. If it fails, diagnose the same way: rerun the course alone under its seed with `--contend 2`, then fix the product race with a regression, or the course wait.

Nothing is left flaky from this round's table. No course failed twice under the same fix.

## Progress (2026-12-08, third round): AC06 passes

The full run passed with no failures, so this round changed no code.

- **Seed 894544249: 278/278 pass.** `python3 scripts/run_test_suite.py
  --preset dev --profile hostile --contend 1 --jobs 4` on `3ae814347`, which
  was `origin/main` when the run started. The report
  (`selection.json`, `timings.json`) records `stress`:
  `{"time_scale": 3.0, "contend": 1, "jitter_seed": 894544249,
  "font_stretch": null}`, with contention worker pid 60353. That pid was gone
  after the run. The nine `_wide` rows are `excluded_disabled` (BPR-2540's
  layout defects, carded as BPR-2546 to BPR-2549). Runner wall time was
  120.7 min. The slowest row was `profile_window_review_restoration`, 730 s,
  within its bound.
- `main` moved 25 commits during the run, to `3d6cffc0b`. Most of them are
  the babysitting feature. None touches the runner, the profile, the
  wait helper, jitter, contention or the font stretch. Three end-to-end
  course sources changed (`babysitting`, `home_next_move`,
  `personal_discovery`), and all seven of their hostile rows were rerun on
  `3d6cffc0b` with the same seed, time scale 3 and `--contend 1`. All seven
  pass: `application_{personal_discovery,personal_discovery_cli,home_waiting,home_waiting_cli,home_own_activity,home_next_move,babysitting}_public_path`.
- The four earlier runs failed 4, 4, 2 and 2 courses. None failed this
  time.

AC07 was already met: the rules are in the three files, and the
documentation gate passes on `3d6cffc0b` (`DOCUMENTATION_OK`).
