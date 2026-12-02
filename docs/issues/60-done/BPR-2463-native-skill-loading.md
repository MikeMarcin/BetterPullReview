---
schema: "implement-rfc.card.v1"
id: "BPR-2463"
title: "A skill a prompt names is loaded by the agent itself, with its supporting files; copying is the deprecated fallback"
status: "Done"
rfcs: []
depends_on: ["BPR-1900", "BPR-1916", "BPR-1918", "BPR-2304", "BPR-2370"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":false,"revision":"75608c960","reservation":"docs/issues/_reservations/BPR-2463--BPR-2463--fd36b9a805d9.json","origin":"owner, 2026-12-01: \"Lets make native skill loading the default and keep copying as a deprecated fallback setting in case the agent doesn't support it.\"","related_rfcs":["RFC-BPR-0092"],"related_cards":["BPR-1375","BPR-1900","BPR-1916","BPR-1918","BPR-2177","BPR-2242","BPR-2259","BPR-2304","BPR-2370"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6","AC7","AC8"]}
acceptance: []
---

# BPR-2463: A skill a prompt names is loaded by the agent itself, with its supporting files; copying is the deprecated fallback

## The owner's words

2026-12-01: "Lets make native skill loading the default and keep copying as a
deprecated fallback setting in case the agent doesn't support it."

This supersedes the owner's decision of 2026-11-06 ([[BPR-1916]]), copying
for every run and agent kind, made because their wrapper dropped the
settings this application passed.

## What was there

A `/name` in a prompt sent that skill's `SKILL.md` in the request and
nothing else of it. Its supporting files were "named but not available", so
a skill that says "read references/documentation.md" could not be followed.
The prompt preview said "Supporting files, named but not loaded: N".

## Change

- Core `skill_delivery`: the agent's Skills setting (`native`, the default,
  or `copy`), `decide_skill_delivery` (the route for one run and why it
  copies when it does), `plan_skill_stage` (the folder staged for a run),
  `skill_runs_commands`, `valid_skill_file_path`, `linked_skill_files` and
  `copied_skill_files`. `agent_entry::Skills` carries the setting; the
  portable settings file writes it only when it is `copy`.
- Core `inspect_claude_arguments` gains three rules: no launch gives or
  allows the `Skill` tool; a plugin comes only from the one staged folder,
  which the file tools are also given; a restricted run that stages nothing
  keeps `--disable-slash-commands` and one that stages its skills leaves it
  out.
- Application: the catalog reads a skill's supporting files (bounded),
  for the person's skills from disk and for the repository's from the base
  commit's objects. `build_agent_launch` decides the route, stages or
  copies, and records the decision on the launch request. A staged run
  gets `--add-dir FOLDER --plugin-dir FOLDER` and its request leads with
  `/bpr-skills:NAME`; a copied run gets `skill.N.text` and, new, the
  supporting files its `SKILL.md` names as `skill.N.file.M`. The decoder
  ends a staged run whose init frame does not list the staged command
  (`skills_not_loaded`), or names it when the agent's run checks are relaxed.
- Agent adapter: makes the staged folder (`bpr-skills-XXXXXX`, private,
  removed when the process ends), writes the planned files and puts its path
  in the arguments. A kept connection is reused only for the same stage.
- SQLite: `agent_entry_copied_skills`, one row per agent set to copy. An
  agent with no row, so every existing one, loads natively.
- Qt: **Skills** in an agent's settings (Load natively / Copy into the
  request (deprecated)) with one line under it saying what that kind of
  agent does; the prompt preview and the line under the prompt editor say
  which runs load a named skill and which get a copy, and what of it each
  holds.
- Fixture agent: lists a `--plugin-dir` folder's skills as commands, loads
  the one that leads a message, reads the supporting files its text names
  with a Read tool call, and says what it loaded and read.
- Docs: `docs/architecture/ai-agent-boundary.md` ("Skills a prompt names",
  the argument rules, the read-only launch), the threat model's entry and
  the Settings guide.

## Design

Which route a run takes (`core::decide_skill_delivery`):

