# Constructed bot-threads pull request, version 1

Synthetic public test data, written for [[BPR-2504]]. Nothing was fetched from
GitHub, no identity is real, and none of the source is built or run.

This is [conversations-v1](../conversations-v1/README.md)'s pull request,
`bpr-fixtures/conversations#418`, read by `fixture-author`, with five review
threads added by two made-up GitHub Apps, `fixture-lint` and
`fixture-coverage`, whose logins carry `[bot]` as the read gives a GitHub
App's account:

- three threads only the bots wrote in: `PRRT_bt_lint1` (one warning),
  `PRRT_bt_cov1` (two bots) and `PRRT_bt_lint2` (resolved);
- `PRRT_bt_mixed1`, a bot's warning that `jiayin` answered;
- `PRRT_bt_ghost1`, a bot's note answered by a deleted account (a null
  author, which GitHub shows as ghost).

[[BPR-2576]] adds two comments on the pull request itself, on no file: one by
`jiayin` and one by `fixture-lint`, so Discuss's List has a person's and a
bot's row for a comment not on a file.

Threads' Hide bot threads hides the first three and keeps the other two, and
every one of conversations-v1's twenty-one threads. The pull request has
twenty-six threads.

The pack is conversations-v1's (`../conversations-v1/objects.pack`); this
folder holds only the read state, with the new threads read to their end.

## Files and how they are made

- `tests/fixtures/github/contracts/v1/bot-threads-v1/` and `read_state.json`
  here are written by `scripts/build_bot_threads_fixture.py`, from
  conversations-v1's contract and read state.

```sh
python3 scripts/build_bot_threads_fixture.py .
```
