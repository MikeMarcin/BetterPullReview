---
id: "RFC-BPR-0134"
title: "An agent's command line is an editable launch profile, so a launcher's rule change is a setting and not a release"
status: "Proposed"
metadata: {"origin":"owner mandate 2026-12-02 (verbatim below), after BPR-2467","inspected_revision":"9f6735f7f","design_skill":"frontend-design:frontend-design loaded for the surfaces and their wording","attended_review":{"session":"86704c210ea3044ee5c13c78e9e8b97e","state":"~/.mask/attended-review-sessions/bpr-launch-profile-mockups-20261202","status":"prepared 2026-12-02; twelve questions ready, none answered","design_copy":"design/ inside the state directory: the mockup sources, their HTML and the rendered images"},"cards":"none allocated; the proposed breakdown uses DRAFT ids","open_questions":8}
depends_on: ["RFC-BPR-0011", "RFC-BPR-0092", "RFC-BPR-0104", "RFC-BPR-0107"]
---

# An agent's command line is an editable launch profile, so a launcher's rule change is a setting and not a release

The owner, 2026-12-02, verbatim:

> We need a better solution for supporting these custom agents, these fickle
> argument orderings should be configureablr so we don't need a new build
> release just because a wrapper changed some rule. Put a deep worker on
> designing a UX that would let us have handled any of the old wrapper
> regressions in a clean way and that will still be easy to set up for the
> current known behavior

This is a draft. It changes no product source. Every observation was read at
`9f6735f7f`; code is named by function rather than by line. Eight questions
for the owner are listed under [Open questions](#open-questions-for-the-owner);
the parts of the design each one decides are marked where they appear.

## Problem and grounded current behavior

### A launcher is a second program with its own rules

A Claude or Codex agent entry can name a **Program** that is not the agent
itself but a launcher that runs it: a sandbox, a managed-environment wrapper,
a corporate gateway ([[BPR-1301]], [[BPR-1753]]). BetterPullReview writes one
command line and the launcher reads it before the agent does. Some launchers
read it for folders to expose, some insist on their own option first, some
always add `-p`, some replace `--settings`, and they change between versions.

### The command line is compiled

How BetterPullReview writes its arguments is C++ in three places, and the
final list exists only after all three have run:

- `application::build_agent_launch`
  ([agent_launch.cpp](../../src/application/src/agent_launch.cpp)) writes the
  protocol's arguments in one fixed order, with fixed spellings
  (`claude_writing_restrictions`, `claude_read_only_restrictions`,
  `codex_read_only_arguments`, `claude_skill_stage_arguments`,
  `append_claude_grant`, `claude_folder_option` in
  [agent_launch.hpp](../../src/application/include/bpr/application/agent_launch.hpp)).
- `application::agent_entry_process::run`
  ([agent_program_resolution.cpp](../../src/application/src/agent_program_resolution.cpp))
  puts the entry's fixed arguments in front and, for a custom Claude agent,
  takes this app's `--settings` pair back out (`drop_writing_settings`,
  [[BPR-2259]]).
- The agent adapter
  ([agent_process_launcher.cpp](../../src/adapters/agent/src/agent_process_launcher.cpp))
  replaces `{bpr-skill-stage}` where it ends an argument and inserts Codex's
  `--cd PATH` at an index counted from the `exec` subcommand
  (`agent_launch_request::CodexExecArgument`).

The core checks the result of the first step only
(`core::inspect_claude_arguments`, `core::inspect_codex_sandbox_arguments`,
[agent_run_policy.cpp](../../src/core/src/agent_run_policy.cpp)). Those checks
are semantic: `values_of` and `plugins_as_expected` read `--add-dir PATH` and
`--add-dir=PATH` alike, and since [[BPR-2306]] the several-values rule does not
depend on where `-p` stands. So the core already does not care how the line is
shaped. Only the builder does.

### The check launches a different command line from a run

Setup's **Check** for an added Claude agent runs `build_claude_stream_probe`:
`-p`, the tool-free writing restrictions and the format options, in an empty
folder. It carries no scratch folder, no skills folder, no grant rules and no
instructions. [[BPR-2467]] is the result: Check passed and every review run
failed, because the argument that moved the working folder (`--add-dir PATH`)
is one Check never writes. [[BPR-2348]] and [[BPR-2320]] are the same class:
Check assembled its own program and working folder and got them wrong.

### Each launcher rule became one more field or one more release

The **Edit agent** dialog
([agent_entry_dialog.cpp](../../src/adapters/qt/src/agent_entry_dialog.cpp))
has grown a control per launcher lesson: **Instructions** (System prompt or In
the message, [[BPR-2140]]), **Skills** (Load natively or Copy,
[[BPR-2463]]), **Strict run checks** ([[BPR-1918]]), **Rely on the launcher's
sandbox** ([[BPR-2307]]). Everything else needed a build.

### Inventory

Every card found by searching `docs/issues/` (all lanes) and `git log` for
wrapper, launcher, `--add-dir`, `--plugin-dir`, `--cd`, argument order and
sandbox, where a launcher or an argument rule broke or shaped a launch. Class
says where the rule lives:

- **Shape**: how the same request is written (order, spelling, which of two
  equivalent forms, whether a hardening option is sent).
- **One path**: a check or probe that built its own launch instead of the
  run's.
- **Reading**: what BetterPullReview accepts in the agent's reply.
- **Capability**: who enforces a limit.

