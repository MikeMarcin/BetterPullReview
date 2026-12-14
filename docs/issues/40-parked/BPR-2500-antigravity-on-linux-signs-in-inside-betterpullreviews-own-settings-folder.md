---
schema: "implement-rfc.card.v1"
id: "BPR-2500"
title: "Antigravity on Linux signs in inside BetterPullReview's own settings folder"
status: "Parked"
rfcs: ["RFC-BPR-0131"]
depends_on: []
priority: "P2"
platforms: ["linux"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2500--BPR-2501--f9545f75664f.json", "origin": "BPR-2488 start-log measurement on WSL Ubuntu 26.04, 2026-12-03", "owner_decision": "Accepted 2026-12-12 in session 9f9480a8cb6084a944568e2c7101ac08, decision 573380c7-21f9-4f53-a9a4-30886911fd01. Separate Linux sign-in outside the app with a copyable command and Check again. No change on macOS.", "milestone_plan": {"id": "bpr-2500-linux-agent-sign-in", "path": "docs/rfcs/plans/bpr-2500-linux-agent-sign-in/milestone-plan.json"}}
parked_on: "human-review"
---

# BPR-2500: Antigravity on Linux signs in inside BetterPullReview's own settings folder

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md). Found by
[[BPR-2488]]'s start-log measurement.

## What was observed (2026-12-03)

On WSL Ubuntu 26.04 x86_64 with Antigravity CLI 1.5.23, the first
`scripts/antigravity_qualification.py start-log` run failed every session
with "Authentication required"; the start log said "You are not logged into
Antigravity". On Linux, `agy` keeps its sign-in as a file in its settings
folder (`~/.gemini/antigravity-cli/antigravity-oauth-token`, file-based
secret storage) rather than in the keychain as on macOS. The settings folder
BetterPullReview passes (`--gemini-dir=<profile folder>/antigravity-v1`)
therefore holds no sign-in, even when the user is signed in to their own
Antigravity CLI. The owner copied the token file into the course's settings
folder by hand to get the passing run
(`docs/verification/BPR-2488-antigravity-start-log/linux_x86_64-1.5.23-joined.json`).
[[BPR-2431]] saw the same in a Lima guest over SSH (no unlocked Secret
Service collection; "Using file-based token storage because SSH session
detected").

## Before the change

A real Antigravity review on a Linux machine where the user has signed in
only to their own `agy` fails to sign in. The only way through is the
signed-out Check: `agent_setup_host` (`antigravity_sign_in_detail`) names
`core::antigravity_sign_in_command`, which off macOS is
`agy acp --login '--gemini-dir=FOLDER'`, for the user to run in a terminal.
`docs/development/settings.md` ("Signing in") says the same. Nothing guides
the user there from a review that fails, and the step reads as a fault rather
than a one-time setup. Confirm what a failing review run (not Check) shows
before building.

## Accepted design (2026-12-12)

A one-time **Sign in for BetterPullReview** step on Linux, offered when Add
agent or Check finds Antigravity signed out in BetterPullReview's folder and
from the failure card of a review that failed to sign in. It runs Antigravity's
own login against BetterPullReview's folder (`agy acp --login
--gemini-dir=FOLDER`), so `agy` writes its own token into that folder.
BetterPullReview never reads, copies, moves or links the user's real token
file, and keeps RFC-BPR-0131's rule that credentials and the authentication
exchange stay outside it: the step either opens a terminal running the
command or shows it with Copy, then re-runs Check to see the sign-in land. It
says plainly that this is a separate sign-in for BetterPullReview's reviews,
done once.

The owner chose the copyable command for setup, Check and failed reviews.
Run it in a terminal. The link, code and authentication exchange stay
outside BetterPullReview. Windows qualification belongs to [[BPR-2432]].

## Alternatives considered

- **Link to the user's real token file** (a symlink or hard link from
  BetterPullReview's folder to `~/.gemini/antigravity-cli/antigravity-oauth-token`).
  Rejected as recommended: BetterPullReview would reach into the user's
  credential, a refresh in either folder rewrites the other's sign-in, and the
  start-log reader already follows no link by design.
- **No separate folder on Linux** (let Antigravity use `~/.gemini`).
  Undecided, not recommended: it gives up the isolation RFC-BPR-0131's
  qualification rests on (the user's settings override BetterPullReview's
  permissions, and the check at start refuses a fall back to the default
  folder), so every Linux launch would be unqualified.

## Acceptance

- **AC1:** On Linux with no sign-in in BetterPullReview's folder, the user is
  led to the Sign in for BetterPullReview step from Check and from a review
  that failed to sign in, and after it the next Check passes and a review
  opens a session.
- **AC2:** BetterPullReview opens, reads, copies and links no file in the
  user's own `~/.gemini`, and the token BetterPullReview's folder holds was
  written by `agy` itself.
- **AC3:** macOS behaviour (shared Keychain sign-in, no step) is unchanged.


## Direct verification on 2026-12-13

At `078a520fb` the Linux setup view, Settings and a review that lost its
sign-in use the same command, built from a permitted program and the
profile’s qualified folder. The review checks the entry again before
copying or rechecking. The terminal handles sign-in. Check sends no prompt.

- AC1. Reproduced the former vague advice and missing command first.
  On Ubuntu 26.04 x86_64 the public path now exercises a signed-out
  session, Copy command, Check again on the same entry, Settings Copy,
  a passing Check after the external state changes, and the next explicit
  question. The fixture receives no prompt before that question. All eight
  Linux checks passed, including `application_agent_antigravity_question_public_path`,
  `application_agent_antigravity_setup_public_path`, `qt_agent_setup_view`
  and `qt_agent_antigravity_fixture`. The first incremental build reused
  older objects and three tests crashed. Rebuilding all files affected by
  the changed headers fixed all three. All 11 source and test file digests
  matched the Mac checkout.
- AC2. I watched an isolated home’s dummy `.gemini` tree, including the
  dummy token, using Linux inotify. The control read generated events.
  The registered network-isolated question course passed with zero file
  events, unchanged file contents, inode and link counts. Initial direct
  invocations without the CTest environment stopped at the picker. Only
  the registered run counts. No real credential was examined. Confirming
  that the installed CLI writes its own sign-in still requires the separate
  login in [[BPR-2501]].
- AC3. All ten selected macOS checks passed, including the two application
  courses, shared sign-in without a folder argument, the composition
  contract and architecture boundaries. Both existing 1.5.20 qualification
  records passed `antigravity_qualification.py check`. No new runtime was
  admitted.

The owner’s Ubuntu sign-in wizard `a17b6c78-9767-4970-9cdd-60faf2e3ac1a`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/ubuntu/state`
is serving. It requests only the outcome of Antigravity’s own login. The
tests above use the Fixture agent and do not consume the live course.