| Run | Route | Reason |
|---|---|---|
| Claude Code with tools (a read-only run, the Agent tab) | Loaded by Claude | none |
| Claude Code without tools (Enhance, Generate comment, the Settings test, a draft sent in one request) | Copied | `tool-free` |
| Codex and the plain-text harness | Copied | `agent-kind` |
| A named skill holds `` !` `` or `` ```! `` | Copied | `runs-commands` |
| The agent is set to Copy into the request | Copied | `chosen` |

The native route is the command that leads the request, not the `Skill`
tool. Checked against installed Claude Code 2.1.319 with a loopback
stand-in for the model (no model call, a scratch home): with the `Skill`
tool and `Skill(bpr-skills:NAME)` in `--allowedTools`, every installed and
bundled skill was listed to the model, and a `Skill` use for an unnamed
personal skill loaded without asking. With no `Skill` tool, the model is
listed no skill and can load none, and `/bpr-skills:NAME` as the request's
first word loads the staged skill with its base directory.

Conservative choices made here, each the owner's to change:

- A staged skill keeps only its name and description. Its own front matter
  (`allowed-tools`, hooks, a model) is not carried: natively loaded, a
  skill's `allowed-tools` let a command in its text write a file in a
  read-only run before the model was asked anything.
- A skill that runs a command as it loads is copied, never loaded.
- The Skills setting is each agent's, beside MCP servers and Instructions.

## Acceptance

- AC1. An agent's Skills setting is Load natively unless set to Copy into
  the request (deprecated); an existing profile's agents read back native;
  the setting is stored per agent and rides the portable settings file only
  when it is copy.
- AC2. A Claude Code run with tools whose prompt names a skill stages only
  the named skills and loads them by the command that leads its request; no
  launch gives or allows the `Skill` tool, and the launch is refused if its
  own arguments break a rule.
- AC3. A staged skill's supporting files are readable by the run, for a
  personal skill and for a repository skill at the base commit; nothing the
  pull request's head changed or added is read.
- AC4. A tool-free run, a Codex run and an agent set to copy get the skill
  in the request, with the supporting files its `SKILL.md` names, within
  the size bounds; the launch records why.
- AC5. A staged skill grants no tool and runs no command while loading; a
  supporting file's path cannot leave the staged folder.
- AC6. A run whose agent did not load the staged command ends before a turn
  is spent, and says to set that agent's Skills to copy; a `Skill` tool use
  still ends a writing or read-only run.
- AC7. The agent's settings and the prompt preview say what happens for the
  agent and each kind of run.
- AC8. The fixture agent models the staged skill, and a public-path course
  runs a named skill with a supporting file through the application.

## Verification