| Card | Date | What broke or was learned | Class |
|---|---|---|---|
| [[BPR-1301]] | 10-06 | Origin: a Program that runs Claude for the reviewer; no `PATH` search before it | context |
| [[BPR-1375]] | 10-09 | `--bare` on tool-free runs never read a Claude account sign-in: every writing run "Not logged in" | Shape (hardening option) |
| [[BPR-1769]] | 10-26 | Setup's check ignored the saved launcher's fixed argument (`--no-extra-output`); Reset brought the old launcher back | One path |
| [[BPR-1827]] | 10-29 | The decoder refused frames a current Claude writes, and a launcher's banner line | Reading |
| [[BPR-1891]] | 11-06 | A managed machine's built-in plugin in the init frame refused every writing run | Reading |
| [[BPR-1896]] | 11-06 | A launcher's own `--settings` replaced this app's (Claude keeps the last); auto-memory came back and the run was refused | Reading |
| [[BPR-1899]] | 11-06 | A thinking block in a writing answer refused the run | Reading |
| [[BPR-1912]], [[BPR-1918]] | 11-06 | A launcher's permission rules let `awk` run; the read-only run ended. Strict run checks became a custom agent's opt-out | Reading, Capability |
| [[BPR-1916]] | 11-06 | The launcher dropped the settings that carried skills; skills were copied into every request | Shape (delivery) |
| [[BPR-2140]] | 11-12 | The launcher dropped `--append-system-prompt-file`; inline form, and In the message as the fallback | Shape (delivery) |
| [[BPR-2142]] | 11-12 | Options that take several values took the prompt; they were moved before `-p`, each closed by another option. A 401 was not read as a sign-in failure | Shape (order), Reading |
| [[BPR-2178]] | 11-13 | The launcher needed `-p` first, or answered 401; `--version` and `--help` fail because it always runs `-p` | Shape (order), One path |
| [[BPR-2242]] | 11-16 | `--setting-sources ""` on restricted runs hid the sign-in the launcher keeps in the user's settings: Agent tab answered, Draft Tour 401 | Shape (option value) |
| [[BPR-2259]] | 11-18 | This app's `--settings` replaced the custom agent's own, and its sign-in with it | Shape (hardening option) |
| [[BPR-2304]] | 11-19 | The second harness audit's rules moved into core checks | the safety net |
| [[BPR-2305]] | 11-19 | Codex through a launcher: config warnings before `turn.started` refused the stream; `developer_instructions` dropped; granted writes failed | Reading, Shape (delivery), Capability |
| [[BPR-2306]] | 11-19 | `-p` first after all; RFC-BPR-0104 AC11 amended to allow it | Shape (order) |
| [[BPR-2307]] | 11-19 | Codex's sandbox nested in the launcher's: Rely on the launcher's sandbox | Capability |
| [[BPR-2320]] | 11-20 | A custom Codex agent's Check probe had no working folder and never started | One path |
| [[BPR-2348]] | 11-21 | Check ran a shim found on `PATH`, not the entry's Program; the launcher got its own options twice ("must be the first argument") | One path |
| [[BPR-2440]] | 11-30 | A sandbox launcher ran Claude in another folder; the review had no code and nothing noticed | Reading (a check was added) |
| [[BPR-2441]] | 11-30 | Codex JSONL needs the folder as `--cd`, which a launcher must pass on | Shape (option) |
| [[BPR-2463]] | 12-01 | Skills loaded by the agent from `--add-dir F --plugin-dir F`; Copy kept as the fallback | Shape (delivery) |
| [[BPR-2467]] | 12-02 | A separate `--add-dir PATH` followed by an option moved Claude's working folder: every scratch or skills run refused | Shape (spelling) |

Three orders shipped in three weeks: the several-valued options before `-p`
([[BPR-2142]]), `-p` first ([[BPR-2306]]), and `-p` first with the folders
joined ([[BPR-2467]]). The second needed an amendment to an adopted RFC
because an acceptance criterion had pinned the first.

## Proposed behavior and boundaries

### Decision

How BetterPullReview writes an agent's command line becomes data: a **launch
profile** kept with the agent entry. The core still decides **what** a launch
must say (print mode, which folders, which rules, which restrictions, the
instructions, the model). The profile decides only **how it is written**:
the order of its parts, the spelling of each option, which of the equivalent
ways a thing is delivered, and whether an optional hardening option is sent.
One pure core function renders the argument list from the two. The checks
that exist today run on the rendered list, unchanged, at save and at every
launch.

Three things follow, and they are the RFC:

1. A launcher that changes a rule is answered by changing a setting, or by
   importing a profile someone else made. No build.
2. Check, the preview and a run come from the same renderer and the same
   entry, so none can disagree with another.
3. A failure whose cause is the command line's shape names the setting and
   offers the change as one press.

### What a profile can say

The core keeps one **catalogue** per protocol: the parts a launch is made of,
and for each option its names, how many values it takes and the forms the
agent accepts. A profile refers to the catalogue by stable id and can say
nothing the catalogue does not list.

