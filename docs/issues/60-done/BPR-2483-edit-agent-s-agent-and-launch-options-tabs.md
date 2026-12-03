---
schema: "implement-rfc.card.v1"
id: "BPR-2483"
title: "Edit agent's Agent and Launch Options tabs"
status: "Done"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480", "BPR-2481"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-options-editor-and-test", "origin": "RFC-BPR-0134 proposed card DRAFT-0005, filed 2026-12-02", "stage": "2", "criteria": ["AC02", "AC04", "AC05", "AC17"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"01d2aaebb","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_setup_view|qt_launch_quirk_courses)$'","detail":"qt_agent_setup_view test_launch_options_tab: on Launch Options, Folders --add-dir PATH, Lists of rules joined by commas, Print mode --print and Instructions In the message are kept in entry().Launch / Instructions, the argument list follows each change and equals application::preview_entry_launch for the review, changed lines carry the mark, the tab and the Agent tab's program line say the changes; order is changed through the Then, in this order list (move_order_row); writing settings Sent/Not sent kept for a custom Claude agent on the launcher Standard. The next launch uses it without restart: agent_entry_process reads the entry at each launch (launch_quirk_courses run one entry, keep another, run again through the same process: BPR-2467, 2306, 2140, 2305, 2463, 2259 before/after pairs pass)."}},{"criterion":"AC04","outcome":"pass","revision":"01d2aaebb","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_setup_view|qt_launch_quirk_courses|core_launch_profile)$'","detail":"application::inspect_entry_launches renders every kind of run (review, question, writing, drafting as the protocol makes them) under every Web search value its protocol offers and runs inspect_launch_profile and the Claude, Codex sandbox, Codex web search and Antigravity checks. Edit agent: BPR-2142's order (rules after resume) shows 'This agent's command line breaks one of BetterPullReview's launch checks, so it can't be saved', OK off, the verdict and the offending line marked with the rule's words, Shown for switched to the refused kind, Test off; Reset to Standard makes it saveable. course_bpr_2142: 'save refused: open-variadic at argument 26 (review)'; its Standard passes. agent_setup_host add_agent/update_agent refuse launch_breaks_checks too. core: a pinned part (subcommand first, stdin marker last) moved or followed by the reviewer's arguments is refused (pinned_part). Damaged rows on disk read as Standard (BPR-2481). Import and apply of a profile are BPR-2486's, which carries this check."}},{"criterion":"AC05","outcome":"pass","revision":"01d2aaebb","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^qt_agent_setup_view$'","detail":"Required parts are rendered whatever the profile says (core renderer, BPR-2479). The one hardening part, Writing settings, is offered only for a custom Claude agent on the launcher Standard (row hidden for presets and other protocols), its Not sent says what it leaves to the launcher, and the writing run's argument list is the rendered list without it. The import preview's part is BPR-2486's."}},{"criterion":"AC17","outcome":"pass","revision":"01d2aaebb","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R '^(qt_agent_setup_view|qt_agent_footer|qt_agent_configuration_dialogs)$'; frontend-design:frontend-design loaded","detail":"Agent tab: Name, Speaks, Program (+Choose), the read-only line 'Run with ARGS, standard, N changes.', Model, Effort, Scratch folder starts and Build and run tests as switch rows. Launch Options: Arguments, Check, MCP servers and Web search as segmented choices, Instructions, Skills, Strict run checks and Rely on the launcher's sandbox as switch rows, with today's values, meanings and warnings (existing dialog tests updated to the switch and segmented controls and still pass). The owner's look at both tabs is BPR-2487's AC13; a frozen fixture build and attended session were offered early."}}]
---

# BPR-2483: Edit agent's Agent and Launch Options tabs

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0005, stage 2); milestone `launch-options-editor-and-test` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Qt: Edit agent's two tabs built from the Settings pages' rows, switches and segmented choices; the Launch Options parts editor with the live argument list, Your arguments, Add arguments between, How options are written, What is sent, The agent's own tools (MCP servers, Web search) and The launcher itself; refusals named beside the offending line. Loads `frontend-design:frontend-design`.

