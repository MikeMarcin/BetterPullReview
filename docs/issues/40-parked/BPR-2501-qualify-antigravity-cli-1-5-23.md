---
schema: "implement-rfc.card.v1"
id: "BPR-2501"
title: "Qualify Antigravity CLI 1.5.23"
status: "Parked"
rfcs: ["RFC-BPR-0131"]
depends_on: []
priority: "P2"
platforms: ["mac","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2500--BPR-2501--f9545f75664f.json","origin":"BPR-2488 start-log measurement, 2026-12-03: the Linux installer offers only 1.5.23","milestone_plan":{"id":"bpr-2501-antigravity-1-5-23","path":"docs/rfcs/plans/bpr-2501-antigravity-1-5-23/milestone-plan.json"}}
parked_on: "human-review"
---

# BPR-2501: Qualify Antigravity CLI 1.5.23

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md).

## Why

`core::shipped_antigravity_qualifications()` admits 1.5.20 only (macOS arm64
and Linux x86_64, [[BPR-2429]], [[BPR-2431]]). Google's Linux installer now
offers only the latest release, 1.5.23, so a new Linux install gets a version
no record names: it opens no session (version admission, [[BPR-2488]] AC19).
[[BPR-2488]]'s start-log measurement ran 1.5.23 on WSL Ubuntu 26.04 x86_64
for that reason; sessions opened in about 1.5 s, the start log was complete
at `session/new` and the four start gates passed
(`docs/verification/BPR-2488-antigravity-start-log/linux_x86_64-1.5.23-joined.json`).
That measurement is not a qualification: it sends no prompt.

## Scope

Run the full qualification course (`scripts/antigravity_qualification.py`
`prepare`, `run`, `record`, `check`) on Antigravity CLI 1.5.23, Review context
only, BetterPullReview's own folder, `--include-default-customizations=false
--sandbox --agent=bpr-review`, on Linux x86_64 and on macOS arm64 if 1.5.23 is
offered there. `record` only an all-pass, non-fixture result; it writes
`docs/verification/antigravity-qualifications/` and the generated block of
`shipped_antigravity_qualifications()`. A failing gate is recorded under a
card folder and named here, not recorded as a qualification.

Linux needs a sign-in in the course's own folder first (the command Check
names, `agy acp --login '--gemini-dir=FOLDER'`, run by the owner; see
[[BPR-2500]]). Each real course spends the owner's Antigravity usage on about
ten harmless turns; ask before running it.

## Acceptance

- **AC1:** A 1.5.23 record exists for each platform whose course passed every
  gate, and `scripts/antigravity_qualification.py check` passes.
- **AC2:** An Antigravity CLI 1.5.23 on a recorded platform is admitted and
  shown as the qualified launch for 1.5.23; 1.5.20 stays admitted.


## Installed version and course preparation on 2026-12-13

The owner authorized one Ubuntu course in session
`9f9480a8cb6084a944568e2c7101ac08` through sequence 16.
The installed binaries report 1.5.23 on Ubuntu x86_64 and 1.5.28 on the
arm64 Mac. The Mac binary supplies no 1.5.23 evidence.

On JaegAW, `antigravity_qualification.py prepare` created a fresh synthetic
course and `probe` ran in a temporary home. The separate owner-only settings
folder contains the generated strict settings and review agent. The
wizard `a17b6c78-9767-4970-9cdd-60faf2e3ac1a`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/ubuntu/state`
is active for Antigravity’s own terminal sign-in. No model turn has been
spent. The approved course, any resulting record and the admission checks
still await that sign-in. Existing qualification checks pass with two
records, both at 1.5.20.