A **part** is one unit of meaning. For Claude stream JSON the catalogue is
(ids, what today's launch writes, and what a profile may change):

| Part | Writes today | A profile may |
|---|---|---|
| `fixed` | The entry's own **Arguments** | nothing: always first, written as typed |
| `print` | `-p` | move it; write `--print` |
| `skills-folder` | `--add-dir=F --plugin-dir=F` | move it; choose the folder spelling |
| `scratch-folder` | `--add-dir=F` | move it; choose the folder spelling |
| `grant-rules` | `--allowedTools R…`, `--disallowedTools D…` | move it; write the rules one per argument or joined by commas; `--allowed-tools` |
| `restrictions` | The tool-free or read-only set (`--tools`, the allow and deny lists, `--permission-mode`, `--disable-slash-commands`) | move it; list form |
| `mcp-off` | `--strict-mcp-config --mcp-config {…}` | move it; spelling |
| `settings-read` | `--setting-sources user` | move it; spelling |
| `writing-settings` | `--settings {…}` (hooks, auto-memory, built-in plugins off) | move it; **not send it** (a custom agent only) |
| `session` | `--no-session-persistence`, `--resume ID` | move it; spelling |
| `instructions` | `--append-system-prompt TEXT` | move it; spelling; deliver in the message instead |
| `format` | `--input-format stream-json --output-format stream-json --verbose` | move it; spelling |
| `model` | `--model M`, `--effort E` | move it; spelling |
| `yours` | nothing | up to 4 more groups of arguments the reviewer writes, placed between any two parts (question 3) |

Codex JSONL has `fixed`, `subcommand` (`exec --json`), `work-folder`
(`--cd PATH`; also `-C PATH`, `--cd=PATH`, or not sent), `model`,
`untrusted-project`, `restrictions`, `mcp-off`, `sandbox`, `instructions`,
`session` and `stdin-marker` (`-`, always last). Codex App Server has
`fixed`, `subcommand`, `untrusted-project`, `mcp-off` and `sandbox`; the rest
of its launch is protocol messages, which a profile does not touch.

A profile holds, all optional, each overriding its base:

```text
launch_profile
  Schema        1
  Protocol      claude_stream_json | codex_jsonl_exec | codex_app_server
  Base          the built-in it starts from, and that built-in's revision
  Order         part ids, first to last
  Options       option id -> { name: one of the catalogue's names,
                               value: separate | joined ("=")
                               list:  one per argument | commas }
  Parts         part id -> { send: yes | no }        hardening parts only
  Delivery      instructions: system prompt | message
                skills:       loaded by the agent | copied
  Yours         [ { after: part id, arguments: [ … ] } ]
  Name, Note    free text for the person; never interpreted
```

**Stored as differences.** An entry keeps its base's id and only what differs.
An entry that differs in nothing follows its base, so it changes when a
release improves the built-in. A part a later release adds takes its place
from the built-in's order; a profile never has to know it.

**The question never moves.** The prompt and the pull request's material go
to the agent's standard input, as today. No profile can put them on the
command line (question 8).

**`yours` and placeholders (question 3).** A reviewer's own arguments may hold
`{workspace}` or `{scratch}` where one ends an argument
(`--workdir={workspace}`). The agent adapter replaces them at launch the way it
replaces `{bpr-skill-stage}` today; Codex's `--cd` becomes the same
replacement instead of an index. Both values are folders the host made; no
pull request text, question or model output reaches an argument. This is the
one way to tell a launcher that ignores the process's working folder
([[BPR-2440]]) where to start.

### Built-in profiles: no configuration

| Built-in | Used by | Differs from today |
|---|---|---|
| Standard (Claude Code) | Claude Code added as itself | in nothing |
| Standard for a launcher (Claude) | every custom Claude agent | in nothing: it is Standard with `writing-settings` not sent, which is what `drop_writing_settings` does today |
| Standard (Codex JSONL), Standard (Codex App Server) | Codex entries, popular and custom | in nothing |
| Standard (Antigravity ACP) | Antigravity CLI added as itself (RFC-BPR-0131) | in nothing |

A new or carried-over entry is on its Standard and its dialog shows one quiet
row. Nothing has to be read, chosen or tested. Each built-in has a revision
number; the release that changes one says so in its notes.

Standard launches are, argument for argument, what the build before this RFC
writes, for every kind of run. Where one order cannot reproduce two kinds of
run (today `--setting-sources user` stands before the format options on a
restricted run and last on an Agent tab run in a checkout), the catalogue is
split until it can. No launch's order changes as a side effect of this RFC.

### What a profile cannot do

- **It cannot weaken a refusal.** `core::inspect_claude_arguments` and
  `core::inspect_codex_sandbox_arguments` run on the rendered list, after the
  `fixed` part, for every profile. They read meaning, not position or
  spelling, and they read every name in the catalogue. A profile whose
  rendering breaks a rule for any kind of run cannot be saved or imported,
  and the editor names the rule and the argument. A launch that breaks one is
  not started, as today (`unsafe_arguments`).
- **It cannot rename or invent an option.** Names come from the catalogue, so
  the checks always recognise what was written.
- **It cannot drop a required part.** Print mode, the folders a run was
  granted, the grant's rules, the restrictions, MCP off where MCP is off and
  the user-only settings source are rendered whatever the profile says. Only
  a part the catalogue marks as hardening may be not sent, only by a custom
  agent (question 6), and the choice is listed wherever the profile is shown.
- **Its own arguments are checked too.** Arguments under `yours` are part of
  the checked list: `--setting-sources project` written there is refused as
  it would be from the builder. The leading `fixed` part stays the reviewer's
  and unchecked, as today.
- **It does not hold a capability.** MCP servers, Strict run checks, Rely on
  the launcher's sandbox, Build and run tests, web search (RFC-BPR-0132)
  stay the entry's own settings with their own warnings and their own ticks
  on import. A profile cannot carry or change them.
- **It does not touch what is read back.** The init-frame checks (tools, MCP
  servers, the working folder, the staged skills), the read-only tool
  decisions and the decoders are the core's and the host's, compiled, and the
  same for every profile.

### One way to build a launch

The core gains a `launch_intent` (what this run needs: its kind, folders,
rules, restriction set, instructions, model, session) and
`render_launch_arguments(profile, intent)`, which returns the arguments and,
for each, the part it came from. `build_agent_launch` fills the intent and
calls it. `agent_entry_process` resolves the entry's profile and passes the
`fixed` part in; it no longer edits arguments. The agent adapter only binds
placeholders. Check, the model catalogue request, the preview and every run
kind go through that path with the entry's own Program.

### The surfaces

`frontend-design:frontend-design` was loaded for these. They use the
application's own palette, type and controls (RFC-BPR-0085); nothing here asks
for a new look. The one thing given weight is the **argument list**: every
argument on its own numbered line, because where one argument ends and the
next begins is exactly what a launcher trips over, and a wrapped command
string hides it. Everything around it stays quiet. An action keeps one name
from button to result (Test this agent, Tested; Try this fix, Keep this fix).
A failure says what happened and what to change, in that order.

The wireframes below draw one arrangement of each surface. Which arrangement
is built is the owner's choice between rendered mockups, asked in attended
review `86704c210ea3044ee5c13c78e9e8b97e` (state
`~/.mask/attended-review-sessions/bpr-launch-profile-mockups-20261202`,
prepared 2026-12-02, not yet answered). Each mockup shows the surface with no
configuration and with the [[BPR-2467]] fix as one change. The eight open
questions are asked in the same review, one each.

| Surface | Alternatives | Recommended |
|---|---|---|
| Where the setting lives in Edit agent | A one row; B a "Through a launcher" fold; C a Command line tab inside the dialog | A |
| The command line editor | A parts list with a live argument list; B one template line with filled-in slots; C a guided form of what the launcher needs | A |
| A failed run offers the fix | A try the fix, then keep it; B one press fixes and asks again; C explain and link to the setting | A |
| Test this agent | A a checklist, one command line at a time; B a table of the command lines tried; C guided steps of test, fix and keep | B |

Wireframes 1, 2 and 4 below draw the recommended alternative. Wireframe 3
draws the checklist; the recommendation for that surface is the table, which
shows the same six checks as columns and each command line tried as a row. An
answer that differs from a wireframe replaces it here before cards are
allocated.

**1. Edit agent: one row.** Between Arguments and Check.

```text
 Edit agent
 ─────────────────────────────────────────────────────────────────
  Name           [ Work Claude                                  ]
  Speaks         [ Claude Code (stream JSON)                  ▾ ]
  Program        [ /opt/acme/bin/sandbox-run        ] [ Choose… ]
  Arguments      [ --no-extra-output                            ]
                 [ --skip-skills-upgrade                        ]

  Command line   Standard for a launcher              [ Change… ]
                 Tested today at 14:02 with Claude Code 2.1.322.
                                               [ Test this agent ]

  Check          [ --version                                    ]
  Model          [ Empty: the agent's own default               ]
  …
```

With changes the row reads `Standard for a launcher, 2 changes`. When a
hardening part is not sent it adds `BetterPullReview's writing settings are
not sent.` Instructions and Skills leave the dialog for the editor below
(question 2).

**2. Command line editor.** Choices on the left, the live argument list on the
right. Selecting a part on the left marks its lines on the right; a changed
line carries a bar in the margin.

```text
 Command line for Work Claude
 ──────────────────────────────────────────────────────────────────────────────────────────────
  Starts from  [ Standard for a launcher ▾ ]     2 changes        [ Reset to Standard ]

  Order                                 │  Shown for  [ A review with a scratch folder and skills ▾ ]
   ⠿ Your arguments           first     │
   ⠿ Print mode                         │    1  /opt/acme/bin/sandbox-run
   ⠿ Skills folder                      │    2  --no-extra-output                 Your arguments
   ⠿ Scratch folder                     │    3  --skip-skills-upgrade
   ⠿ Scratch rules                      │    4  -p                                Print mode
   ⠿ MCP servers off                    │  ▌ 5  --add-dir=‹skills folder›         Skills folder
   ⠿ Instructions                       │  ▌ 6  --plugin-dir=‹skills folder›
   ⠿ Stream format                      │  ▌ 7  --add-dir=‹scratch folder›        Scratch folder
   ⠿ Model and effort                   │    8  --allowedTools                    Scratch rules
   ⠿ Settings read                      │    9  Write(/‹scratch folder›/**)
   [ Add arguments of your own… ]       │   10  Edit(/‹scratch folder›/**)
                                        │    …
  How options are written               │   27  --append-system-prompt            Instructions
   Folders         (•) --add-dir=PATH   │   28  ‹instructions, 3.1 KiB›
                   ( ) --add-dir PATH   │   29  --input-format                    Stream format
   Lists of rules  (•) one per argument │    …
                   ( ) joined by commas │   36  --setting-sources                 Settings read
   Other values    (•) --model NAME     │   37  user
                   ( ) --model=NAME     │
                                        │  The question goes to the agent's input, never here.
  What is sent                          │
   Instructions      [ System prompt ▾ ]│
   Skills            [ By the agent  ▾ ]│  ✓ Passes BetterPullReview's launch checks
   Writing settings  [ Not sent      ▾ ]│  [ Copy as a terminal command ]

  [ Import… ]  [ Export… ]                [ Test this agent ]            [ Cancel ]  [ Save ]
```

- **Shown for** lists the kinds of run whose arguments differ: an Agent tab
  question, a review with a scratch folder and skills, a tool-free writing
  run (Enhance), a read-only drafting run, the test. Values the host makes at
  launch show as named placeholders; no path, prompt or instruction text is
  shown or stored by the preview.
- **What is sent** holds the two deliveries and, for a custom agent only, each
  hardening part. Choosing Not sent puts what then depends on the launcher
  under the row: `Hooks, auto-memory and Claude's built-in plugins are then
  whatever the launcher sets.`
- The three **How options are written** rows cover the common cases. A single
  option is changed from its line's menu (`Write as --model=NAME`,
  `Write as --allowed-tools`), which lists only what the catalogue allows.