macOS arm64, dev preset (Debug). Fixture agent and a loopback stand-in only;
no model call was made.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `core_skill_delivery` (an agent defaults to native; the setting's names), `core_agent_configuration` > `test_the_skills_setting_rides_the_agent` (written only when copy, read back, an unknown value is malformed, shown among an import's differences), `sqlite_agent_setup_storage` (a profile with no `agent_entry_copied_skills` table reads native for every agent; copy is stored per agent and read back after a restart), `qt_agent_setup_view` (Load natively by default, Copy into the request (deprecated) offered, kept by the entry) | pass |
| AC2 | `application_agent_launch` > `test_skill_references_reach_the_run`: a read-only Claude run's exact arguments are `-p --add-dir STAGE --plugin-dir STAGE` and BPR-1900's restrictions less `--disable-slash-commands`; its request leads with `/bpr-skills:technical-book-humanizer` and carries none of the skill's text; the Agent tab's run stages the same way and is given no tool. `core_claude_launch_arguments` > `test_skills_load_only_from_the_staged_folder`: `skill-tool`, `plugin-source` and `slash-commands` each refused | pass |
| AC2 | Installed Claude Code 2.1.319 with those exact arguments, a folder staged as the core plans it for two skills, and a loopback stand-in for the model: the init frame lists `bpr-skills:named-skills`; the model's request holds each skill's text once under its own base directory, lists no skill and holds nothing of the working folder; a scripted `Skill` use answers "No such tool available" | observed, no model call |
| AC3 | `application_agent_launch` (the staged folder holds `SKILL.md` and both supporting files read from disk), `repository_skill_reader` (a repository skill's supporting file is read from the base commit's objects; one past the bound is only listed; what the head changed or added is not read) | pass |
| AC3, AC8 | `application_follow_up_public_path`: a side chat round names `/fixture-item-style`; the Fixture agent answers "Loaded /bpr-skills:fixture-item-style from its staged folder. Read references/voice.md there.", the decoy skill does not reach the round, and the next question continues the session without the skill | pass |
| AC4 | `application_agent_launch`: a tool-free run copies with reason `tool-free` and keeps slash commands off; Codex copies with `agent-kind`; an agent set to copy keeps BPR-1900's exact arguments; `skill.0.file.0` is the supporting file `SKILL.md` names and an unnamed one is only listed. `core_skill_delivery` > `test_a_copy_carries_the_files_skill_md_names` (whole paths only, text only, the size bounds) | pass |
| AC5 | `core_skill_delivery` > `test_one_skill_is_staged_as_itself`, `test_several_skills_are_staged_as_one` (front matter made by the core: no `allowed-tools`, hook or model carried), `test_supporting_file_paths_stay_inside_the_folder`, `test_a_skill_that_runs_commands_is_told_apart`; `application_agent_launch` (a skill holding `` !` `` is copied, never staged) | pass |
| AC5 | Installed Claude Code 2.1.319 with the stand-in, before the fix was designed: a staged skill with `allowed-tools: Bash(echo:*) Bash(touch:*)` and `` !`touch FILE` `` wrote the file in a read-only run | reproduced; such a skill is now never staged and no staged skill carries `allowed-tools` |
| AC6 | `application_agent_launch`: an init frame without the staged command ends the run as `skills_not_loaded`; relaxed, it is named and counted as the `skill` check; a `Skill` tool use still ends a writing and a read-only run. `application_agent_finding_protocol` (the failure sweep), `qt_agent_launch_panel` | pass |
| AC7 | `qt_agent_setup_view` (the line under Skills for Claude Code, for copy, and for Codex, where the choice is greyed and reads "Copied into the request"), `qt_settings_window` and its three scales (the line under the prompt and the preview for Claude Code and for Codex; no "named but not loaded"), `application_agent_launch` (the preview's words for native, Codex and the copy setting) | pass |
| AC8 | `fixture_agent_answers` > `check_staged_skills`: the staged command in the init frame, the named supporting file read and no other, nothing loaded with slash commands off or when the command does not lead | pass |
| Regression | 236 tests in one pass: every `core_*`, the agent launch, policy, loop, setup host, follow-up, writing delivery, tour conversation and tour CLI tests, `application_review_tour_composition_public_path`, `application_enhance_comment_note_public_path`, `application_prompt_macros_public_path`, `application_drafted_tour_publication_github-com` and `_ghes`, `qt_tour_agent_session_view`, `qt_custom_agent_check`, `qt_sandbox_wrapper`, `qt_agent_footer`, `qt_prompts_page`, `qt_agent_configuration_dialogs`, `architecture_boundaries`, `architecture_boundary_contract`, `application_review_round_trip_composition_contract` (app manifest pin resealed) | pass |
| Gates | `coding-format` (clang-format 22) leaves no change; `tidy.py` on the 29 changed or new C++ sources checked reports nothing; `scripts/verify_documentation.py --root .` | pass |
| Codex | Codex CLI 0.167.0, `codex debug prompt-input` with a scratch `CODEX_HOME`: every skill under its home folders is listed to the model; `skills.config` removes one by path and nothing adds a folder | observed, no model call; Codex copies |

Renders (Cocoa, `BPR_NATIVE_LOOK=1`, windows kept off screen, light and
dark): the agent dialog for Claude Code and for Codex, in the coordinator's
scratch `renders/` folder.

## Not done here

- No real model run: whether a model follows a skill loaded this way as
  well as a copied one is not established.
- The request's text is carried twice when a skill is loaded by Claude (once
  in the `<command-args>` block it writes, once after "ARGUMENTS:"). Copying
  costs the skill's `SKILL.md` instead.
- An agent's Check does not try a staged skill; a launcher that drops the
  folder is found by the first run that names a skill.
- The `agent.run` diagnostic line does not yet say which route a run took.
