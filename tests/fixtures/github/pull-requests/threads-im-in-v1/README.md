# Constructed Threads-you're-in pull request, version 1

Synthetic public test data, written for [[BPR-2471]]. Nothing was fetched from
GitHub, no identity is real, and none of the source is built or run.

This is [conversations-v1](../conversations-v1/README.md)'s pull request,
`bpr-fixtures/conversations#418`, read by `fixture-author`, with its review
threads changed so Discuss's Threads you're in has something to find: two of
the viewer's threads whose last post is the viewer's are outdated (`n826` and
`p168`), and the viewer has two questions nobody answered, one on a current
line (`PRRT_ti_q1`) and one outdated (`PRRT_ti_q2`). The viewer is in thirteen
of twenty-three threads: two resolved, three outdated.

The pack is conversations-v1's (`../conversations-v1/objects.pack`); this
folder holds only the read state.

## Files and how they are made

- `tests/fixtures/github/contracts/v1/threads-im-in-v1/` and `read_state.json`
  here are written by `scripts/build_threads_im_in_fixture.py`, from
  conversations-v1's contract and read state.

```sh
python3 scripts/build_threads_im_in_fixture.py .
```
