---
schema: "implement-rfc.card.v1"
id: "BPR-2349"
title: "The recent-account isolation course once could not revalidate the account after an offline restart on Windows"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2349--BPR-2350--4e2da0ee5392.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"]}
---

# BPR-2349: The recent-account isolation course once could not revalidate the account after an offline restart on Windows

## Finding

In the comprehensive Release suite at build 76 (`84208973a`, the build
copied to stable 0.5.0) on the Windows qualification PC, `application_recent_account_isolation` failed once: "FAILED: offline restart cannot revalidate account".
Run alone three times on the same build in the same interactive context it
passed each time. Not seen on macOS or the Ubuntu guest in that round.

## Next step

Log what the offline restart's revalidation waited on and why it gave up, then decide whether the course or the account lease is at fault.

## Windows round (2026-12-07): cause found, fix not yet verified on Windows

Station: JaegAW (i9-10900KF), `windows-qualification-release`, offscreen
QPA through an interactive scheduled task, `ctest -R
"^application_recent_account_isolation$"` repeated. Logs:
`C:\bpr-winev\evidence\<tag>\lasttest-<run>.log`.

| Tag | Commit (pre-rebase) | Failed runs |
|---|---|---|
| relflaky | adb14fa71 | 6 and 9 of 10 |
| relflaky2 | a9019dcba | 4 and 5 of 15 |
| relflaky4 | 8b8f4e596 (vault-state logging) | 6 of 12 |

(relflaky3, at 93201729e, failed every run on a logging fault: it read the
owner after Quit had destroyed it. 8b8f4e596 replaced that read.)

The failure is not the offline restart itself. In every failing run the
`identity-restart-read` phase imported 230 bytes of vault and exported 0. As
a result `identity-restart-offline` began with no account (status 0, no wire
refusals) and its 30 s revalidation wait timed out. relflaky4 run 6 shows
where the material went:

    vault-state: phase=identity-restart-read when=before-quit context=1 ... credential=1 refresh=1 pending=0 ... refresh_deletes=2 delete_attempts=2
    vault-state: phase=identity-restart-read when=after-quit  context=0 ... credential=0 refresh=0 pending=0 ... refresh_deletes=3 delete_attempts=3

Quit deleted the credential and its refresh slot. The orderly shutdown
(`requires_shutdown_credential_cleanup`) deletes any accepted device grant
whose binding is not yet durable (`retain_accepted_device_grants &&
!DeviceBindingDurable`). The phase ends with `switch_account` back to the
first account, and `switch_account` waited only for `session_ready`. If
Quit followed before the binding store landed, the grant was deleted, as
designed. The product behaves correctly; the course quit too early.

Fix (7a7f22231 after rebase on 3b36aaea6): `switch_account` now waits for
`device_binding_durable` after the replacement is accepted, the same wait
the device-binding courses use. The course also prints `binding-state:
durable=` as Quit begins. The format and `verify_test_waits.py` gates pass.

Remaining:
- Build the fix commit on the Windows station (`windows-qualification-release`).
- Run `application_recent_account_isolation` 20 times; expect no empty
  `vault-handoff`.
- Run it once more in a full Release suite.
- Run Debug repeats.
The owner stopped the round before the rebuild.

Debug at 8b8f4e596 (before the fix): 5 of 5 passed, 66.2-67.8 s
(`C:\bpr-winev\evidence\dbgflaky\`). The race did not reproduce in those
five runs.

## Windows verification (2026-12-08): clean, closed

Station JaegAW over `ssh aito-main-win`, checkout `C:\bpr-winev\source` at
`428692134` (main `6aed7acd3`, which contains the fix 7a7f22231, plus one
test-only commit that lets the Insights agents test compile under MSVC),
fresh `windows-dev` tree (Visual Studio 18 2026), offscreen QPA through an
interactive scheduled task owned by the run. Logs under
`C:\bpr-winev\evidence\<tag>\`.

| Run | Configuration | Result | `identity-restart-read` |
|---|---|---|---|
| `relflaky5`, `ctest -R "^application_recent_account_isolation$" -j 1`, 20 times | Release | 20/20 passed, 42.91-45.62 s | 20 × `binding-state: durable=1`, 20 × `vault-handoff: imported_bytes=230 exported_bytes=230` |
| `suite1-9`, comprehensive suite (`scripts/run_test_suite.py --profile comprehensive --jobs 4`) | Release | passed, 43.66 s | (suite output not retained for passing rows) |
| `suite2-9`, the same, run next | Release | passed, 46.07 s | `durable=1`, 230/230 (`lasttest-before-dbgflaky2.log`) |
| `dbgflaky2`, the same `ctest -R`, 10 times | Debug | 10/10 passed, 66.30-67.98 s | 10 × `durable=1`, 10 × 230/230 |

No run exported an empty vault (`exported_bytes=0` appears in none of the
logs), so the hand-off the fix waits for held in all 32 runs, against 5
failures in 37 runs before it (relflaky, relflaky2, relflaky4).
