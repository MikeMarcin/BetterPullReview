---
schema: "implement-rfc.card.v1"
id: "BPR-2044"
title: "Treat an update control folder the user owns but cannot write as a read-only install"
status: "Done"
rfcs: ["RFC-BPR-0035"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2043--BPR-2044--459846f19aa3.json","origin":"live-freeze diagnosis, 2026-11-10, attended session 243efdc0c300f68944464fc350c097ed; evidence in docs/verification/RFC-BPR-0099.md and the v0-5-0-prerelease-targets-v1 handoff (Live-freeze correction)"}
depends_on: []
acceptance: [{"criterion":"AC1 sealed control folder is a read-only install","outcome":"pass","revision":"941e4f2a5 plus this commit's diff","evidence":{"kind":"command","detail":"ctest --preset dev -R ^release_update_transaction$ passed; sealed_control_and_held_lock asserts read_only for a sealed folder with an existing lock and for one that cannot create its lock; red check with the new branch disabled failed at 'a sealed control folder nobody holds is a read-only install'"}},{"criterion":"AC2 a lock another process holds stays busy","outcome":"pass","revision":"941e4f2a5 plus this commit's diff","evidence":{"kind":"command","detail":"same run: a separate --hold-admission process holding admission.lock yields busy in a writable folder and after the folder is sealed"}},{"criterion":"AC3 the read-only path lets the app start","outcome":"pass","revision":"941e4f2a5 plus this commit's diff","evidence":{"kind":"observation","detail":"profile_desktop starts the runtime for read_only with no startup transaction (unchanged code at begin_update_lifetime); join now returns read_only for the sealed case; the composed start on a sealed folder is run by BPR-2043's course"}},{"criterion":"format and tidy on touched C++","outcome":"pass","revision":"941e4f2a5 plus this commit's diff","evidence":{"kind":"command","detail":"_coding-standard/scripts/format_check.py and tidy.py --warnings-as-errors on macos_update_transaction.cpp and release_update_transaction_tests.cpp passed with clang-format/clang-tidy 22.1.8"}}]
---

# Treat an update control folder the user owns but cannot write as a read-only install

## Scope and acceptance

`release_update_installation::join`
(`src/adapters/update/src/macos_update_transaction.cpp`) returns
`reason::read_only` only when `initialize_control` fails. A control folder
that already exists, is owned by the running user and is private, but whose
mode no longer allows writing (as after a frozen build was sealed with
`chmod -R a-w` following its first launch), passes that check; opening
`admission.lock` for write then fails and the join reports `reason::busy`,
as if another instance held the lock.

Distinguish a lock that cannot be opened for write from a lock that another
process holds: the first is a read-only install (the update lifetime takes the
read-only path and the app starts), the second stays busy. A contract test
covers both with a sealed control folder and a held lock.

Not scheduled in any milestone; found during `v0-5-0-prerelease-targets`.
Related: [[BPR-2043]] (how a refused join is reported).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. macos_update_transaction.cpp:821-824 still returns `reason::busy` when admission.lock cannot be opened, with no separate read-only reason.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Delivery 2026-11-29

Re-confirmed on main `4545470ef` before the change: `join` returned
`reason::busy` whenever `admission_lock` failed.

`release_update_installation::join`
(`src/adapters/update/src/macos_update_transaction.cpp`) now asks
`sealed_admission` when the admission lock cannot be taken. A lock this user
cannot open for writing (`EACCES`/`EROFS`, on an existing private lock or in a
folder that cannot create one) is `reason::read_only`, so an ordinary start
takes the existing read-only path and starts without an installer. The lock is
still tested exclusively through a read-only descriptor, so a lock another
process holds stays `reason::busy`, sealed folder or not. The component
contract (`docs/architecture/release-updater.md`) says so.

Contract test `release_update_transaction`, `sealed_control_and_held_lock`,
on a `QTemporaryDir` fixture installation only:

- a lock a separate process holds in a writable control folder: `busy`;
- the same held lock after the folder is sealed (files 0400, folder 0500):
  `busy`;
- the sealed folder with nobody holding the lock: `read_only`;
- a sealed folder with no lock file and no way to make one: `read_only`;
- unsealed again: admitted.

Red check: with the new branch disabled the course fails at "a sealed control
folder nobody holds is a read-only install". The application start on a
sealed folder is exercised end to end by [[BPR-2043]]'s course.