- A profile the core refuses shows the rule beside the offending line
  (`37  project   ✕ Only your own settings may be read here`) and Save is off.
- **Copy as a terminal command** quotes the list for the platform's shell with
  empty temporary folders in place of the placeholders, for running the
  launcher by hand as the owner did for [[BPR-2467]]'s table.
- A drag that cannot be honoured (anything before `Your arguments`) does not
  land; the row says why.

**3. Test this agent.** One launch of the run's real shape: the entry's
Program and fixed arguments, a temporary empty workspace, a temporary scratch
folder with the grant's rules, a staged skill holding one marker, instructions
that carry a marker word, and a one-line question that carries a nonce. It
sends no pull request text.

```text
 Test this agent                                           one short request to Work Claude's model
 ──────────────────────────────────────────────────────────────────────────────────────────────
  ✓  Starts and answers in stream JSON          Claude Code 2.1.322
  ✓  Signed in
  ✕  Starts in the folder it is given           It started in its scratch folder.
  –  Loads a skills folder                      not reached
  –  Follows instructions sent as the system prompt
  –  Receives the question whole

  Its launcher treats a folder written as  --add-dir PATH  as where to start.
  Fix   Write folders as  --add-dir=PATH              [ Try this fix ]   one more short request

  [ Find a command line that works ]   Tries up to 4 known variations, one short request each,
                                       and stops at the first that passes.
  [ Test every kind of run ]           3 short requests: a question, a writing run, a drafting run.
```

