# Local secret scanning

This is opt-in developer tooling. It uses the shared `secret-scan` skill, which
MASK installs with the other skills. No scan is registered with GitHub Actions,
CMake, CTest, the normal Python tests or `scripts/run_test_suite.py`.

## Set up and scan

In a new checkout, run `mask register`, then:

```sh
python3 -B .agents/skills/secret-scan/scripts/secret_scan.py setup
python3 -B .agents/skills/secret-scan/scripts/secret_scan.py install-hook
```

`setup` downloads the pinned BetterLeaks once per user. The hook scans what is
staged, in every worktree that selects the skill. To scan everything tracked and
all history:

```sh
python3 -B .agents/skills/secret-scan/scripts/secret_scan.py all
```

Status **0** is clean, **1** means findings and **2** means the scan is
incomplete, which is never a pass. The skill's guide covers what each scan reads
and how to handle a finding.

To replace the hook of the earlier BetterPullReview wrapper, first run
`python3 scripts/betterleaks.py hook-remove` from a revision that still has it.
Otherwise `install-hook` refuses, because that hook set `core.hooksPath`.

## Project rules and exceptions

The [project config](../../.mask/skill-config/secret-scan/config.toml) is the only
addition to the pinned detectors.

`local-review-session-url` detects authenticated loopback review URLs. It treats the
complete URL as the secret, because capturing only the token let a placeholder
filter hide it. Keep these URLs in external session state. Tracked handoffs should
contain a session ID, state directory and lifecycle status.

The 35 exceptions came from a review of the first 59 working-file findings. Each
names exact values in one exact file:

- Synthetic URI userinfo in rejection and redaction tests and hostile Markdown.
- Three fabricated BPR-1373 account canaries and one punctuation credential used by
  the redaction contract.
- Deterministic idempotency identifiers and publication-journal identity digests,
  which are not authentication keys.
- Source and frozen-candidate SHA-256 records, and a documented digest prefix of a
  synthetic registered-device grant.

The first byte of each value is written as an escape, so the config does not
itself contain a token-shaped value. Do not add file-wide ignores, disable a rule or
baseline the repository to obtain a pass.

## Known history findings

History keeps findings for an old loopback review URL in
`docs/issues/_checkpoints/BPR-1575/handoff.json` and
`docs/issues/_checkpoints/BPR-1576/handoff.json`. It is one retired session
credential in two historical blobs, and it has no exception, so a history scan
returns 1. The [remediation record](betterleaks-history-remediation.md) documents
its retirement and a separately verified clean-history candidate. That candidate
is in the ignored `.cache/betterleaks/`, so do not delete the folder as old cache.

The separate [GitHub hosted-content audit](../security/github-content-audit-2026-10-19.md)
covers release assets and hosted metadata. It does not clear publication.
