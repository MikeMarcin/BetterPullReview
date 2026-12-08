---
schema: "implement-rfc.card.v1"
id: "BPR-2541"
title: "The hostile test profile and the pre-merge policy"
status: "In Progress"
rfcs: ["RFC-BPR-0136"]
depends_on: ["BPR-2535", "BPR-2536", "BPR-2537", "BPR-2538", "BPR-2539", "BPR-2540"]
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2535--BPR-2542--1258da8b832a.json", "origin": "split from RFC-BPR-0136 on 2026-12-07 after the owner's \"Accept all four\"", "criteria": ["AC06", "AC07"]}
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
