# Babysat update fixture, version 1

Synthetic public test data for RFC-BPR-0140 ([[BPR-2559]]). Nothing was
fetched from GitHub and no identity is real.

`scripts/build_returning_review_fixture.py` builds one repository,
`bpr-fixtures/babysat-update`, and two pull requests of it that `octo-reviewer`
reviewed at their first head:

| | commit |
|---|---|
| base `B0` | `9e12a358380a6720eae1af3ca954352dbbb4691e` |
| base branch tip `T` | `321afe4e1396e610af2d723f33e9d7dc8cc2c317` |
| first head `H1` (reviewed) | `4bbd0fad253c9b2c36bef16658f677480b677d3e` |
| merge of `T` into `H1` | `8ee02ef7f122910c97d65eb11ecba5aad7cd601e` |
| #31's update `H2` | `15e9fe2a8b9e2689e5d049eebc5fae46aca2df6f` |
| #32's update `H2q` | `66a2b5375e783d017a399f43bb77cd6ddae00063` |

`T` presents with vsync in `src/app/render.cpp` and lands the pull request's
own `src/app/legacy.cpp` fix by itself. Both updates merge `T` in; #31 then
ignores repeated keys in `src/input/keys.cpp` and regenerates the schema, and
#32 only regenerates the schema and extends the notes. Against my returning
point (`H1` from `B0`) each update's files are:

| file | why |
|---|---|
| `src/app/render.cpp` | the same change: the base's line merged in around it |
| `generated/schema.pb.cc` | generated: `linguist-generated` in `.gitattributes` |
| `docs/notes.md` | excluded, once the reviewer excludes it |
| `src/app/legacy.cpp` | no longer in the pull request |
| `src/input/keys.cpp` | #31 only: new to me |

`objects.pack` holds every object reachable from `H2`, `H2q` and `T`. The
contracts under `tests/fixtures/github/contracts/v1/` serve each pull request
at its first head (`babysat-update-v1`, `babysat-quiet-update-v1`) and, under
`--epoch-fixture-phase reuse`, at its update with `T` as the recorded base
(`babysat-update-later-v1`, `babysat-quiet-update-later-v1`). The `*.json`
constructions beside the pack are what the contracts were written from.

```sh
python3 scripts/build_returning_review_fixture.py tests/fixtures/github/contracts/v1
```

Two runs write the same bytes. `application_babysat_update_reasons_public_path`
runs both pull requests over both phases, and `--attended-babysat-update`
prepares the reviewer's marks for the attended look.
