---
schema: "implement-rfc.card.v1"
id: "BPR-2488"
title: "Antigravity: the check at each start, custom agents that speak its ACP, and the standing shown"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "antigravity-start-check", "origin": "RFC-BPR-0134 proposed card DRAFT-0010, filed 2026-12-02", "stage": "2", "criteria": ["AC16", "AC18", "AC19"]}
acceptance: [{"criterion":"AC16","outcome":"pass","revision":"2bd8ca6e6","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(core_antigravity_agent|qt_agent_footer|qt_launch_quirk_courses)$'","detail":"Every rendering of an Antigravity launch under a record is checked by inspect_antigravity_arguments in render_agent_launch, so the entry process's re-render is checked too (core part BPR-2479). Launch Options shows the standing (BPR-2483); the Agent tab's scope line says 'The qualified launch for VERSION.' or 'not qualified as written ... checked each time it starts' (qt_agent_footer); the launch report says 'Antigravity launch: ...' and 'Check at start: FACT' (course_bpr_2488). Separate folder and agent spellings start cleanly on macOS 1.5.20 (measured at start only; the catalogue gains a spelling only from a full course, so it is unchanged). Measurements kept in docs/verification/BPR-2488-antigravity-start-log/ (scripts/antigravity_qualification.py start-log, unchanged since 2bd8ca6e6): macOS arm64 1.5.20 joined (owner) and separate (agent, at the owner's request), and Linux x86_64 (WSL Ubuntu 26.04) 1.5.23 joined (owner, run from a git-archive copy, sign-in token copied in by hand, see BPR-2500); every start opened in about 1.4-1.8 s with the start log complete at session/new and all four gates passing at session/new and after 10 s, so the check after session/new and before the first prompt stands and RFC-BPR-0134 needs no amendment. Accepted on the owner's 2026-12-03 instruction \"finish with these results\"; the 1.5.23 deviation is BPR-2501."}},{"criterion":"AC18","outcome":"pass","revision":"2bd8ca6e6","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(core_antigravity_agent|application_antigravity_acp_decoder|qt_launch_quirk_courses)$'","detail":"core::admit_antigravity_start after session/new and before the first prompt, for new and resumed sessions; application::read_antigravity_start_log reads only acp-server-*.log written since this start's settings, bounded, following no link, booleans only. course_bpr_2488 through agent_entry_process and the real launcher: relative-settings-folder-falls-back, settings-fail-to-load, unknown-agent-falls-back, drops-agent-option and starts-in-auto are each refused with the fact named, the session opened and no session/prompt read, and no log text in the reason or launch report. Measurements kept in docs/verification/BPR-2488-antigravity-start-log/ (scripts/antigravity_qualification.py start-log, unchanged since 2bd8ca6e6): macOS arm64 1.5.20 joined (owner) and separate (agent, at the owner's request), and Linux x86_64 (WSL Ubuntu 26.04) 1.5.23 joined (owner, run from a git-archive copy, sign-in token copied in by hand, see BPR-2500); every start opened in about 1.4-1.8 s with the start log complete at session/new and all four gates passing at session/new and after 10 s, so the check after session/new and before the first prompt stands and RFC-BPR-0134 needs no amendment. Accepted on the owner's 2026-12-03 instruction \"finish with these results\"; the 1.5.23 deviation is BPR-2501."}},{"criterion":"AC19","outcome":"pass","revision":"2bd8ca6e6","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_setup_view|qt_launch_quirk_courses)$'","detail":"Speaks offers Antigravity (ACP) (qt_agent_setup_view); a custom entry starts on Standard (Antigravity ACP), previews as not qualified as written, answers through the start check, is refused by the check's quirks, and a version no record names opens no session (course_bpr_2488). The real start log the check reads was measured complete at session/new on macOS 1.5.20 and Linux 1.5.23 (docs/verification/BPR-2488-antigravity-start-log/)."}}]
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

