---
schema: "implement-rfc.card.v1"
id: "BPR-2432"
title: "Qualify the installed Antigravity CLI on Windows"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2429"]
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2431--BPR-2432--a1dfef646543.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"split from BPR-2429 on 2026-11-29, when its macOS part closed; Windows was a named later section there","criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC09"]}
---

# BPR-2432: Qualify the installed Antigravity CLI on Windows

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md). Split from [BPR-2429](../60-done/BPR-2429-antigravity-installed-qualification.md), whose macOS course is recorded.

## Scope

First, compile and build the Windows-only lines on Windows: `current_agent_host_platform`, the supervisor's ACP grace path, and `core::valid_antigravity_settings_folder`'s drive and UNC forms. The course's process-tree checks read `ps`, so a Windows course first needs a Job Object variant. Then run the course as macOS did (`--real-home --settings-folder`, absolute `%LOCALAPPDATA%` folder, strict settings). The binary is `%LOCALAPPDATA%\agy\bin\agy.exe`. Find out where the Windows sign-in lives (Credential Manager, shared or not, or a file) and confirm `core::antigravity_sign_in_command`'s double-quoted form.

## Acceptance

- **AC09** and the **Windows installed-runtime side of AC01 to AC06**, with the exact version and the scope that passed, recorded through `record`, or the observed reason it did not qualify.