## Acceptance

- **AC02:** An entry's order, an option's spelling, a list's form, a delivery and a hardening part's sending can each be changed on Launch Options, and the next launch of that entry is written that way without a restart.
- **AC04:** No profile, edited, imported or damaged on disk, starts a launch the core's argument checks refuse today; such a profile cannot be saved or applied, and the editor names the rule and the argument.
- **AC05:** A required part is rendered whatever a profile says; a hardening part can be not sent only by a custom agent, and that is shown on the Launch Options tab, in the argument list and in an import's preview.
- **AC17:** The Agent tab holds Name, Speaks, Program, Model, Effort, Scratch folder starts and Build and run tests, and shows the entry's arguments and its profile's name read-only under Program. Arguments, Check, MCP servers, Web search, Instructions, Skills, Strict run checks and Rely on the launcher's sandbox are on Launch Options with the values and the warnings they have today. On both tabs an on/off setting is the Settings pages' switch row and a choice among named values is their segmented choice.

## Early owner look (checkpoint)

Offered ahead of [[BPR-2487]]'s AC13, not a gate on this card. Frozen tests-on
build of `597019b4b` at `/Users/jaeger/bpr-2483-launch-options-v001.f3_vzsql`
(`--attended-launch-options-look` with the fixture agent as Work Claude, a
launcher that drops the system prompt, two changes from its Standard; the
launcher `--check` reached `ATTENDED_LAUNCH_OPTIONS_SHOWN` and started no real
agent). Attended session `7d9b50de2deec6dbff4fd04cbef858db`, state
`/Users/jaeger/.attended-review-state/launch-options-v001-2026-12-03/state`,
cursor 9, served over Tailscale; one Accept/Reject each:
`edit-agent-agent-tab`, `edit-agent-launch-options`, `edit-agent-test-window`
(revision `launch-options-v001`). Next: read from cursor 9, record the verdicts
here, rework from any Reject note, stop the host with the attended-review
`stop` and remove the root with `freeze_attended_build.py remove`.

Handed back 2026-12-03T17:31Z (cursor 36):

- `edit-agent-agent-tab`: **Accept**, no note.
- `edit-agent-launch-options`: **Reject**: "This right section we need rows 1
  and 2 to be aligned with everything else in the columns. And it would
  benefit from some alternating row background color."
- `edit-agent-test-window`: **Reject**: "This is missing the color from the
  mockups. It doesnt look as good as the mockups."

Rework in `94647414e`: the argument list is four columns for every line (change
bar, number, argument, label) with alternating rows, a tinted changed line,
violet host-made values and a green or red verdict; Test this agent follows
mockup 4B's colours. Host stopped and the v001 root removed. The two rejected
questions are asked again at revision `launch-options-v002`.

Second round: `880fb360d` also keeps the labels in view (the argument column
stretches and elides) and marks only lines outside the longest run shared with
the Standard. Frozen tests-on build at
`/Users/jaeger/bpr-2483-launch-options-v002.2i5edx17` (launcher `--check`
reached `ATTENDED_LAUNCH_OPTIONS_SHOWN`; the root's view test passes and
rendered the Now images). Attended session `bb296fecd24dfc492c789ee7293d9ee2`,
state `/Users/jaeger/.attended-review-state/launch-options-v002-2026-12-03/state`,
cursor 6, served over Tailscale; revision `launch-options-v002`, one
Accept/Reject each for `edit-agent-launch-options` and `edit-agent-test-window`,
each beside the mockup the owner chose. Next: read from cursor 6, record the
verdicts here, stop the host and remove the root.

Handed back 2026-12-03T18:23:38Z (cursor 11): `edit-agent-launch-options`
**Accept** and `edit-agent-test-window` **Accept**, no notes. Host stopped and
the v002 root removed with `freeze_attended_build.py remove`.
