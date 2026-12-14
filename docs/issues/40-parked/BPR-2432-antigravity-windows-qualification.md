---
schema: "implement-rfc.card.v1"
id: "BPR-2432"
title: "Qualify the installed Antigravity CLI on Windows"
status: "Parked"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2429"]
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2431--BPR-2432--a1dfef646543.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"split from BPR-2429 on 2026-11-29, when its macOS part closed; Windows was a named later section there","criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC09"]}
parked_on: "human-review"
---

# BPR-2432: Qualify the installed Antigravity CLI on Windows

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md). Split from [BPR-2429](../60-done/BPR-2429-antigravity-installed-qualification.md), whose macOS course is recorded.

## Scope

First, compile and build the Windows-only lines on Windows: `current_agent_host_platform`, the supervisor's ACP grace path, and `core::valid_antigravity_settings_folder`'s drive and UNC forms. The course's process-tree checks read `ps`, so a Windows course first needs a Job Object variant. Then run the course as macOS did (`--real-home --settings-folder`, absolute `%LOCALAPPDATA%` folder, strict settings). The binary is `%LOCALAPPDATA%\agy\bin\agy.exe`. Find out where the Windows sign-in lives (Credential Manager, shared or not, or a file) and confirm `core::antigravity_sign_in_command`'s double-quoted form.

## Acceptance

- **AC09** and the **Windows installed-runtime side of AC01 to AC06**, with the exact version and the scope that passed, recorded through `record`, or the observed reason it did not qualify.


## Windows x64 on 2026-12-13

The owner authorized one synthetic course on JaegAW in session
`9f9480a8cb6084a944568e2c7101ac08` through sequence 16. The official
`%LOCALAPPDATA%\agy\bin\agy.exe` reports **1.5.29**. The Windows Release
core tests passed discovery, drive and UNC folder forms and double quoting.
The native fixture course at `e545472e5` passed Stop and input closure with
the real Windows supervisor and a child process. It distinguishes a reused
process ID by its creation time. These runs used the existing Windows
Release core and supervisor at `a0479832c`.

The first installed ACP probe with the restricted environment failed
to resolve localhost. Adding only `SystemRoot` made the same probe reach
authentication. The course now keeps the Windows supervisor's Job Object
and passes only HOME, PATH, SystemRoot, TEMP and TMP. With strict settings
in its own LocalAppData folder, the installed session returned
`-32000 Authentication required`. The startup observation opened no
session, recorded no default-folder fallback and spent no model turn.
The macOS dev run passed all 12 focused policy, launch, setup, decoder,
question, qualification and boundary tests.

The wizard `baf6c6a7-1fdc-458c-93c3-47caaf4c22e6`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/windows/state`
is active for the CLI's own sign-in. The authentication store has yet to
be established from product behavior. The approved authenticated course,
including actual cancellation, continuation and scope controls, is still
pending. No Windows scope has been admitted or recorded.