- Every button that can spend the agent's usage says how many requests, at
  most, before it is pressed. Nothing here runs unasked: not on save, not on
  import, not at startup.
- A check judged from the startup report alone (the folder, the skills, the
  tools, MCP) stops the agent as soon as that report is in, as a run does
  today for a wrong folder. Whether a harness has already spent a request by
  then is measured for stock Claude and Codex and stated in the words
  (question 5).
- The result is kept with the entry: the profile tested, the agent's reported
  version and the time. A later run whose startup report names another
  version adds one line to a failure: `Its version changed since it was last
  tested (2.1.322 to 2.1.330).` That costs nothing and is usually the news.
- Tests-on builds test the fixture agent, as every look does.

**4. A failed run offers the change.** The existing failure card, with a
remedy when the core has one.

```text
  Work Claude started in its scratch folder, not in this pull request's workspace.
  Its launcher treats a folder written as  --add-dir PATH  as where to start.

  Fix    Write folders as  --add-dir=PATH
         [ Try this fix ]      Asks your question again with this one change.

  [ Open command line… ]   [ Copy launch report ]   [ Show details ]
```

then, when the retried run answers:

```text
  That worked: Work Claude started in the workspace.
  [ Keep this fix for Work Claude ]   [ Not now ]
```

- **Try this fix** is Ask again ([[BPR-1876]]) with one profile edit applied
  to that run only. It costs what asking again costs and nothing is saved
  until **Keep this fix**.
- Keeping a fix keeps the agent's identity and its conversations (question 7).
- **Copy launch report** puts on the clipboard the argument list with every
  value as a placeholder, the profile and its changes, the failure, the exit
  code, the reported version and which folder it started in (workspace,
  scratch, skills or other). The reviewer's own arguments appear as `‹your
  argument 1›` unless they tick to include them. Nothing is logged that is
  not logged today; diagnostics gain only the profile's base, its count of
  changes and a remedy's stable name.
- A failure with no shape remedy shows no Fix row and says so plainly: the
  two buttons remain.

**5. Importing a profile.** Inside a Profile Settings file's agent, or on its
own (see Sharing). The preview lists each change in words and asks for a tick
where a hardening part is not sent.

```text
  Launch profile "Acme sandbox 0.8" for Claude Code (stream JSON)
  Made from Standard for a launcher, revision 3.           Apply to  [ Work Claude ▾ ]

    Folders are written as  --add-dir PATH  and come last.
    The rules are joined by commas.
    Adds your own arguments after Print mode:   --acme-workdir={workspace}
  ☐ BetterPullReview's writing settings are not sent.
     Hooks, auto-memory and Claude's built-in plugins are then whatever the launcher sets.

  ✓ Passes BetterPullReview's launch checks for every kind of run.
                                                          [ Cancel ]  [ Apply ]
