# Milestones

> Generated from `milestone-plan.json`; edit the JSON, not this view.

Plan: **launch-profile-v1** · Coverage: **complete**

These are integration outcomes, not compulsory agent-launch boundaries.

## launch-rendering

Stage 1, no visible change: one pure core renderer and the built-in Standards write every Claude, Codex and Antigravity launch, argument for argument what the build before RFC-BPR-0134 writes, and the launch path renders through it.

**Work:** `BPR-2479`, `BPR-2480`

**Prerequisites:** None

**Completion:**

- core::render_launch_arguments with the Claude, Codex JSONL, Codex App Server and Antigravity ACP catalogues and Standards reproduces today's argument lists for every run kind and every offered Web search value, proven by golden lists captured from the build before the change (AC01), with BPR-2467's --add-dir=PATH / --plugin-dir=PATH spelling kept.
- The existing Claude and Codex argument checks run on the rendered list and gain the web search expectation (AC15); core::inspect_antigravity_arguments and core::antigravity_launch_standing decide what an Antigravity rendering must say and whether it is the qualified list (AC16, core part).
- build_agent_launch fills a launch_intent and renders through the entry's profile; the custom Claude agent's writing settings are not sent through Standard for a launcher rather than drop_writing_settings; Check probes render through the same path (AC03 for what exists today).
- core-only build and ctest, the focused agent/launch tests, architecture_boundaries, clang-format 22 and the documentation gate pass.

**Boundary:** src/core launch profile module and argument checks; src/application launch builder, entry process and probes; src/adapters/agent placeholder binding; tests. No Qt, store or visible change.

## launch-profile-store-and-quirks

Stage 1, no visible change: per-entry profile differences are stored and carried over, and the fixture agent emulates each historical launcher rule as a named quirk with a regression course.

**Work:** `BPR-2481`, `BPR-2482`

**Prerequisites:** launch-rendering

**Completion:**

- SQLite holds one row per entry that differs from its Standard; an unreadable row leaves the entry on Standard and Not tested and never refuses the agent list; Instructions and Skills move into Delivery with unchanged behaviour (AC12).
- The fixture agent's --fixture-quirk quirks cover each Shape row of the inventory, folding in BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER and the sandbox wrapper stub variants, and a course per Shape card runs the pre-fix command line against its quirk and sees the failure (AC08, the remedy step completing with BPR-2485).

**Boundary:** src/adapters/sqlite, src/application store port and carry-over, tests/support fixture agent and courses.

## launch-options-editor-and-test

Stage 2: Edit agent has the Agent and Launch Options tabs built from the Settings pages' controls, the parts editor with the live argument list, and Test this agent with its table and kept result.

**Work:** `BPR-2483`, `BPR-2484`

**Prerequisites:** launch-profile-store-and-quirks

**Completion:**

- Launch Options changes order, spelling, list form, delivery and a custom agent's hardening sending, and the next launch uses it without a restart; a refused profile names the rule and argument and cannot be saved (AC02, AC04, AC05).
- The Agent tab and Launch Options tab hold the settings AC17 names, with the Settings pages' switch rows and segmented choices.
- Test this agent runs on the entry's own model, states its largest number of requests, never runs unasked and reports each check separately (AC07).

**Boundary:** src/adapters/qt Edit agent, src/application test host, src/core test verdict, app composition. Loads frontend-design:frontend-design.

## antigravity-start-check

Stage 2: every Antigravity start is checked before the first prompt, a custom agent can speak Antigravity's ACP, and the standing is shown.

**Work:** `BPR-2488`

**Prerequisites:** launch-options-editor-and-test

**Completion:**

- The two RFC measurements (start log complete by session/new on 1.5.20 macOS and Linux; accepted spellings) are established through the qualification course before the check is built, or RFC-BPR-0134 is amended first.
- Every Antigravity start is refused before anything is sent when the fixture logs a fall back to the default folder, settings that did not load, the default agent or auto mode, and the reader passes booleans only (AC18).
- Speaks offers Antigravity (ACP) for a custom agent, which starts on Standard (Antigravity ACP), is shown as not qualified as written and is held to AC16, AC18 and the version admission (AC16 surfaces, AC19).

**Boundary:** src/application start-log reader, src/core admit_antigravity_start, fixture agent Antigravity mode, Qt Speaks list and standing lines.

## remedies-and-sharing

Stage 3: failures that the command line's shape causes name the setting and offer the change as one press, and launch profiles travel in Profile Settings files.

**Work:** `BPR-2485`, `BPR-2486`

**Prerequisites:** launch-options-editor-and-test

**Completion:**

- core::launch_remedies maps each reported failure to the RFC's ordered edits; Try this fix changes one run only and Keep this fix saves it with the conversation kept; a failure with no shape remedy offers no Fix and the launch report holds no path, prompt, instruction text or fixed argument unless included (AC09, AC10).
- Profile Settings version 5 carries launch and launch profiles; version 4 imports as before; an unknown part, option or form refuses the profile whole; profile arguments and placeholders are checked as the application's (AC06, AC11).

**Boundary:** src/core remedies and portable form, src/application import/export and retry, src/adapters/qt failure card and import preview.

## owner-look-and-closeout

Stage 4: the owner accepts the surfaces on a frozen tests-on fixture build, the adopted documents are amended, and RFC-BPR-0134 closes on full evidence.

**Work:** `BPR-2487`

**Prerequisites:** remedies-and-sharing, antigravity-start-check

**Completion:**

- The owner accepts the Agent tab, the Launch Options tab, the test table and the fix flow on a frozen tests-on build with the fixture agent entries, one attended question per surface (AC13).
- The amendments the RFC names are made; architecture_boundaries, the core-only preset and the documentation gate pass (AC14).

**Boundary:** Documentation, attended review, closeout verification.
