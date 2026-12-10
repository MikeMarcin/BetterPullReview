---
schema: "implement-rfc.card.v1"
id: "BPR-2340"
title: "An inline comment published under load falls back to a file permalink while its comparison is not ready"
status: "Parked"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2339--BPR-2342--60dd1b567452.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215","BPR-1735"]}
parked_on: "human-review"
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"d67207936","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_filtered_comment$' (test_whole_diff); review_mutation_application_host.cpp and window_review_mutations.cpp read","detail":"The product never falls back to a file permalink because a comparison is loading. Publish needs observe_review_source, which answers nothing unless the selected diff publication is the epoch's current comparison (refused undesignated_target, draft kept); with GitHub's diff lines unread place_whole_diff_comment places nothing and the comment goes natively to its line (core_filtered_comment: 'before the diff is read nothing is placed'). The file comment with a permalink is taken only for a line GitHub's diff, once read, holds outside every hunk: the owner's decision of 2026-10-22, recorded on BPR-1735 and as RFC-BPR-0022 amendment r5. The course's file post came from the course choosing such a line, not from the product."}},{"criterion":"AC2","outcome":"pass","revision":"de142feca","evidence":{"kind":"command","command":"Windows: the row's CTest command and environment run directly (C:\\bpr-winev\\a2581\\ctest_direct.py; the row is WINDOWS_UNCONTAINED, so this is the command CTest runs), 20 runs eight at once, and 20 runs eight at once with BPR_TEST_JITTER_SEED=2340 BPR_TEST_JITTER_MAX_MS=400 BPR_TEST_TIME_SCALE=3","detail":"Windows station JaegAW (ssh aito-main-win), windows-qualification-release (Release). At main 86775024c, eight at once: 19 of 20; run 5 failed 'review.cpp is shown in Review' under the course's own unscaled 20 s wait. Fixed in de142feca (built on the station as c40de4220, the same change before a rebase): the local wait_for goes for bpr::tests::wait_for_state, and wait_until takes the scaled 60 s ceiling. At c40de4220: eight at once 20 of 20 (59.3-59.6 s each) and jittered eight at once 20 of 20 (about 241 s each), each 'inline-publish-cli-consent-tests:pass'. Logs C:\\bpr-winev\\a2581\\evidence\\d-inline1, d-inline3, d-inline4. macOS at d67207936: jittered 20/20, unjittered under load 20/20; the published course alone, jittered: 9/24 before d67207936, 24/24 after."}}]
---

# BPR-2340: An inline comment published under load falls back to a file permalink while its comparison is not ready

## Finding

`application_inline_publish_cli_consent` fails intermittently under suite
load (seen on Windows at `25e214ab5`: "a new inline draft holds its text";
it passed in the next full suite). Under load the comment is published as a
file permalink with "Its comparison is not ready" instead of on its line: the
course's rereads finish before the comparison is accepted, and the
publication takes the fallback.

## Direction (needs a product answer)

- The course should wait for the comparison after its rereads before it
  publishes.
- Whether publishing while the comparison loads should fall back to a file
  permalink at all, or wait or refuse, is the owner's to decide.

## Acceptance

- AC1. The owner's answer on the fallback is recorded and the product follows
  it.
- AC2. The course waits for the comparison it publishes against, and passes
  20 of 20 under suite load on Windows.

## Resolution (2026-12-09)

The course already waits, after its two rereads, for review.cpp's exact
comparison to be shown (`d7cab33a5`, `24a885b42`) and checks that GitHub
receives a line comment on review.cpp, not a file comment. Two races remained
in the fixture access the course writes its comment through, both fixed in
`d67207936`:

- `seed_attended_comment_draft` reported the draft held once its text was in
  the editor, while its save could still be in flight. Publish pressed then
  is refused: "Not published: your last change to this draft is still being
  saved." It now answers pending until the draft's last change is saved.
  Under seeded jitter this was the course's main failure: 15 of 24 runs of the
  published course before, 0 of 24 after.
- `shown_github_diff_lines` answered "nothing known" when a file's GitHub
  diff read could not be asked yet because the comparison was not ready. A
  course choosing its line then could take one outside GitHub's diff, which
  publishes as the file comment with a permalink: the failure this card
  names. It now answers pending. The course's comparison wait already keeps
  it off that path (48 of 48 jittered runs without this change), so this is
  defensive.

### The fallback (AC1)

There is no fallback while a comparison loads. Publish is refused, with the
draft kept, unless the comparison it was written on is the epoch's current
one; and while GitHub's diff of the file is unread the comment goes natively
to its own line. A comment becomes a file comment with a permalink only when
GitHub's diff, once read, holds its line outside every hunk, which is the
owner's decision of 2026-10-22 ([[BPR-1735]], RFC-BPR-0022 amendment r5). No
new product question arises, so none is put to the owner.

### Verification

```sh
cmake --build --preset dev --target test_inline_publish_cli_consent app_better_pull_review
# all six courses, eight at once, seeded jitter (max 400 ms, time scale 3)
BPR_TEST_JITTER_SEED=<1000..1019> BPR_TEST_JITTER_MAX_MS=400 BPR_TEST_TIME_SCALE=3 \
  QT_QPA_PLATFORM=offscreen build/dev/tests/end_to_end/inline_publish_cli_consent
ctest --preset dev -R '^(application_review_round_trip_composition_contract|architecture_boundaries)$'
cmake --build --preset dev --target coding-format-check
python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <the two changed units>
```

macOS: jittered 20 of 20, unjittered eight at once 20 of 20; the
composition contract (manifest digest resealed) and the architecture
boundaries pass; format and tidy pass.

### Windows (2026-12-10)

Station JaegAW (`ssh aito-main-win`), `windows-qualification-release`
(Release). The row is `WINDOWS_UNCONTAINED`, so its CTest command runs
unchanged from the SSH session; each run used the row's own environment.

| Revision | Runs | Result |
|---|---|---|
| main `86775024c` | 20, eight at once | 19 of 20: run 5 failed "review.cpp is shown in Review" |
| `c40de4220` (`de142feca` after rebase) | 20, eight at once | 20 of 20 (59 s each) |
| `c40de4220` | 20, eight at once, seed 2340, jitter 400 ms, time scale 3 | 20 of 20 (about 241 s each) |

The failure was the course's own wait: a local `wait_for` with a fixed,
unscaled 20 s ceiling, which eight courses at once on Windows outran while the
pull request opened. `de142feca` drops it for `bpr::tests::wait_for_state`
(60 s, scaled by `BPR_TEST_TIME_SCALE`), gives `wait_until` the same scaled
ceiling, and lowers `tests/test_waits_ratchet.json`. `verify_test_waits.py`
and the format check pass. Logs: `C:\bpr-winev\a2581\evidence\d-inline1`,
`d-inline3`, `d-inline4`.

AC1 and AC2 pass; nothing is owed.
