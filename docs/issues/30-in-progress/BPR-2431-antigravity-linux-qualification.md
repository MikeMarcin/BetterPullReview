---
schema: "implement-rfc.card.v1"
id: "BPR-2431"
title: "Qualify the installed Antigravity CLI on Linux"
status: "In Progress"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2429"]
priority: "P2"
platforms: ["linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2431--BPR-2432--a1dfef646543.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"split from BPR-2429 on 2026-11-29, when its macOS part closed; Linux was a named later section there","criteria":["AC01","AC02","AC03","AC04","AC05","AC06"]}
---

# BPR-2431: Qualify the installed Antigravity CLI on Linux

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md). Split from [BPR-2429](../60-done/BPR-2429-antigravity-installed-qualification.md), whose macOS course is recorded.

## Scope

The Linux share of BPR-2429, on the course macOS passed: build the lane on Linux (`~/.local/bin/agy`). Then run `scripts/antigravity_qualification.py run --scope review_context --real-home --settings-folder <absolute profile-shaped folder> --launch-arg=--include-default-customizations=false --launch-arg=--sandbox` under the account's own `HOME`. Record each scope that passes.

Linux-specific question first: where Antigravity keeps the sign-in. With a desktop keyring it may be shared between folders, as the macOS Keychain entry is. Without one it is a token file, possibly per folder. `core::antigravity_sign_in_command` names the folder off macOS (`agy acp --login --gemini-dir=FOLDER`). Confirm that, or change it, from what is observed. Sign-in is the owner's step if the folder needs its own. The checkout scope stays unqualified unless a course shows the workspace's `.agents/mcp_config.json` server does not start.

## Acceptance

- **Linux installed-runtime side of AC01 to AC06**, with the exact version and the scope that passed, recorded through `record`, or the observed reason it did not qualify.