Built on fixture evidence; the card was parked on the two measurements until they were run (see [Measurements](#measurements-2026-12-03-owner-finish-with-these-results)).

- **AC18:** `core::admit_antigravity_start` (folder not used, settings not loaded, agent not loaded, auto mode, in the course's order) after `session/new` and before the first prompt, for new and resumed sessions; `application::read_antigravity_start_log` reads `antigravity-cli/log/acp-server-*.log` written since the settings were written for this start, bounded (16 logs, 4 MiB each), following no link, booleans only; `observe_antigravity_start_log` waits up to 2 s for lines that come late. A refusal is `agent_protocol_failure::start_refused` with the fact in `RefusalReason` and `agent_run_result::StartRefusal`. `qt_launch_quirk_courses` `course_bpr_2488`: through `agent_entry_process` and the real launcher, the fixture's `relative-settings-folder-falls-back`, `settings-fail-to-load`, `unknown-agent-falls-back`, `drops-agent-option` and `starts-in-auto` are each refused with the fact named, the session opened and no `session/prompt` read, and no log text (the fixture logs an account address) in the reason or the launch report. `application_antigravity_acp_decoder` covers the decoder and the reader; `core_antigravity_agent` the decision.
- **AC16 (surfaces):** Launch Options already showed the standing (BPR-2483); the Agent tab's scope line now says "The qualified launch for VERSION." or "not qualified as written … checked each time it starts" (`qt_agent_footer`), and the launch report says `Antigravity launch: …` and `Check at start: FACT` (`course_bpr_2488`). Every rendering of an Antigravity launch under a record is checked by `inspect_antigravity_arguments` in `render_agent_launch`, so the entry process's re-render is checked too.
- **AC19:** Speaks offers Antigravity (ACP) (`qt_agent_setup_view`); a custom entry starts on Standard (Antigravity ACP), previews as not qualified as written, answers through the start check, is refused by the check's quirks, and a version no record names opens no session (`course_bpr_2488`).
- Tests-on fixture records now name BetterPullReview's own folder and `--agent=bpr-review`, so a look exercises the check; the fixture's sessions report a `mode` option as 1.5.20 does.
- Focused dev pass: 161 of 162 agent/launch/antigravity/fixture/setup/footer/architecture tests pass; `application_large_review_launch` fails its Debug fixture responsiveness budget (nongating Debug timing, as at BPR-2479). Documentation gate and its tests pass.

**Measurements (as parked):** `scripts/antigravity_qualification.py start-log` opens sessions with no prompt and reads the start log at `session/new` and after a settle time, under `=` or separate spellings. Wizard session `7e352182-e885-4299-97fb-c6153ba3cf64`, state `.mask/sessions/wizard/bpr-2488-start-log` (course root `/Users/Shared/bpr-agy-start-log-20261203`); stopped and abandoned 2026-12-03. The results are under [Measurements](#measurements-2026-12-03-owner-finish-with-these-results).

## Measurements (2026-12-03, owner: "finish with these results")

The wizard (`7e352182-e885-4299-97fb-c6153ba3cf64`) was stopped and abandoned
by the owner; nothing was recorded into it. The results come from
`scripts/antigravity_qualification.py start-log` (unchanged since 2bd8ca6e6)
at its defaults (3 starts, 10 s settle, no prompt) with the launch arguments
`--include-default-customizations=false --sandbox --agent=bpr-review`, and are
kept, as written, in
[`docs/verification/BPR-2488-antigravity-start-log/`](../../verification/BPR-2488-antigravity-start-log).
They hold flags and timings only; no log text, path or credential.

| File | Platform | Antigravity | Spellings | Run by | Seconds to session | Complete at `session/new` | Four gates at `session/new` / settled |
|---|---|---|---|---|---|---|---|
| `macos_arm64-1.5.20-joined.json` | macOS arm64 | 1.5.20 | joined | owner | 1.82, 1.47, 1.42 | 3 of 3 | pass / pass |
| `macos_arm64-1.5.20-separate.json` | macOS arm64 | 1.5.20 | separate | agent, at the owner's request | 1.73, 1.44, 1.38 | 3 of 3 | pass / pass |
| `linux_x86_64-1.5.23-joined.json` | WSL Ubuntu 26.04 x86_64 (aito-main-win) | 1.5.23 | joined | owner | 1.49, 1.52, 1.59 | 3 of 3 | pass / pass |

The four gates are `no_default_folder_used`, `settings_loaded`,
`mode_not_auto` and `agent_loaded`; every session reported mode `default`, and
the settled read (10 s later) said nothing the `session/new` read did not.

1. **When the start log is complete: established.** On both platforms every
   line the check reads is written by the time `session/new` answers, so the
   check stays where it is (after `session/new`, before the first prompt) and
   RFC-BPR-0134 needs no amendment. The 2 s wait for late lines is now only a
   margin.
2. **Which other spellings Antigravity accepts: measured at start only.**
   Separate `--gemini-dir PATH` and `--agent NAME` start cleanly on macOS
   1.5.20. As the RFC requires, a spelling enters the catalogue only from a
   full qualification course, so the catalogue is unchanged and a profile
   still has no Antigravity spelling to choose.

**Deviations, accepted by the owner's "finish with these results":**

- **Linux ran 1.5.23, not 1.5.20.** The Linux installer offers only the
  latest release. 1.5.23 has no qualification record, so the measurement
  stands for the start log's timing on Linux, not for a qualified version;
  qualifying 1.5.23 is [[BPR-2501]].
- **Linux ran from a copy, not a checkout:** `scripts/antigravity_qualification.py`,
  `src/core/src/antigravity_review_scope.cpp` and
  `docs/verification/antigravity-qualifications/`, taken by `git archive` of
  HEAD.
- **Linux ran joined spellings only;** separate spellings were measured on
  macOS.

**Linux finding (filed as [[BPR-2500]]):** the first Linux run failed every
session with "Authentication required" (log: "You are not logged into
Antigravity"). On Linux `agy` keeps its sign-in as a file in its settings
folder (`~/.gemini/antigravity-cli/antigravity-oauth-token`, file-based
secret storage) rather than in the keychain as on macOS, so the settings
folder BetterPullReview passes (`--gemini-dir`) holds no sign-in. The owner
copied the token file into the course's settings folder by hand for the
passing run. As shipped, a real Antigravity review on Linux would fail to
sign in; the check at start is not at fault (the session never opens).

**Not done here:** the remedies the RFC lists for "did not use the settings folder" / "did not load the review agent" (folder first after `acp`, agent last) are not offered yet; on Standard both are already in place, so no edit would be offered. A Test this agent row for Antigravity (the Restrictions column) is not built: Antigravity's test remains its check at each start.
