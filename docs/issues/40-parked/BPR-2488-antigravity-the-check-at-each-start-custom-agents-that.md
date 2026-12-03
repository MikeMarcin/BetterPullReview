---
schema: "implement-rfc.card.v1"
id: "BPR-2488"
title: "Antigravity: the check at each start, custom agents that speak its ACP, and the standing shown"
status: "Parked"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "antigravity-start-check", "origin": "RFC-BPR-0134 proposed card DRAFT-0010, filed 2026-12-02", "stage": "2", "criteria": ["AC16", "AC18", "AC19"]}
parked_on: "human-review"
---

# BPR-2488: Antigravity: the check at each start, custom agents that speak its ACP, and the standing shown

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0010, stage 2); milestone `antigravity-start-check` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The host reads Antigravity's start log in BetterPullReview's own settings folder after `session/new` and before the first prompt and passes booleans only to `core::admit_antigravity_start`; the fixture writes the start log and gains the fall-back quirks; Add agent's **Speaks** offers Antigravity (ACP); the standing (qualified / not qualified as written) on Launch Options, the review's scope line and the launch report.

## Prerequisites (measurements, not owner questions)

The RFC leaves two measurements to this card; establish both before building the check at start, against a real Antigravity CLI 1.5.20 run by the qualification course (never from an implementer milestone that may not run a real agent):

1. **When the start log is complete.** That Antigravity 1.5.20, on macOS and on Linux, has written every line the check reads by the time `session/new` answers. If a line comes later, the check moves to the earliest point at which all are written, and RFC-BPR-0134 is amended first if that point is after a prompt.
2. **Which other spellings Antigravity accepts.** The catalogue starts with the record's own spellings (BPR-2479) and gains another only from a course run with it. Until then a profile can reorder Antigravity's parts and add its own arguments, and has no spelling to choose.

## Acceptance

- **AC16:** An Antigravity launch is started only when its rendered arguments say what the admitted record says: `acp`, the host's settings folder once, each of the record's options once with its value, and nothing that contradicts them, in any order and spelling the catalogue allows. A profile that drops, repeats or contradicts one cannot be saved. The Launch Options tab, the review's scope line and the launch report say whether the launch is the qualified one or is not qualified as written. (Surfaces here; the core check and standing are BPR-2479's.)
- **AC18:** Every Antigravity start, qualified or not, is checked before the first prompt is sent. A fixture that logs a fall back to the default folder, settings that did not load, the default agent, or `auto` mode is refused with that fact named and nothing sent, and the reader passes on booleans only.
- **AC19:** A custom agent can be added that speaks Antigravity's ACP. It starts on Standard (Antigravity ACP), is shown as not qualified as written, and is held to AC16, AC18 and the version admission that Antigravity CLI added as itself has.

## Progress (2026-12-03, commit 2bd8ca6e6)

Built on fixture evidence; the two measurements are still the owner's to run, so the card is parked on them.

- **AC18:** `core::admit_antigravity_start` (folder not used, settings not loaded, agent not loaded, auto mode, in the course's order) after `session/new` and before the first prompt, for new and resumed sessions; `application::read_antigravity_start_log` reads `antigravity-cli/log/acp-server-*.log` written since the settings were written for this start, bounded (16 logs, 4 MiB each), following no link, booleans only; `observe_antigravity_start_log` waits up to 2 s for lines that come late. A refusal is `agent_protocol_failure::start_refused` with the fact in `RefusalReason` and `agent_run_result::StartRefusal`. `qt_launch_quirk_courses` `course_bpr_2488`: through `agent_entry_process` and the real launcher, the fixture's `relative-settings-folder-falls-back`, `settings-fail-to-load`, `unknown-agent-falls-back`, `drops-agent-option` and `starts-in-auto` are each refused with the fact named, the session opened and no `session/prompt` read, and no log text (the fixture logs an account address) in the reason or the launch report. `application_antigravity_acp_decoder` covers the decoder and the reader; `core_antigravity_agent` the decision.
- **AC16 (surfaces):** Launch Options already showed the standing (BPR-2483); the Agent tab's scope line now says "The qualified launch for VERSION." or "not qualified as written … checked each time it starts" (`qt_agent_footer`), and the launch report says `Antigravity launch: …` and `Check at start: FACT` (`course_bpr_2488`). Every rendering of an Antigravity launch under a record is checked by `inspect_antigravity_arguments` in `render_agent_launch`, so the entry process's re-render is checked too.
- **AC19:** Speaks offers Antigravity (ACP) (`qt_agent_setup_view`); a custom entry starts on Standard (Antigravity ACP), previews as not qualified as written, answers through the start check, is refused by the check's quirks, and a version no record names opens no session (`course_bpr_2488`).
- Tests-on fixture records now name BetterPullReview's own folder and `--agent=bpr-review`, so a look exercises the check; the fixture's sessions report a `mode` option as 1.5.20 does.
- Focused dev pass: 161 of 162 agent/launch/antigravity/fixture/setup/footer/architecture tests pass; `application_large_review_launch` fails its Debug fixture responsiveness budget (nongating Debug timing, as at BPR-2479). Documentation gate and its tests pass.

**Measurements (pending, owner):** `scripts/antigravity_qualification.py start-log` opens sessions with no prompt and reads the start log at `session/new` and after a settle time, under `=` or separate spellings. Wizard session `7e352182-e885-4299-97fb-c6153ba3cf64`, state `.mask/sessions/wizard/bpr-2488-start-log` (course root `/Users/Shared/bpr-agy-start-log-20261203`). Until measurement 1 is in, the 2 s wait stands in for "complete by `session/new`"; if Antigravity writes a checked line later than that, every real start would be refused, and RFC-BPR-0134 is amended first. Measurement 2's separate spellings are measured at start only; a catalogue spelling still needs a full course.

**Not done here:** the remedies the RFC lists for "did not use the settings folder" / "did not load the review agent" (folder first after `acp`, agent last) are not offered yet; on Standard both are already in place, so no edit would be offered. A Test this agent row for Antigravity (the Restrictions column) is not built: Antigravity's test remains its check at each start.