```

### Diagnostics that name the setting

`core::launch_remedies(failure facts, profile)` is a pure function from what
a run reported to an ordered list of profile edits, each with its words. The
first table it holds is the inventory's:

| What the run reported | Offered, in order |
|---|---|
| Started in a folder this launch gave it (`working_directory_mismatch`, the scratch or skills folder) | Write folders joined; then move the folders last |
| Started in some other folder | No one-press fix. "If its launcher has an option for the folder to start in, add it under Command line with `{workspace}`." |
| Not signed in at once, on a kind of run where another kind answers | Put Print mode first; then don't send the writing settings |
| The named skills were not loaded (`skills_not_loaded`) | Skills copied into the request |
| The test's instruction marker is missing from the answer | Instructions in the message (Codex: at the start of the prompt) |
| "Input must be provided…", or the test's nonce is missing | Join the rules by commas; then move the several-valued parts before Print mode |
| A nonzero exit whose error text names an option this launch wrote | That argument is marked in the preview, with the catalogue's other spellings for it |
| Codex reports another folder, or refuses `--cd` | `-C PATH`; `--cd=PATH`; then not sent, with the folder shown as unverified |
| A granted write failed inside a launcher (Codex) | Not an edit: a link to Rely on the launcher's sandbox and its warning |
| A tool or MCP server the run may not have, on a custom agent | Not an edit: a link to Strict run checks and its warning |

An edit is the same typed value the editor produces, so a remedy can only do
what a person could do by hand, and it passes the same checks before it is
offered. A capability setting is never applied by a press here.

### Each regression under this design

| Card | The setting that fixes it | What points to it |
|---|---|---|
| [[BPR-2467]] | Folders: `--add-dir=PATH` | The failure card and the test: "started in its scratch folder", Try this fix |
| [[BPR-2306]], [[BPR-2178]] finding 1 | Drag Print mode first | Not signed in within a second while Check's sign-in passes: "Put Print mode first" |
| [[BPR-2142]] | Lists of rules joined by commas, or the rule parts moved before Print mode. The core's several-values rule already refuses the unsafe orders | "Input must be provided…": the fix row |
| [[BPR-2463]], [[BPR-1916]] | Skills: copied | `skills_not_loaded`, which already names the setting, becomes Try this fix |
| [[BPR-2140]], [[BPR-2305]] instructions | Instructions: in the message | The test's marker word is missing |
| [[BPR-2259]] | BetterPullReview's writing settings: not sent (now Standard for a launcher) | Test every kind of run: the question answers, the writing run is not signed in |
| [[BPR-2242]] | At the time, Settings read: your own instead of none. Today the core requires `user`, so there is nothing left to choose | The same split between kinds of run |
| [[BPR-1375]] | `--bare` would have been a hardening part a custom agent could not send. Claude Code added as itself would still have needed the release that changed Standard | Writing runs not signed in while the Agent tab answers |
| [[BPR-2441]] | Work folder: `--cd PATH`, `-C PATH`, joined, or not sent | Codex reports another folder, or exits naming `--cd` |
| [[BPR-2440]] | Your own arguments with `{workspace}`, where the launcher has such an option. The folder check stays compiled | The test fails "Starts in the folder it is given" at setup, before any review |
| [[BPR-1769]], [[BPR-2320]], [[BPR-2348]], [[BPR-2178]] finding 2 | None needed: Check and the test run the entry's own Program, fixed arguments and working folder through the run's path | The preview shows the exact list Check runs |
| [[BPR-2307]] | Rely on the launcher's sandbox, unchanged and outside the profile | A granted write that fails links to it |
| [[BPR-1912]], [[BPR-1918]] | Strict run checks, unchanged and outside the profile | A refused tool on a custom agent links to it |
| [[BPR-1827]], [[BPR-1891]], [[BPR-1896]], [[BPR-1899]], [[BPR-2305]] warnings | **None.** What BetterPullReview accepts in a reply is where its safety checks are, and stays compiled (question 1) | The launch report and the version line shorten the next one; the fixture quirks below keep these from coming back |

Counted plainly, leaving out [[BPR-1301]] and [[BPR-2304]], which are
context: of 23 cards, 12 are answered by a setting, three of them within the
limits their rows state ([[BPR-1375]], [[BPR-2242]], [[BPR-2440]]); 3 cannot
happen once there is one launch path; 3 are existing capability settings the
diagnostics now reach; and 5 stay code, counting [[BPR-2305]], whose config
warnings are the part that stays. [[BPR-2178]] and [[BPR-2305]] each also
have a part in another row.

### Sharing and versions

- **In a Profile Settings file.** An agent item gains `launch`, written only
  when the entry differs from its Standard. The file's version becomes 5: a
  version 4 file reads as before, and an older application refuses a version
  5 file as newer rather than dropping the profile and importing an agent
  that then fails (RFC-BPR-0107: no setting is silently discarded).
- **On its own.** The file may also hold launch profiles by name, an eighth
  section. Import applies one to an agent of the same protocol the reviewer
  picks. This is how an updated rule reaches a team: one file, no build.
- **Checked on the way in.** An imported profile is validated against the
  catalogue and rendered for every kind of run before it is offered. A part,
  option or form the catalogue does not have is reported as written by a
  newer BetterPullReview and nothing of that profile is applied. A hardening
  part not sent needs its tick, as relaxed checks do
  (`agent_import_choice::AcceptRelaxedChecks`).
- **Exact text.** A profile's own arguments are shown in full before export
  and before import, as an agent's fixed arguments are.
- **No fetching.** BetterPullReview does not download profiles (question 4).
- **Schema.** `Schema` is 1. A profile of a higher schema is refused whole.

### Carrying over what exists

- Every entry starts on its Standard: Claude Code added as itself on
  Standard, a custom Claude agent on Standard for a launcher, Codex entries on
  theirs.
- An entry's **Instructions** and **Skills** values move into its profile's
  Delivery (question 2). An entry that had System prompt and native skills
  differs from Standard in nothing. The Profile Settings file keeps writing
  `instructions` and `skills` beside `launch` for readers of version 5.
- The store gains one row per entry that differs from its Standard. A row
  that cannot be read leaves that entry on Standard and marks it Not tested;
  it never refuses the agent list ([[BPR-2254]], [[BPR-2307]]).
- Check arguments, Model, Effort, MCP servers, Strict run checks, Rely on the
  launcher's sandbox, Scratch folder starts and Build and run tests are
  untouched.

### The fixture agent emulates each rule

The fixture agent (`tests/support/fixture_agent_main.cpp`) gains named
quirks, chosen by its own leading arguments (`--fixture-quirk NAME`, which it
requires first, as a launcher would). They fold in
`BPR_FIXTURE_AGENT_START_IN_ADDED_FOLDER` and the variants of
`tests/fixtures/agent/sandbox_wrapper_stub_main.cpp`:

| Quirk | After | Does |
|---|---|---|
| `separate-folder-is-start` | [[BPR-2467]] | Reports the first `--add-dir PATH` that an option follows as where it started |
| `print-first` | [[BPR-2178]] | Answers 401 on standard error unless `-p` is its first argument |
| `always-print` | [[BPR-2178]] | Fails `--version` and `--help` with "Input must be provided…" |
| `appends-argument` | [[BPR-2142]] | Adds an argument of its own at the end, which an open several-valued option takes |
| `drops-system-prompt`, `drops-developer-instructions` | [[BPR-2140]], [[BPR-2305]] | Never applies instructions given that way |
| `drops-plugin-folder` | [[BPR-1916]], [[BPR-2463]] | Lists no staged command |
| `last-settings-win` | [[BPR-2259]], [[BPR-1896]] | Signed in only while no later `--settings` replaces its own; reports auto-memory on |
| `sign-in-in-user-settings` | [[BPR-2242]] | Signed in only when `user` is among the settings sources |
| `bare-needs-a-key` | [[BPR-1375]] | Not logged in under `--bare` |
| `own-option-first` | [[BPR-2348]] | Exits 2 unless its own option is first and given once |
| `enters-its-own-folder` | [[BPR-2440]] | Reports an unrelated folder unless given `--workdir=PATH` |
| `refuses-cd`, `ignores-cd` | [[BPR-2441]] | Codex mode: exits on `--cd`, or reports another folder |
| `warnings-before-turn`, `init-plugin`, `thinking-block`, `banner-line` | [[BPR-2305]], [[BPR-1891]], [[BPR-1899]], [[BPR-1827]] | The reply-side cases, kept as plain regression courses |

For each Shape row of the inventory one course runs the profile that shipped
before the fix against the quirk, sees the failure and the remedy the table
names, applies it and sees the run answer. That is also the check that the
catalogue can express every command line BetterPullReview has shipped since
[[BPR-2142]]. An attended look uses the same entries from the picker
("Fixture agent, a launcher that moves the working folder"), so the owner sees
the failure and the fix without spending a request.

### Alternatives considered

- **A template string** (`{fixed} -p {folders} {rules} …`). One field does
  everything, and that is its defect: a typing slip silently changes argument
  boundaries, quoting has to be invented, an editor cannot offer a choice or
  explain a refusal, two templates cannot be compared in words for an import
  preview, and a new part in a later release is missing from every template
  already saved. Structured parts give the same reach with stable ids.
- **A script or hook that rewrites the arguments.** The most general, and
  already possible outside the application: a Program can be the reviewer's
  own shim. Inside it, a hook is a second program run at every launch, per
  platform (Windows takes only an `.exe`, [[BPR-1301]]), invisible to the
  preview and the diagnostics, and "no shell runs them" is a line the
  boundary document draws on purpose.
- **Rewrite rules over the built-in list** ("move X after Y", "join X"). Close
  to what is proposed, and remedies are exactly such edits. As the stored
  form it is worse: rules interact, order matters and the result cannot be
  read without running them. The profile stores the outcome; edits are how
  it is changed.
- **One more switch per quirk.** Today's course. Each is a release, the
  dialog has four already, and none composes with the next.
- **Named built-ins only** ("for launcher A", "for launcher B"). Easy to
  pick, but each new rule is again a release, and the launchers are private
  programs whose names do not belong in a public build.
- **Profiles fetched from the release site.** Fixes reach everyone without a
  file being passed around, at the price of an unattended network read that
  changes how local programs are started. Left to the owner (question 4).

### Proposed amendments to adopted documents

Named here and made only when the cards that need them land:

- `docs/architecture/ai-agent-boundary.md`: "Nothing from a pull request, a
  question or a setting is put into the arguments" gains the two host-made
  folder placeholders and the profile; Setup's Check describes the
  run-shaped test; the launcher sections point at the profile.
- `docs/architecture/security-threat-model.md`: a profile changes form and
  never the checked meaning; a hardening part not sent is a recorded
  residual beside [[BPR-2259]]'s.
- RFC-BPR-0107: the agent item's `launch`, the launch profiles section, file
  version 5 and the tick for a hardening part.
- RFC-BPR-0092: Check runs the run's own path.
- RFC-BPR-0104 AC11 is not amended: "each option that takes several values is
  followed by another option" stays the core's rule for every profile.

### Boundaries

- No change to a launcher, to what a launcher is trusted with, or to the
  environment allowlist.
- No change to any decoder or to any check on what an agent reports.
- No profile for the plain-text harness, which is given no arguments.
  Antigravity CLI (RFC-BPR-0131) is on `main` and is a plain entry: it has
  its Standard catalogue like the others; web search (RFC-BPR-0132) adds its
  options as a part.
- No automatic test, probe or download.

### Architectural allocation

| Layer | Owns |
|---|---|
| `src/core/` | The catalogues; `launch_profile`, its validation and its portable form; `launch_intent`; `render_launch_arguments`; the existing argument checks, run on the rendering; `launch_remedies` and applying an edit; the preview's projection; the test's verdict from what was observed |
| `src/application/` | Filling the intent for each run kind; the one launch path; running a test or a tried fix through the agent process port and posting its typed completion; reading and writing profiles through the store port; import and export |
| `src/adapters/agent/` | Binding the closed list of placeholders at launch. It decides nothing about order or spelling |
| `src/adapters/sqlite/` | One table of per-entry differences |
| `src/adapters/qt/` | The row, the editor, the argument list, the test panel, the failure card's fix, the import preview. No process, file or store effect |
| `tests/` | The fixture agent's quirks; the equivalence lists; the regression courses |

## Open questions for the owner

Each has a recommendation. None is answered; the scope each decides is not
ready until it is.

1. **Does what BetterPullReview accepts in a reply stay compiled?**
   Recommended: yes. Five inventory cards stay code fixes; in exchange no
   file can relax a safety check. The alternative is a small list of reading
   tolerances a custom agent's profile may turn on.
2. **Do Instructions and Skills move into the profile?** Recommended: yes, so
   everything a launcher can break is in one place and one shared file can
   fix it. The alternative keeps them as dialog fields and the profile to
   order and spelling only.
3. **May a profile hold the reviewer's own arguments between parts, with
   `{workspace}` and `{scratch}`?** Recommended: yes, checked like the app's
   own. It is the only setting-level answer to a launcher that ignores the
   working folder. The alternative defers it until one is needed.
4. **Do updated profiles arrive only as a file someone imports?** Recommended:
   yes. The alternative lets the application offer a newer built-in set from
   the release site between releases.
5. **What may a test cost?** Recommended: Test this agent is one short request
   on the entry's own model, Find a command line that works at most four,
   each stated before the press, none automatic. Open: whether a cheaper
   model may be named for tests, which a launcher's own model names make hard
   to guess.
6. **May Claude Code, Codex and Antigravity CLI added as themselves be
   customised?**
   Recommended: order and spelling yes; not sending a hardening part stays a
   custom agent's.
7. **Does changing a profile keep the agent's identity and conversations?**
   Recommended: yes, as [[BPR-2307]] reasoned for the launcher's sandbox: it
   changes how the same agent is told the same things. Without it Keep this
   fix would end the conversation it just repaired.
8. **Does the question stay on standard input for every profile?**
   Recommended: yes. A command line is visible to other processes and bounded
   on Windows. The alternative offers "as the last argument" for a launcher
   that passes no input, which no launcher seen so far needs.

## Acceptance

- **AC01:** With no profile changed, every kind of Claude and Codex launch
  writes the same arguments in the same order as the build before this RFC,
  shown by lists captured from that build.
- **AC02:** An entry's order, an option's spelling, a list's form, a delivery
  and a hardening part's sending can each be changed in Settings, and the next
  launch of that entry is written that way without a restart.
- **AC03:** Check, the test, the preview and a run of one entry start the same
  Program with the same fixed arguments and the same rendering for the same
  kind of run; the preview's list for a kind of run is the list that run is
  started with, placeholders aside.
- **AC04:** No profile, edited, imported or damaged on disk, starts a launch
  the core's argument checks refuse today; such a profile cannot be saved or
  applied, and the editor names the rule and the argument.
- **AC05:** A required part is rendered whatever a profile says; a hardening
  part can be not sent only by a custom agent, and that is shown on the
  entry's row, in the preview and in an import's preview.
- **AC06:** A profile's own arguments are covered by the same checks as the
  application's; `{workspace}` and `{scratch}` are replaced only by folders
  the host made for that launch.
- **AC07:** Test this agent sends no pull request content, states its largest
  number of requests before it runs, never runs unasked, and reports each
  check separately with the first failure's remedy.
- **AC08:** For each Shape card of the inventory, a fixture course runs the
  command line that shipped before its fix against the matching quirk, sees
  the failure name the setting, applies the offered edit and sees the run
  answer.
- **AC09:** Try this fix changes one run only; Keep this fix saves the edit
  and the agent's conversation continues.
- **AC10:** A failure with no shape remedy offers no Fix, and the launch
  report it copies holds no path, prompt, instruction text or fixed argument
  unless the reviewer includes theirs.
- **AC11:** A profile exported from one profile and imported into another
  renders the same arguments; a version 4 Profile Settings file imports as
  before; a profile naming something the catalogue lacks is refused whole
  with the reason.
- **AC12:** An entry carried over from the build before this RFC keeps its
  Instructions and Skills behaviour and needs no action.
- **AC13:** The owner, on a frozen tests-on build with the fixture agent
  entries, accepts the row, the editor, the test panel and the fix flow
  (attended review, one question per surface).
- **AC14:** `architecture_boundaries`, the `core-only` preset and
  `python3 scripts/verify_documentation.py --root .` pass.

## Proposed cards

Not filed. Ids are provisional.

| Card | Scope | Stage |
|---|---|---|
| DRAFT-0001 | Core: catalogues, `launch_profile`, `launch_intent`, the renderer, the equivalence lists (AC01) | 1: no visible change |
| DRAFT-0002 | Application and agent adapter: the one launch path; placeholders replace the `--cd` index and `drop_writing_settings`; Check through it (AC03) | 1 |
| DRAFT-0003 | Store and carry-over: the differences table, Instructions and Skills into Delivery (AC12) | 1 |
| DRAFT-0004 | Fixture agent quirks and the regression courses (AC08) | 1 |
| DRAFT-0005 | Qt: the Command line row, the editor and the argument list (AC02, AC04, AC05) | 2 |
| DRAFT-0006 | Test this agent, its kept result and the version line (AC07) | 2 |
| DRAFT-0007 | Core remedies; Try this fix and Keep this fix on the failure card; Find a command line that works; the launch report (AC09, AC10) | 3 |
| DRAFT-0008 | Sharing: file version 5, launch profiles on their own, the import preview (AC06, AC11) | 3 |
| DRAFT-0009 | The owner's look on a frozen fixture build; the amendments named above; closeout (AC13, AC14) | 4 |

Stage 1 ships alone and is worth having by itself: it removes the three-place
assembly, makes Check launch what a run launches, and leaves every historical
launcher rule as a named fixture course.
