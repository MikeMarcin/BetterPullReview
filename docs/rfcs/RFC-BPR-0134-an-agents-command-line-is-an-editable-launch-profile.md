---
id: "RFC-BPR-0134"
title: "An agent's command line is an editable launch profile, so a launcher's rule change is a setting and not a release"
status: "Auto-Verified"
metadata: {"origin":"owner mandate 2026-12-02 (verbatim below), after BPR-2467","inspected_revision":"9f6735f7f; Antigravity CLI (RFC-BPR-0131) and web search (RFC-BPR-0132) read at bc9ab314d after they merged","design_skill":"frontend-design:frontend-design loaded for the surfaces, for the mockups the owner chose between, for the two-tab follow-up and for folding its answers in","attended_review":{"session":"86704c210ea3044ee5c13c78e9e8b97e","state":"~/.mask/attended-review-sessions/bpr-launch-profile-mockups-20261202","status":"handed back 2026-12-03T02:35Z; twelve verdicts recorded","design_copy":"design/ inside the state directory: the mockup sources, their HTML and the rendered images"},"decided":"owner, 2026-12-03, attended review 86704c210ea3044ee5c13c78e9e8b97e: surface 1 C, with the note \"I think I like C if it simplifies the basic agent settings. Although instead of command line maybe it's called Launch Options or similar\"; surface 2 A; surface 3 A; surface 4 B; open questions 1 to 8 accepted as recommended, with no note on question 5's test model","follow_up_review":{"session":"13219bff8f0b04ee9555a217aa10e4fa","state":"~/.mask/attended-review-sessions/bpr-launch-options-tab-20261202","status":"handed back 2026-12-03T05:10Z; four verdicts recorded","design_copy":"design/ inside the state directory: the two-tab mockup sources, their HTML and the rendered images"},"decided_follow_up":"owner, 2026-12-03, attended review 13219bff8f0b04ee9555a217aa10e4fa: all four accepted. Agent tab, with the note \"It's simple enough but those toggle options are ugly, can we use the same toggle style from other settings menu settings? Actually shouldn't those MCP and Web Search be in Agent or Launch Options?\"; the Launch Options tab, no note; Antigravity, with the note \"It should work the same as the codex/claude launch otpions. Includng allowing custom agents with the ACP options.\", which is taken as the decision over the press; tests on the agent's own model, no note","cards":"BPR-2479..BPR-2488 filed 2026-12-02 (reservation docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json)","milestone_plan":{"id":"launch-profile-v1","path":"docs/rfcs/plans/launch-profile-v1/milestone-plan.json"},"open_questions":0,"milestone_plan":{"id":"launch-profile-v1","path":"docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}}
depends_on: ["RFC-BPR-0011", "RFC-BPR-0092", "RFC-BPR-0104", "RFC-BPR-0107", "RFC-BPR-0131", "RFC-BPR-0132"]
---

# An agent's command line is an editable launch profile, so a launcher's rule change is a setting and not a release

The owner, 2026-12-02, verbatim:

> We need a better solution for supporting these custom agents, these fickle
> argument orderings should be configureablr so we don't need a new build
> release just because a wrapper changed some rule. Put a deep worker on
> designing a UX that would let us have handled any of the old wrapper
> regressions in a clean way and that will still be easy to set up for the
> current known behavior

Adopted 2026-12-02 (the owner: "yes" to implementing it) and in progress
through [[BPR-2479]]..[[BPR-2488]]. The first draft's
observations were read at `9f6735f7f`; Antigravity CLI (RFC-BPR-0131) and web
search (RFC-BPR-0132) were read at `bc9ab314d`, after they merged. Code is
named by function rather than by line. The owner chose between mockups of the
four surfaces, answered the eight questions and then the four that followed,
all on 2026-12-03 ([Decided by the owner](#decided-by-the-owner)); the parts
of the design each answer decides are marked where they appear. No question
for the owner is open.

Closed 2026-12-04 by [[BPR-2487]]: every criterion passes on the done cards'
recorded evidence. The owner accepted the Agent tab, the Launch Options tab
and the test window in [[BPR-2483]]'s early look, and the failure card's fix,
Find a command line that works, the import screen and Antigravity's test table
and fix flow in attended review `70b579ad105310bd95febac4d4ac53ef` (AC13). The
adopted-document amendments named below are made (AC14). [[BPR-2500]] and
[[BPR-2501]] are follow-ups, not criteria.

## Problem and grounded current behavior

### A launcher is a second program with its own rules

A Claude or Codex agent entry can name a **Program** that is not the agent
itself but a launcher that runs it: a sandbox, a managed-environment wrapper,
a corporate gateway ([[BPR-1301]], [[BPR-1753]]). BetterPullReview writes one
command line and the launcher reads it before the agent does. Some launchers
read it for folders to expose, some insist on their own option first, some
always add `-p`, some replace `--settings`, and they change between versions.

### The command line is compiled

How BetterPullReview writes its arguments is C++ in four places, and the
final list exists only after all of them have run:

- `application::build_agent_launch`
  ([agent_launch.cpp](../../src/application/src/agent_launch.cpp)) writes the
  protocol's arguments in one fixed order, with fixed spellings
  (`claude_writing_restrictions`, `claude_read_only_restrictions`,
  `codex_read_only_arguments`, `claude_skill_stage_arguments`,
  `append_claude_tool_rules`, `claude_folder_option` in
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
- For Antigravity CLI, `application::apply_antigravity_qualification` finds
  the last `acp` in the list and inserts after it what
  `core::antigravity_launch_arguments` returns: `--gemini-dir=FOLDER` and the
  exact tokens of a qualification record
  ([antigravity_review_scope.cpp](../../src/core/src/antigravity_review_scope.cpp)).

The core checks the result of the first step only
(`core::inspect_claude_arguments`, `core::inspect_codex_sandbox_arguments`,
[agent_run_policy.cpp](../../src/core/src/agent_run_policy.cpp)). Those checks
are semantic: `values_of` and `plugins_as_expected` read `--add-dir PATH` and
`--add-dir=PATH` alike, and since [[BPR-2306]] the several-values rule does not
depend on where `-p` stands. So the core already does not care how the line is
shaped. Only the builder does. Neither check reads the **Web search** setting:
what a launch says about web tools is, today, the builder's word alone.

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
sandbox** ([[BPR-2307]]). Everything else needed a build. With **Arguments**
and **Check**, six of the dialog's controls are about how the program is
started; with **MCP servers** and **Web search**, which say what of its own
configuration it starts with, eight. They sit on one page among the seven
that say which agent this is and what a review grants it (twelve rows and two
ticks for a custom Claude agent, a third tick for a custom Codex one).

### Antigravity CLI and web search, merged since the first draft

Both are on `main` at `bc9ab314d` and both write launch arguments.

- **Antigravity CLI** (`agent_protocol::antigravity_acp`, RFC-BPR-0131) is
  started as `agy acp --gemini-dir=FOLDER --include-default-customizations=false
  --sandbox --agent=bpr-review`, after the entry's fixed arguments. The folder
  is BetterPullReview's own, made by the host
  (`application::prepare_antigravity_settings_folder`). The three options
  after it are not the builder's choice: they are the `LaunchArguments` of a
  **qualification record** (`core::shipped_antigravity_qualifications`), one
  per platform, review scope and exact version, written from a course that
  passed with those arguments. A launch with no admitted record is refused
  before anything is sent. The model and thinking level are session options,
  MCP Off is `mcpServers: []` on each session request, and the instructions go
  in the message; none of the three reaches an argument.
  `core::protocol_capabilities` gives it no grant, no personal MCP and no
  system prompt yet, and `build_agent_launch` refuses a granted, read-only,
  writing-only or launcher-sandbox launch for it.
- **Web search** (`agent_entry::WebSearch`, RFC-BPR-0132) is a per-agent
  setting beside MCP servers: Off, Search only, or the agent's own
  configuration, with the values each protocol offers decided by
  `core::web_search_supported`. `core::web_search_for` makes it Off on every
  read-only, writing-only and one-off run whatever the setting says. Claude
  gets its rules merged into the grant's (`append_claude_tool_rules`:
  `--disallowedTools WebSearch,WebFetch`, or `--allowedTools WebSearch` with
  `WebFetch` denied). Codex gets `-c tools.web_search=false -c
  web_search="disabled" -c features.apps=false`, and the same keys in the
  App Server's thread configuration. Antigravity gets a different agent file
  (`--agent=bpr-review-search`), which needs a qualification record of its
  own.
- **A custom agent that speaks Antigravity's ACP** is a valid entry in the
  core (`inspect_agent_entry` refuses only Antigravity CLI added as itself on
  another protocol), and one that arrives in an import keeps its protocol
  when edited. It cannot be made: the **Speaks** list of
  [agent_entry_dialog.cpp](../../src/adapters/qt/src/agent_entry_dialog.cpp)
  offers Claude's stream JSON, Codex's two protocols and plain text, and the
  settings guide says "A custom agent cannot be made to speak Antigravity's
  protocol". RFC-BPR-0131 left it for later: "A custom executable may use the
  Antigravity protocol through the existing entry and check mechanism once it
  can satisfy the same launch restrictions as the built-in profile."
- **What a record proves is observed once, not at each start.** The
  qualification course (`scripts/antigravity_qualification.py`) reads the
  start log Antigravity writes in the settings folder it was given, and
  requires that the folder was used, its settings loaded, the review agent
  loaded with no fallback and the session did not start in `auto` mode
  (`no_default_folder_used`, `settings_loaded`, `agent_loaded`,
  `mode_not_auto`). The application reads none of that when it starts a
  review. It trusts that the arguments a record names, on a version a record
  names, behave as they did in the course.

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
| [[BPR-2429]] | 11-29 | Antigravity applied the user's own settings before asking the client: under `--include-default-customizations=false --sandbox` it still ran commands unasked. A settings folder of BetterPullReview's own (`--gemini-dir`) joined the launch. A relative folder made part of Antigravity fall back to the user's default folder without failing, and the course that had passed under it was void | Capability, Shape (option value) |
| [[BPR-2431]] | 11-30 | Antigravity's built-in web search asked no permission under any rule. `--agent=bpr-review` removes the tool; a misnamed agent falls back to the default one without failing | Capability, Reading |
| [[BPR-2437]] | 11-30 | Codex went on searching under `-c tools.web_search=false` when the user's configuration said `web_search = "live"`: Off needs both overrides. Claude's web rules had to join the grant's in one allow list and one deny list, each still closed by another option | Shape (hardening option), Shape (order) |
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

Two names are used from here on. The **launch profile** is the data: order,
spelling, delivery, the reviewer's own arguments between parts. **Launch
Options** is the tab of **Edit agent** that shows it (owner, 2026-12-03),
together with the entry's other settings about starting the program and about
what of its own configuration it starts with. A setting can be on that tab
without being in the profile, and the difference matters when a profile is
shared: only the profile travels in a profile file. Its first tab is called
**Agent**; where the text means the tab of a review that holds the
conversation, it says the review's Agent tab or names a run there.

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
| `tool-rules` | `--allowedTools R…`, `--disallowedTools D…`: the grant's rules and the Web search setting's, merged into one allow list and one deny list | move it; write the rules one per argument or joined by commas; `--allowed-tools`. Never what the lists say |
| `restrictions` | The tool-free or read-only set (`--tools`, the allow and deny lists, `--permission-mode`, `--disable-slash-commands`) | move it; list form |
| `mcp-off` | `--strict-mcp-config --mcp-config {…}` | move it; spelling |
| `settings-read` | `--setting-sources user` | move it; spelling |
| `writing-settings` | `--settings {…}` (hooks, auto-memory, built-in plugins off) | move it; **not send it** (a custom agent only) |
| `session` | `--no-session-persistence`, `--resume ID` | move it; spelling |
| `instructions` | `--append-system-prompt TEXT` | move it; spelling; deliver in the message instead |
| `format` | `--input-format stream-json --output-format stream-json --verbose` | move it; spelling |
| `model` | `--model M`, `--effort E` | move it; spelling |
| `yours` | nothing | up to 4 more groups of arguments the reviewer writes, placed between any two parts (decision 3) |

Codex JSONL has `fixed`, `subcommand` (`exec --json`), `work-folder`
(`--cd PATH`; also `-C PATH`, `--cd=PATH`, or not sent), `model`,
`untrusted-project`, `restrictions`, `mcp-off`, `web-search` (the three `-c`
overrides, rendered whenever the run's web search is Off), `sandbox`,
`instructions`, `session` and `stdin-marker` (`-`, always last). Codex App
Server has `fixed`, `subcommand`, `untrusted-project`, `mcp-off`, `web-search`
and `sandbox`; the rest of its launch is protocol messages, which a profile
does not touch.

Antigravity ACP has `fixed`, `subcommand` (`acp`, always directly after
`fixed`), `settings-folder` (`--gemini-dir=FOLDER`), `restrictions` (the
admitted record's options other than the agent: today
`--include-default-customizations=false` and `--sandbox`), `review-agent`
(`--agent=bpr-review`, or `--agent=bpr-review-search` where the Web search
setting and a record say so) and `yours`. It works as Claude's and Codex's do
(decision 11): a profile may move the three parts after the subcommand,
choose among the spellings the catalogue lists and put its own arguments
between them. All three are required parts; Antigravity has no hardening
part. A spelling enters this catalogue only after the qualification course
has started the runtime with it, because [[BPR-2429]] showed what a form
Antigravity half-accepts does. A record's part in a launch changes with
that: it is no longer the only list that may be started. It is what the
launch must say, and the one form a course has passed
([Antigravity: qualified, or checked at start](#antigravity-qualified-or-checked-at-start)).

A profile holds, all optional, each overriding its base:

```text
launch_profile
  Schema        1
  Protocol      claude_stream_json | codex_jsonl_exec | codex_app_server | antigravity_acp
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
command line (decision 8).

**`yours` and placeholders (decision 3).** A reviewer's own arguments may hold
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
| Standard (Antigravity ACP) | Antigravity CLI added as itself, and a custom agent that speaks its ACP (decision 11) | in nothing: `acp`, the settings folder, then the admitted record's arguments in the record's order |

A new or carried-over entry is on its Standard, and its Launch Options tab
shows every choice at its Standard value. Nothing has to be read, chosen or
tested, and the Agent tab does not mention any of it beyond one line. Each
built-in has a revision number; the release that changes one says so in its
notes.

Standard launches are, argument for argument, what the build before this RFC
writes, for every kind of run and every Web search value. Where one order
cannot reproduce two kinds of run (today `--setting-sources user` stands
before the format options on a restricted run and last on an Agent tab run in
a checkout), the catalogue is split until it can. No launch's order changes
as a side effect of this RFC.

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
  agent (decision 6), and the choice is listed wherever the profile is shown.
- **It cannot widen web search.** The entry's Web search setting and the kind
  of run decide what the web rules say (`core::web_search_for`); the profile
  decides only where they stand and how the list is written. They are a
  required part for every agent, custom or not, never a hardening part that
  can be not sent: the setting already has an explicit value for "send
  nothing", the agent's own configuration. The argument checks gain what
  RFC-BPR-0132 left to the builder. For a run whose web search is Off the
  rendered list must deny both web tools (Claude) or carry both overrides
  (Codex) and nothing after them may undo it; for Search only it must deny
  page fetch. A `yours` argument that allows a web tool or turns Codex's
  search on is refused for every setting, because a profile's arguments are
  the same for every kind of run and a read-only or one-off run is always
  Off. One that only tightens (`-c web_search="disabled"`) is accepted.
- **It cannot change what Antigravity is told.** The settings folder, the
  record's restrictions and the review agent are required parts. A profile
  moves or respells them and never drops, repeats or contradicts one, and no
  `yours` argument may name an option they use or another folder option of
  Antigravity's (`--gemini-dir`, `--app-data-dir`, `--cli_dir_name`,
  `--agent`, `--sandbox`, `--include-default-customizations`, in either
  spelling). Writing them another way is allowed and changes the launch's
  standing, not its restrictions
  ([Antigravity: qualified, or checked at start](#antigravity-qualified-or-checked-at-start)).
- **Its own arguments are checked too.** Arguments under `yours` are part of
  the checked list: `--setting-sources project` written there is refused as
  it would be from the builder. The leading `fixed` part stays the reviewer's
  and unchecked, as today.
- **It does not hold a capability.** Scratch folder starts, Build and run
  tests, MCP servers, Web search (RFC-BPR-0132), Strict run checks and Rely
  on the launcher's sandbox stay the entry's own settings with their own
  warnings and their own ticks on import. A profile cannot carry or change
  them, whichever tab shows them.
- **It does not touch what is read back.** The init-frame checks (tools, MCP
  servers, the working folder, the staged skills), the read-only tool
  decisions and the decoders are the core's and the host's, compiled, and the
  same for every profile.

### Antigravity: qualified, or checked at start

The owner, 2026-12-03, on a draft that locked Antigravity's arguments to a
record's exact list: "It should work the same as the codex/claude launch
otpions. Includng allowing custom agents with the ACP options." The lock is
gone. What it protected is kept in three other ways.

**What must be said stays compiled.** A new
`core::inspect_antigravity_arguments(rendered, expectation)` runs on every
rendered list, as Claude's and Codex's checks do, and reads meaning, not
position or spelling. After `fixed` the list must hold `acp`; one settings
folder option whose value is the host's folder; each option of the admitted
record once, with the record's value; and nothing that names another folder,
a second agent or the opposite of a restriction. A profile that fails cannot
be saved and a launch that fails is not started. Version and platform
admission is unchanged: a runtime whose reported version no record names is
refused, as today.

**How it is written decides a standing, not a refusal.**
`core::antigravity_launch_standing` has two values:

| Standing | When | Shown as |
|---|---|---|
| Qualified | Antigravity CLI added as itself, on Standard: the rendering after `fixed` is the record's own list | `✓ The qualified launch for 1.5.20` |
| Not qualified as written | The same things said in another order or spelling, with the reviewer's own arguments between them, or by a custom agent's Program | `Says what the qualified launch says, written another way. Checked each time it starts.` |

The second is shown on the Launch Options tab, on the scope line of the
review's Agent tab before the first send, and in the launch report. It is not a lock and not a
warning to click through: it is a fact stated where the reviewer decides,
the way a Codex work folder that is not sent is shown as unverified.

**Every start is checked, whatever its standing.** This is new, and it is
what catches a silent fallback. After `session/new` answers and before the
first prompt is sent, the host reads the start log Antigravity wrote in
BetterPullReview's own settings folder and gives the core typed facts.
`core::admit_antigravity_start` decides:

| Fact | The refusal says | The fallback it catches |
|---|---|---|
| A start log was written in BetterPullReview's folder since this launch began, and it does not say the folder fell back to the default | "Antigravity did not use BetterPullReview's settings folder" | [[BPR-2429]]: a folder Antigravity half-accepts, or one a launcher rewrites, drops or cannot reach |
| The settings in that folder loaded | "Antigravity did not load BetterPullReview's settings" | The user's own rules deciding instead |
| The review agent loaded, and the log names no fall back to the default agent | "Antigravity did not load BetterPullReview's review agent" | [[BPR-2431]]: a misnamed or dropped `--agent`, which brings the built-in web search and the writing tools back |
| The session's reported mode is not `auto` | "Antigravity started in a mode that approves on its own" | Settings that loaded and did not apply |

- These are the course's own start gates, run at each start instead of once.
  They cost no request.
- The phrases the host looks for are kept with the record for each qualified
  version, so a version that logs differently is a version without a record.
- Only booleans leave the reader. A log line can name the signed-in account,
  and none is stored, shown or logged.
- A start that fails is stopped before anything is sent. The failure names
  the fact, with a remedy when the profile's shape could be the cause.

**What "not qualified as written" still lacks.** The course's other gates
need turns and planted files: that no planted customization loads, that no
blocked effect or web search completes, that every permission request offers
a refusal. They are observed for the record's own list on the stock program.
For another form, or through a launcher, they are inferred from the same
options having loaded. That residual is why the standing is shown, and it is
recorded in the threat model beside [[BPR-2259]]'s. During a run the client
still refuses each permission request itself, as today.

**Custom agents.** Add agent's **Speaks** list offers **Antigravity (ACP)**.
Such an entry starts on Standard (Antigravity ACP) and has the same Launch
Options. It is always "not qualified as written", since a launcher is not the
program a course ran, and it is held to the same compiled check, the same
version admission and the same check at each start. Its capabilities are
what `core::protocol_capabilities` gives the protocol: no grant, no personal
MCP, and Web search Off or Search only.

### One way to build a launch

The core gains a `launch_intent` (what this run needs: its kind, folders,
rules, restriction set, instructions, model, session) and
`render_launch_arguments(profile, intent)`, which returns the arguments and,
for each, the part it came from. `build_agent_launch` fills the intent and
calls it. `agent_entry_process` resolves the entry's profile and passes the
`fixed` part in; it no longer edits arguments. The agent adapter only binds
placeholders. Check, the model catalogue request, the preview and every run
kind go through that path with the entry's own Program.

The intent carries the run's effective web search value and, for Antigravity,
the admitted record and the host's settings folder. The renderer places the
record's arguments as a part, so `apply_antigravity_qualification` no longer
has to search the list for `acp`.

### The surfaces

`frontend-design:frontend-design` was loaded for these: for the first draft,
for the mockups the owner chose between, for the two tabs below, and again
when the owner's answers about them were folded in. They use
the application's own palette, type and controls (RFC-BPR-0085); nothing here
asks for a new look. The one thing given weight is the **argument list**:
every argument on its own numbered line, because where one argument ends and
the next begins is exactly what a launcher trips over, and a wrapped command
string hides it. Everything around it stays quiet. A failure says what
happened and what to change, in that order.

**What the owner chose.** Rendered mockups, three alternatives for each
surface, each drawn with no configuration and with the [[BPR-2467]] fix as one
change (attended review `86704c210ea3044ee5c13c78e9e8b97e`, state
`~/.mask/attended-review-sessions/bpr-launch-profile-mockups-20261202`,
handed back 2026-12-03):

| Surface | Chosen | Not chosen |
|---|---|---|
| Where the setting lives in Edit agent | **C**, a tab inside the dialog | A, one row (the recommendation); B, a "Through a launcher" fold |
| The editor | **A**, a parts list with a live argument list | B, one template line with filled-in slots; C, a guided form |
| A failed run offers the fix | **A**, try the fix, then keep it | B, one press fixes and asks again; C, explain and link to the setting |
| Test this agent | **B**, a table of the command lines tried | A, a checklist; C, guided steps |

The owner's note on the first, verbatim: "I think I like C if it simplifies
the basic agent settings. Although instead of command line maybe it's called
Launch Options or similar".

- **The name** is taken as given: **Launch Options**. It names what the tab
  is for without calling everything on it a command line, which the setup
  check and the launcher settings are not. On the tab, "command line" stays
  the word for what the argument list shows.
- **The condition** is met, and item 1 below counts it: eight controls leave
  the basic page and one read-only line is added.
- **Joining C with A** made a tab the owner had not seen: the chosen tab drew
  a short list of choices, the chosen editor a full one in a window of its
  own. Here the editor is the tab. That, the Agent tab, Antigravity's
  arguments and the test's model were drawn and asked in a second attended
  review, `13219bff8f0b04ee9555a217aa10e4fa` (state
  `~/.mask/attended-review-sessions/bpr-launch-options-tab-20261202`, handed
  back 2026-12-03). All four were accepted:

| Asked | The owner's note, verbatim | What it changes here |
|---|---|---|
| Is the Agent tab now simple enough? | "It's simple enough but those toggle options are ugly, can we use the same toggle style from other settings menu settings? Actually shouldn't those MCP and Web Search be in Agent or Launch Options?" | The controls are the Settings pages' own; MCP servers and Web search move to Launch Options (decision 9) |
| Is this the Launch Options tab you wanted? | none | The parts editor is the tab (decision 10) |
| Should Antigravity's launch arguments be locked? | "It should work the same as the codex/claude launch otpions. Includng allowing custom agents with the ACP options." | Accept was pressed and the note says the opposite. The note is taken as the answer: not locked, and custom agents may speak its ACP (decision 11) |
| Should tests always use the agent's own model? | none | No test-model setting (decision 12) |

The mockups in that review show the tabs as they were asked: pop-up menus for
On and Off, MCP servers and Web search on the Agent tab, Antigravity's parts
locked. The wireframes below are current.

**1. Edit agent has two tabs: Agent and Launch Options.**

```text
 Edit agent
 ─────────────────────────────────────────────────────────────────
                   [ Agent ]  [ Launch Options ]

  Name                  [ Work Claude                           ]
  Speaks                [ Claude Code (stream JSON)           ▾ ]
  Program               [ /opt/acme/bin/sandbox-run ] [ Choose… ]
                        Run with --no-extra-output --skip-skills-upgrade,
                        Standard for a launcher.
  Model                 [ Empty: the agent's own default        ]
  Effort                [ The agent's own default             ▾ ]

  In a review
  ───────────────────────────────────────────────────────────────
  Scratch folder starts  ⓘ                                   [x]
  ───────────────────────────────────────────────────────────────
  Build and run tests    ⓘ                                   [ ]

                                               [ Cancel ]  [ OK ]
```

The Agent tab says which agent this is and what a review grants it. Launch
Options says how its program is started and what of its own configuration it
starts with. Every agent setting on `main` at `bc9ab314d`, where it goes, and
whether the launch profile holds it:

| Setting (`agent_entry` field) | Shown on | In the profile? | Why |
|---|---|---|---|
| Name, Speaks, Program | Agent | No | They say which agent this is. Program is also line 1 of the argument list |
| Model, Effort | Agent | No. The profile spells the `model` part; the values are the entry's and the turn's | Chosen per agent and per turn. For Antigravity they are session options and reach no argument |
| Scratch folder starts | Agent, "In a review" | No: a grant | What a pull request starts with, which the agent picker changes per pull request. The grant decides whether the folder and rule parts are rendered at all |
| Build and run tests | Agent, "In a review" | No: a grant | It runs the pull request's code and asks once per pull request |
| MCP servers | **Launch Options**, "The agent's own tools" | No: a capability | Whether the program starts with the servers its own configuration names. Off renders the `mcp-off` part, which a profile may move and never drop |
| Web search | **Launch Options**, "The agent's own tools" | No: a capability | It decides what the web rules say; the profile decides only where they stand |
| Arguments | **Launch Options**, "Your arguments" | The entry's `fixed` part. It travels with the agent, not with a profile applied to another agent | They are the first lines of the command line. The Agent tab shows them read-only under Program |
| Check | **Launch Options**, "The launcher itself" | No | It is how setup starts the program: a launch setting of a custom agent, next to the test that supersedes most of its use |
| Instructions | **Launch Options**, "What is sent" | Yes: Delivery (decision 2) | A launcher decides whether a system prompt survives |
| Skills | **Launch Options**, "What is sent" | Yes: Delivery (decision 2) | A launcher decides whether a skills folder is passed on |
| Strict run checks | **Launch Options**, "The launcher itself" | No: a capability, a custom agent's only | It exists because a launcher's own settings let tools through ([[BPR-1918]]). A shared profile never changes it |
| Rely on the launcher's sandbox | **Launch Options**, "The launcher itself" | No: a capability, a custom Codex agent's only | [[BPR-2307]]. The same |

**MCP servers and Web search move** (decision 9; the owner asked whether they
belong on Agent or on Launch Options). Both are about what the program starts
with, both are lines of the argument list that stands beside them on that
tab, and neither goes out of sight: the scope line of the review's Agent tab
and the footer picker's tooltip name the Web search value before the first
send (RFC-BPR-0132 AC04). They stay capabilities. They sit under a rule with the
launcher settings, outside the profile, and a profile still only places and
spells what they decide. The cost: a reviewer who opens Edit agent to turn
web search on finds it on the second tab.

**The controls are the Settings pages' own** (decision 9: "those toggle
options are ugly, can we use the same toggle style from other settings menu
settings?"). Today the dialog is a form of pop-up menus, two of them for On
and Off, with loose ticks under it. Both tabs are built instead from the row
the Settings pages use (`detail::make_settings_card` and
`detail::make_settings_hairline` in `settings_card.hpp`; the row
`appearance_settings_panel` and `server_card` build): the setting's name, an
`info_glyph` that carries its consequence sentence, and the control at the
row's trailing edge.

- **On or off is the row's switch:** a `QCheckBox` with no caption of its
  own, as Appearance's Ligatures
  (`appearance_settings_panel::ligatures_switch()`). Scratch folder starts,
  Build and run tests, Strict run checks, Rely on the launcher's sandbox.
- **A choice among two or three named values is the segmented choice:**
  `counts_mode_button`s in one group, as Follow-up behaviour (Queue, Steer)
  in Settings › Agents, which the owner asked for everywhere at an earlier
  look ("Use this styling from overview ... Do that everywhere"). MCP servers
  (Off, Agent's own) and Web search (Off, Search only, Agent's own; only the
  values `core::web_search_supported` gives the protocol).
- Longer lists stay pop-up menus (Speaks, Effort, Instructions, Skills, a
  hardening part) and text stays a field. Today's tooltips become the
  glyphs' sentences. The warning a tick shows today stays under its row.

Counted for a custom Claude agent: today one page holds twelve rows and two
ticks (a custom Codex agent has a third). After, the Agent tab holds seven
rows, two of them switches, and no loose tick. Arguments, Check, MCP servers,
Web search, Instructions, Skills, Strict run checks and Rely on the
launcher's sandbox move; nothing moves the other way. The one addition is the
line under Program, which keeps two agents that differ only in their
arguments ("Work Claude" and "Work Codex" on one launcher) telling themselves
apart on the first tab. The cost, stated plainly: such an agent is set up on
two tabs.

Not per-agent settings, unchanged and on neither tab: Antigravity's settings
folder (the host makes it), its qualification records (compiled), its review
scope (`core::decide_antigravity_scope`, per conversation), and the run time
limit in Settings › Agents.

When the profile differs from its Standard, the Launch Options tab carries a
dot and the line under Program reads `Standard for a launcher, 2 changes`. A
capability set on that tab is not a change to the profile and adds no dot.
The dialog takes each tab's own width, as a macOS settings window does
between panes, so the Agent tab stays as narrow as today's dialog.

**2. The Launch Options tab.** The parts editor the owner chose, as the tab
(decision 10). Choices on the left and in the middle, the live argument list
on the right. Selecting a part marks its lines; a changed line carries a bar
in the margin.

```text
 Edit agent
 ────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
                                            [ Agent ]  [ Launch Options • ]

  Command line starts from  [ Standard for a launcher ▾ ]   1 change                                                [ Reset to Standard ]

  Your arguments   always first  │ How options are written                         │ Shown for  [ A review with a scratch folder and skills ▾ ]
   [ --no-extra-output         ] │  Folders         (•) --add-dir=PATH             │    1  /opt/acme/bin/sandbox-run
   [ --skip-skills-upgrade     ] │                  ( ) --add-dir PATH             │    2  --no-extra-output              Your arguments
   [ Add argument ]              │  Lists of rules  (•) one per argument           │    3  --skip-skills-upgrade
                                 │                  ( ) joined by commas           │    4  -p                             Print mode
  Then, in this order            │  Other values    (•) --model NAME               │  ▌ 5  --add-dir=‹skills folder›      Skills folder
   ⠿ Print mode                  │                  ( ) --model=NAME               │  ▌ 6  --plugin-dir=‹skills folder›
   ⠿ Skills folder               │                                                 │  ▌ 7  --add-dir=‹scratch folder›     Scratch folder
   ⠿ Scratch folder              │ What is sent                                    │    8  --allowedTools                 Tool rules
   ⠿ Tool rules                  │  Instructions      [ System prompt ▾ ]          │    9  Write(/‹scratch folder›/**)
   ⠿ MCP servers off             │  Skills            [ By the agent  ▾ ]          │    …
   ⠿ Instructions                │  Writing settings  [ Not sent      ▾ ]          │   20  --disallowedTools
   ⠿ Stream format               │                                                 │   21  WebSearch,WebFetch             Web search: Off
   ⠿ Model and effort            │ ── not in a shared launch file ───────────────  │   22  --strict-mcp-config            MCP servers: Off
   ⠿ Settings read               │ The agent's own tools                           │    …
   [ Add arguments between… ]    │  MCP servers ⓘ         [Off]  Agent's own       │   37  --setting-sources              Settings read
                                 │  Web search  ⓘ  [Off]  Search only  Agent's own │   38  user
                                 │ The launcher itself                             │
                                 │  Setup check ⓘ          [ --version       ]     │  ✓ Passes BetterPullReview's launch checks
                                 │  Strict run checks ⓘ                   [x]      │  Tested today 14:02, version 2.1.322
                                 │                                                 │  [ Test this agent ]

  [ Import… ]  [ Export… ]  [ Copy as a terminal command ]                                                            [ Cancel ]  [ OK ]
```

- **Your arguments** are the entry's Arguments, moved here: always first,
  written as typed. **Add arguments between…** adds a `yours` group after a
  part the reviewer picks (decision 3).
- **Shown for** lists the kinds of run whose arguments differ: an Agent tab
  question, a review with a scratch folder and skills, a tool-free writing
  run (Enhance), a read-only drafting run, the test. Values the host makes at
  launch show as named placeholders; no path, prompt or instruction text is
  shown or stored by the preview.
- **What is sent** holds the two deliveries and, for a custom agent only, each
  hardening part. Choosing Not sent puts what then depends on the launcher
  under the row: `Hooks, auto-memory and Claude's built-in plugins are then
  whatever the launcher sets.`
- **Under the rule** are the settings that are on this tab and not in the
  profile. The rule says so (`Not in a shared launch file`), and its glyph
  says the rest: `Importing or applying a launch file never changes these.`
- **The agent's own tools** holds MCP servers and Web search. The lines they
  decide carry the setting's name and value in the argument list (`Web
  search: Off`, `MCP servers: Off`) and change as the choice changes. Their
  part can be dragged; what it says is set here and never by the profile.
- **The launcher itself** holds the setup check and the switches that are
  about trusting a launcher.
- The three **How options are written** rows cover the common cases. A single
  option is changed from its line's menu (`Write as --model=NAME`,
  `Write as --allowed-tools`), which lists only what the catalogue allows.
- A profile the core refuses shows the rule beside the offending line
  (`38  project   ✕ Only your own settings may be read here`) and OK is off.
- **Copy as a terminal command** quotes the list for the platform's shell with
  empty temporary folders in place of the placeholders, for running the
  launcher by hand as the owner did for [[BPR-2467]]'s table.
- A drag that cannot be honoured does not land; the row says why.

For **Antigravity CLI**, and for a custom agent that speaks its ACP, the tab
is the same one with Antigravity's parts (decision 11):

```text
  Then, in this order                     1  ~/.local/bin/agy
   ·  Subcommand   always here            2  acp                                      Subcommand
   ⠿ Settings folder                      3  --gemini-dir=‹its settings folder›       Settings folder
   ⠿ Restrictions                         4  --include-default-customizations=false   Restrictions
   ⠿ Review agent                         5  --sandbox
   [ Add arguments between… ]             6  --agent=bpr-review                       Web search: Off

                                          ✓ The qualified launch for 1.5.20
```

and after Review agent is dragged above Restrictions, or for a custom agent:

```text
                                          ◆ Says what the qualified launch says, written another way.
                                            Checked each time it starts.
```

Under the list: `The model, the thinking level and MCP servers off are sent in
the session, not on the command line.` Instructions and Skills show their only
values for this protocol (in the message; copied) and are disabled, and MCP
servers shows Off alone. With Web search set to Search only, line 6 reads
`--agent=bpr-review-search` and the verdict says whether a record admits it.
A drag that would leave something unsaid does not land.

**3. Test this agent.** One launch of the run's real shape: the entry's
Program and fixed arguments, a temporary empty workspace, a temporary scratch
folder with the grant's rules, a staged skill holding one marker, instructions
that carry a marker word, and a one-line question that carries a nonce. It
sends no pull request text. The result is a table: a row for each command
line tried, a column for each check.

```text
 Test Work Claude
 ─────────────────────────────────────────────────────────────────────────────────────────────────
  Command line                Starts  Signed in  Folder  Skills  Instructions  Question
  Standard for a launcher       ✓        ✓         ✕       –          –           –     In use
  Folders as --add-dir=PATH     ✓        ✓         ✓       ✓          ✓           ✓     [ Use this ]
  Print mode first              –        –         –       –          –           –     not needed
  Rules joined by commas        –        –         –       –          –           –     not needed

  On Standard, Work Claude started in its scratch folder: its launcher treats a folder written
  as  --add-dir PATH  as where to start.
  2 short requests used of at most 4. It stopped at the first that passed. Claude Code 2.1.322.

  [ Copy launch report ]                                                               [ Close ]
```

- **Test this agent** fills one row, the command line in use, for one short
  request. When every check passes that row is the whole result: `Work Claude
  works as it is set up. Nothing to change.`
- When a check fails and the core has remedies for it, the sentence under the
  table says what happened and **Find a command line that works** tries the
  remedies in order, a row each, one short request each, at most four in all,
  and stops at the first row that passes. Rows it never needed stay dimmed.
- **Use this** saves that row's change to the agent, as **Keep this fix**
  does on a failure card. Nothing is saved by testing.
- The columns are the six checks: it starts and answers in its protocol; it is
  signed in; it starts in the folder it is given; it loads a skills folder; it
  follows instructions as they are sent; it receives the question whole. A
  check after the first failure in a row is not reached and shows a dash.
  There is no web search column: testing one would send a query off the
  machine. An Antigravity agent has a seventh, **Restrictions**: the check
  made at every start, reported fact by fact.
- A test runs on the agent's own model, always (decision 12). There is no
  model for tests: a launcher's model names cannot be guessed, and a test on
  another model does not show that the agent's own model starts.
- Every button that can spend the agent's usage says how many requests, at
  most, before it is pressed. Nothing here runs unasked: not on save, not on
  import, not at startup (decision 5).
- A check judged from the startup report alone (the folder, the skills, the
  tools, MCP) stops the agent as soon as that report is in, as a run does
  today for a wrong folder. Whether a harness has already spent a request by
  then is measured for stock Claude and Codex and stated in the words.
- The result is kept with the entry: the profile tested, the agent's reported
  version and the time. A later run whose startup report names another
  version adds one line to a failure: `Its version changed since it was last
  tested (2.1.322 to 2.1.330).` That costs nothing and is usually the news.
- **Test every kind of run** was dropped (owner, 2026-12-03): each kind would
  be a real agent run, and saving already renders and checks every kind of
  run. A kind that fails in use gets the failure card's fix and Find a
  command line that works.
- Tests-on builds test the fixture agent, as every look does.

**4. A failed run offers the change.** The existing failure card, with a
remedy when the core has one.

```text
  Work Claude started in its scratch folder, not in this pull request's workspace.
  Its launcher treats a folder written as  --add-dir PATH  as where to start.

  Fix    Write folders as  --add-dir=PATH
         [ Try this fix ]      Asks your question again with this one change.

  [ Open Launch Options… ]   [ Copy launch report ]   [ Show details ]
```

then, when the retried run answers:

```text
  That worked: Work Claude started in the workspace.
  [ Keep this fix for Work Claude ]   [ Not now ]
```

- **Try this fix** is Ask again ([[BPR-1876]]) with one profile edit applied
  to that run only. It costs what asking again costs and nothing is saved
  until **Keep this fix**.
- Keeping a fix keeps the agent's identity and its conversations (decision 7).
- **Open Launch Options…** opens Edit agent on that tab with the part marked.
- **Copy launch report** puts on the clipboard the argument list with every
  value as a placeholder, the profile and its changes, the failure, the exit
  code, the reported version and which folder it started in (workspace,
  scratch, skills or other). The reviewer's own arguments appear as `‹your
  argument 1›` unless they tick to include them. Nothing is logged that is
  not logged today; diagnostics gain only the profile's base, its count of
  changes and a remedy's stable name.
- A failure with no shape remedy shows no Fix row and says so plainly: the
  buttons remain.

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
| Started in some other folder | No one-press fix. "If its launcher has an option for the folder to start in, add it on Launch Options with `{workspace}`." |
| Not signed in at once, on a kind of run where another kind answers | Put Print mode first; then don't send the writing settings |
| The named skills were not loaded (`skills_not_loaded`) | Skills copied into the request |
| The test's instruction marker is missing from the answer | Instructions in the message (Codex: at the start of the prompt) |
| "Input must be provided…", or the test's nonce is missing | Join the rules by commas; then move the several-valued parts before Print mode |
| A nonzero exit whose error text names an option this launch wrote | That argument is marked in the preview, with the catalogue's other spellings for it |
| Codex reports another folder, or refuses `--cd` | `-C PATH`; `--cd=PATH`; then not sent, with the folder shown as unverified |
| A granted write failed inside a launcher (Codex) | Not an edit: a link to Rely on the launcher's sandbox and its warning |
| A tool or MCP server the run may not have, on a custom agent | Not an edit: a link to Strict run checks and its warning |
| Antigravity did not use BetterPullReview's settings folder (the check at start) | Each other spelling the catalogue has for the folder option; then the folder first after `acp`. With none left, not an edit: "Its launcher does not pass the folder on, or cannot reach it." |
| Antigravity did not load BetterPullReview's review agent | Each other spelling the catalogue has for the agent option; then the agent last. With none left, not an edit |
| Antigravity's settings did not load, or it started in `auto` mode | Not an edit: the folder was used and its contents were not. The launch report says which |
| Antigravity: no record for this version, platform or Web search value | Not an edit: no profile can supply a qualification record. Today's refusal and its words stay, and name Web search when Search only is what has no record |

An edit is the same typed value the editor produces, so a remedy can only do
what a person could do by hand, and it passes the same checks before it is
offered. A capability setting is never applied by a press here.

No remedy is about web search. What the web rules say is the Web search
setting's and the catalogue's, so the table has no row that could loosen
them, and a search that runs while the setting is Off is a fault in the
catalogue ([[BPR-2437]]), answered by a release.

### Each regression under this design

| Card | The setting that fixes it | What points to it |
|---|---|---|
| [[BPR-2467]] | Folders: `--add-dir=PATH` | The failure card and the test: "started in its scratch folder", Try this fix |
| [[BPR-2306]], [[BPR-2178]] finding 1 | Drag Print mode first | Not signed in within a second while Check's sign-in passes: "Put Print mode first" |
| [[BPR-2142]] | Lists of rules joined by commas, or the rule parts moved before Print mode. The core's several-values rule already refuses the unsafe orders | "Input must be provided…": the fix row |
| [[BPR-2463]], [[BPR-1916]] | Skills: copied | `skills_not_loaded`, which already names the setting, becomes Try this fix |
| [[BPR-2140]], [[BPR-2305]] instructions | Instructions: in the message | The test's marker word is missing |
| [[BPR-2259]] | BetterPullReview's writing settings: not sent (now Standard for a launcher) | A writing run is not signed in: its failure card's fix |
| [[BPR-2242]] | At the time, Settings read: your own instead of none. Today the core requires `user`, so there is nothing left to choose | The same split between kinds of run |
| [[BPR-1375]] | `--bare` would have been a hardening part a custom agent could not send. Claude Code added as itself would still have needed the release that changed Standard | Writing runs not signed in while the Agent tab answers |
| [[BPR-2441]] | Work folder: `--cd PATH`, `-C PATH`, joined, or not sent | Codex reports another folder, or exits naming `--cd` |
| [[BPR-2440]] | Your own arguments with `{workspace}`, where the launcher has such an option. The folder check stays compiled | The test fails "Starts in the folder it is given" at setup, before any review |
| [[BPR-1769]], [[BPR-2320]], [[BPR-2348]], [[BPR-2178]] finding 2 | None needed: Check and the test run the entry's own Program, fixed arguments and working folder through the run's path | The preview shows the exact list Check runs |
| [[BPR-2437]], Codex | A stopgap only: `-c web_search="disabled"` as one of the reviewer's own arguments, accepted because it only tightens. What the `web-search` part says is the catalogue's, so the lasting fix is still a release | Tool activity shows the search with its query (RFC-BPR-0132) while the argument list reads `Web search: Off`. No Fix is offered |
| [[BPR-2437]], Claude | None needed: the renderer writes one allow list and one deny list from the grant and the Web search setting together, and the several-values rule covers both in every order a profile can give | The editor refuses an order that leaves either list open |
| [[BPR-2307]] | Rely on the launcher's sandbox, unchanged and outside the profile | A granted write that fails links to it |
| [[BPR-1912]], [[BPR-1918]] | Strict run checks, unchanged and outside the profile | A refused tool on a custom agent links to it |
| [[BPR-2429]] | **None for the fix itself:** BetterPullReview's own settings folder was a part the launch did not have, and a new part is a release. The relative folder cannot be written: the value is the host's and the core checks it is absolute. A launcher's rule about how the folder is written is now a setting | The check at start: "Antigravity did not use BetterPullReview's settings folder", before anything is sent. The course saw this once; the application now looks at every start |
| [[BPR-2431]] | **None for the fix itself:** the review agent was a new part too. A launcher that needs `--agent` written or placed another way is a setting | The check at start: "Antigravity did not load BetterPullReview's review agent" |
| [[BPR-1827]], [[BPR-1891]], [[BPR-1896]], [[BPR-1899]], [[BPR-2305]] warnings | **None.** What BetterPullReview accepts in a reply is where its safety checks are, and stays compiled (decision 1) | The launch report and the version line shorten the next one; the fixture quirks below keep these from coming back |

Counted plainly, leaving out [[BPR-1301]] and [[BPR-2304]], which are
context: of 26 cards, 13 are answered by a setting, four of them within the
limits their rows state ([[BPR-1375]], [[BPR-2242]], [[BPR-2440]],
[[BPR-2437]]); 3 cannot happen once there is one launch path; 3 are existing
capability settings the diagnostics now reach; and 7 stay code: the five
reply-side cards, counting [[BPR-2305]], whose config warnings are the part
that stays, and Antigravity's two. [[BPR-2178]], [[BPR-2305]] and
[[BPR-2437]] each also have a part in another row.

The two Antigravity cards stay code for what they added: each put a new part
into the launch, and what a launch must say is the core's. Two things change
for them. Their silent fallbacks, which only the qualification course could
see, are looked for at every start. And a launcher's rule about how those
parts are written is a setting, as it is for Claude and Codex (decision 11).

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
  catalogue and rendered for every kind of run and every Web search value
  before it is offered. A part, option or form the catalogue does not have is
  reported as written by a newer BetterPullReview and nothing of that profile
  is applied. A hardening part not sent needs its tick, as relaxed checks do
  (`agent_import_choice::AcceptRelaxedChecks`).
- **Exact text.** A profile's own arguments are shown in full before export
  and before import, as an agent's fixed arguments are.
- **What does not travel.** A profile applied to another agent brings its
  order, spelling, delivery and `yours` groups. It does not bring Arguments
  (the `fixed` part is that agent's), Check, or any capability: Web search,
  MCP servers, Strict run checks and Rely on the launcher's sandbox stay as
  the receiving agent has them. An Antigravity profile holds what a Claude
  or Codex one does, and a launch it changes is "not qualified as written".
- **No fetching.** BetterPullReview does not download profiles (decision 4).
- **Schema.** `Schema` is 1. A profile of a higher schema is refused whole.

### Carrying over what exists

- Every entry starts on its Standard: Claude Code added as itself on
  Standard, a custom Claude agent on Standard for a launcher, Codex and
  Antigravity entries on theirs.
- An entry's **Instructions** and **Skills** values move into its profile's
  Delivery (decision 2). An entry that had System prompt and native skills
  differs from Standard in nothing. The Profile Settings file keeps writing
  `instructions` and `skills` beside `launch` for readers of version 5.
- The store gains one row per entry that differs from its Standard. A row
  that cannot be read leaves that entry on Standard and marks it Not tested;
  it never refuses the agent list ([[BPR-2254]], [[BPR-2307]]).
- Arguments, Check arguments, Model, Effort, MCP servers, Web search, Strict
  run checks, Rely on the launcher's sandbox, Scratch folder starts and Build
  and run tests keep their values and their meaning. Six of them are shown
  on another tab; none is stored differently.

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
| `user-web-search-live` | [[BPR-2437]] | Codex mode: reports a completed search unless both web overrides are among its arguments |
| `relative-settings-folder-falls-back`, `unknown-agent-falls-back`, `drops-agent-option`, `starts-in-auto` | [[BPR-2429]], [[BPR-2431]] | Antigravity mode. The fixture writes the start log a qualified version writes. These make it log a fall back to the default folder or to the default agent (a relative folder, an agent file not found, a launcher that does not pass `--agent` on), or report `auto` mode. The check at start refuses each before a prompt is sent |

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
  changes how local programs are started. The owner chose files only
  (decision 4).
- **Antigravity's arguments locked to a record's exact list.** The previous
  draft: a profile could add its own arguments and nothing else, because a
  record is evidence for exact arguments. The owner chose one rule for every
  agent (decision 11). What the lock gave is kept by the compiled check on
  what is said and the check at each start. What it cost, a release for
  every launcher rule and no custom agent, is gone.
- **Qualifying a changed launch on the reviewer's machine.** Running the
  course from the application would turn "not qualified as written" into
  "qualified here". The course plants files, spends many requests and takes
  minutes. Left out; possible later as a button beside Test this agent.
- **Web search as a part a custom agent may not send.** It would mirror
  `writing-settings`. Refused: the setting already has the value that sends
  nothing (the agent's own configuration), shown where the reviewer chose
  it; a second way to reach the same launch from a shared file would let a
  profile change what the scope line promises.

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
- RFC-BPR-0132: the argument checks gain the web search expectation, which
  that RFC left to the builder; its table of what each value writes is
  unchanged.
- RFC-BPR-0131: the launch is rendered through the catalogue. A record's
  arguments become what a launch must say, where today they are the only
  list that may be started; the check at each start joins the run; a custom
  agent may speak Antigravity's ACP. The records, the course, the settings
  folder and the version admission are unchanged.
- `docs/development/settings.md`: Edit agent's two tabs and what each holds;
  "A custom agent cannot be made to speak Antigravity's protocol" no longer
  holds.
- `docs/architecture/security-threat-model.md` also records what an
  Antigravity launch that is not qualified as written has not had observed.
- RFC-BPR-0104 AC11 is not amended: "each option that takes several values is
  followed by another option" stays the core's rule for every profile.

### Boundaries

- No change to a launcher, to what a launcher is trusted with, or to the
  environment allowlist.
- No change to any decoder or to any check on what an agent reports.
- No profile for the plain-text harness, which is given no arguments.
  Antigravity CLI (RFC-BPR-0131) is on `main` and is a plain entry: it has
  its Standard catalogue like the others; web search (RFC-BPR-0132) adds
  its options as a required part.
- No change to a qualification record, to the course that makes one, to
  which versions and platforms it admits, or to which Web search values a
  protocol offers.
- No Antigravity part is a hardening part. `--sandbox` under a launcher with
  a sandbox of its own is the question [[BPR-2307]] answered for Codex with a
  capability setting, which `build_agent_launch` refuses for Antigravity
  today. This RFC does not extend it.
- No grant, personal MCP or system prompt for Antigravity that
  `core::protocol_capabilities` does not give it today.
- No setting changes its meaning or its stored form by moving to another tab.
- No automatic test, probe or download.

### Architectural allocation

| Layer | Owns |
|---|---|
| `src/core/` | The catalogues, Antigravity's among them; `launch_profile`, its validation and its portable form; `launch_intent`; `render_launch_arguments`; the existing argument checks, run on the rendering, with the web search expectation and `inspect_antigravity_arguments` added; an Antigravity launch's standing and `admit_antigravity_start`'s verdict from typed start facts; `launch_remedies` and applying an edit; the preview's projection; the test's verdict from what was observed |
| `src/application/` | Filling the intent for each run kind; the one launch path; running a test or a tried fix through the agent process port and posting its typed completion; reading and writing profiles through the store port; import and export; reading Antigravity's start log in its own settings folder, bounded, and passing on booleans only |
| `src/adapters/agent/` | Binding the closed list of placeholders at launch. It decides nothing about order or spelling |
| `src/adapters/sqlite/` | One table of per-entry differences |
| `src/adapters/qt/` | Edit agent's two tabs, built from the Settings pages' rows, switches and segmented choices; the Launch Options editor and its argument list, the test table, the failure card's fix, the import preview. No process, file or store effect |
| `tests/` | The fixture agent's quirks; the equivalence lists; the regression courses |

## Decided by the owner

Two attended reviews, both handed back on 2026-12-03. The text refers to the
numbered ones as "decision N".

**The first**, `86704c210ea3044ee5c13c78e9e8b97e` (state
`~/.mask/attended-review-sessions/bpr-launch-profile-mockups-20261202`): the
four surfaces, and decisions 1 to 8, each accepted as recommended with no
note.

| Surface | Decided |
|---|---|
| Where the setting lives | A tab inside Edit agent (alternative C), named **Launch Options**, on the condition that it simplifies the basic agent settings. How it does is under [The surfaces](#the-surfaces), item 1 |
| The editor | A parts list with a live argument list (alternative A) |
| A failed run | Try the fix, then keep it (alternative A) |
| Test this agent | A table of the command lines tried (alternative B) |

1. **What BetterPullReview accepts in a reply stays compiled.** Five
   inventory cards stay code fixes; in exchange no file can relax a safety
   check.
2. **Instructions and Skills move into the profile**, so everything a
   launcher can break is in one place and one shared file can fix it.
3. **A profile may hold the reviewer's own arguments between parts, with
   `{workspace}` and `{scratch}`**, checked like the application's own.
4. **Updated profiles arrive only as a file someone imports.** Nothing is
   fetched.
5. **A test costs one short request on the entry's own model; Find a command
   line that works at most four.** Each is stated before the press and none
   is automatic.
6. **Claude Code, Codex and Antigravity CLI added as themselves may be
   customised in order and spelling; not sending a hardening part stays a
   custom agent's.** Decision 11 confirms it for Antigravity, which has no
   hardening part.
7. **Changing a profile keeps the agent's identity and its conversations**,
   as [[BPR-2307]] reasoned for the launcher's sandbox.
8. **The question stays on standard input for every profile.**

**The second**, `13219bff8f0b04ee9555a217aa10e4fa` (state
`~/.mask/attended-review-sessions/bpr-launch-options-tab-20261202`):
decisions 9 to 12, all accepted, two with notes.

9. **The Agent tab is simple enough, with two changes.** The owner: "It's
   simple enough but those toggle options are ugly, can we use the same
   toggle style from other settings menu settings? Actually shouldn't those
   MCP and Web Search be in Agent or Launch Options?" The controls become
   the Settings pages' switch and segmented choice. MCP servers and Web
   search move to Launch Options, as capabilities outside the profile that
   no profile can weaken.
10. **The Launch Options tab is the parts editor.** Accepted as drawn;
    decision 9 then adds "The agent's own tools" to it.
11. **Antigravity works as Claude and Codex do, custom agents included.**
    The question asked whether its arguments should be locked and Accept was
    pressed, with this note: "It should work the same as the codex/claude
    launch otpions. Includng allowing custom agents with the ACP options."
    The note is taken as the decision. Its arguments are not locked, a
    custom agent may speak its ACP, and what the lock protected is kept by
    [the compiled check and the check at each start](#antigravity-qualified-or-checked-at-start).
12. **Tests always use the agent's own model.** There is no test-model
    setting. This closes the part of decision 5 that had no note.

## Open questions for the owner

None.

Two things are for the card that builds the check at start to establish
before it proceeds. Neither is the owner's to choose.

- **When the start log is complete.** That Antigravity 1.5.20, on macOS and
  on Linux, has written the lines the check reads by the time `session/new`
  answers. The course reads the log after its turns, so this has not been
  observed. If a line comes later, the check moves to the earliest point at
  which all of them are written, and this RFC is amended first if that point
  is after a prompt.
- **Which other spellings Antigravity accepts.** The catalogue starts with
  the record's own spellings and gains another only from a course run with
  it. Until one is added, a profile can reorder Antigravity's parts and add
  its own arguments, and has no spelling to choose.

Both were measured on 2026-12-03 ([[BPR-2488]],
`docs/verification/BPR-2488-antigravity-start-log/`). The start log is
complete by the time `session/new` answers on macOS arm64 (1.5.20) and Linux
x86_64 (1.5.23, the only release its installer offers), so the check stays
after `session/new` and before the first prompt and nothing here is amended.
Separate `--gemini-dir PATH` and `--agent NAME` start cleanly on macOS 1.5.20;
measured at start only, they do not enter the catalogue without a full course.

## Acceptance

- **AC01:** With no profile changed, every kind of Claude, Codex and
  Antigravity launch, under every Web search value its protocol offers,
  writes the same arguments in the same order as the build before this RFC,
  shown by lists captured from that build.
- **AC02:** An entry's order, an option's spelling, a list's form, a delivery
  and a hardening part's sending can each be changed on Launch Options, and
  the next launch of that entry is written that way without a restart.
- **AC03:** Check, the test, the preview and a run of one entry start the same
  Program with the same fixed arguments and the same rendering for the same
  kind of run; the preview's list for a kind of run is the list that run is
  started with, placeholders aside.
- **AC04:** No profile, edited, imported or damaged on disk, starts a launch
  the core's argument checks refuse today; such a profile cannot be saved or
  applied, and the editor names the rule and the argument.
- **AC05:** A required part is rendered whatever a profile says; a hardening
  part can be not sent only by a custom agent, and that is shown on the
  Launch Options tab, in the argument list and in an import's preview.
- **AC06:** A profile's own arguments are covered by the same checks as the
  application's; `{workspace}` and `{scratch}` are replaced only by folders
  the host made for that launch.
- **AC07:** Test this agent sends no pull request content, runs on the
  entry's own model, states its largest number of requests before it runs,
  never runs unasked, and reports each check separately with the first
  failure's remedy.
- **AC08:** For each Shape card of the inventory, a fixture course runs the
  command line that shipped before its fix against the matching quirk, sees
  the failure name the setting, applies the offered edit and sees the run
  answer. For [[BPR-2437]]'s Codex half the edit is the reviewer's own
  tightening argument; for [[BPR-2429]] the course shows the launch refused
  before a session, since no edit is offered.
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
  Arguments, Check, MCP servers, Web search, Instructions and Skills
  behaviour and needs no action.
- **AC13:** The owner, on a frozen tests-on build with the fixture agent
  entries, accepts the Agent tab, the Launch Options tab, the test table and
  the fix flow (attended review, one question per surface).
- **AC14:** `architecture_boundaries`, the `core-only` preset and
  `python3 scripts/verify_documentation.py --root .` pass.
- **AC15:** No profile, edited or imported, makes a launch whose web access
  is wider than the entry's Web search setting and the kind of run allow: for
  an effective Off the rendered list denies search and fetch (Claude) or
  carries both overrides (Codex) with nothing later undoing them, for Search
  only it denies fetch, and an argument of the reviewer's that allows a web
  tool is refused at save. A profile that only moves or respells the web
  rules is accepted.
- **AC16:** An Antigravity launch is started only when its rendered
  arguments say what the admitted record says: `acp`, the host's settings
  folder once, each of the record's options once with its value, and nothing
  that contradicts them, in any order and spelling the catalogue allows. A
  profile that drops, repeats or contradicts one cannot be saved. The Launch
  Options tab, the review's scope line and the launch report say whether the launch is the
  qualified one or is not qualified as written.
- **AC17:** The Agent tab holds Name, Speaks, Program, Model, Effort, Scratch
  folder starts and Build and run tests, and shows the entry's arguments and
  its profile's name read-only under Program. Arguments, Check, MCP servers,
  Web search, Instructions, Skills, Strict run checks and Rely on the
  launcher's sandbox are on Launch Options with the values and the warnings
  they have today. On both tabs an on/off setting is the Settings pages'
  switch row and a choice among named values is their segmented choice.
- **AC18:** Every Antigravity start, qualified or not, is checked before the
  first prompt is sent. A fixture that logs a fall back to the default
  folder, settings that did not load, the default agent, or `auto` mode is
  refused with that fact named and nothing sent, and the reader passes on
  booleans only.
- **AC19:** A custom agent can be added that speaks Antigravity's ACP. It
  starts on Standard (Antigravity ACP), is shown as not qualified as
  written, and is held to AC16, AC18 and the version admission that
  Antigravity CLI added as itself has.

## Cards

Filed 2026-12-02. The [milestone plan](plans/launch-profile-v1/MILESTONES.md) groups them.

| Card | Scope | Stage |
|---|---|---|
| [[BPR-2479]] | Core: catalogues (Claude, both Codex, Antigravity), `launch_profile`, `launch_intent`, the renderer, the web search expectation, `inspect_antigravity_arguments` and the launch standing, the equivalence lists (AC01, AC15, AC16) | 1: no visible change |
| [[BPR-2480]] | Application and agent adapter: the one launch path; placeholders replace the `--cd` index and `drop_writing_settings`; Check through it (AC03) | 1 |
| [[BPR-2481]] | Store and carry-over: the differences table, Instructions and Skills into Delivery (AC12) | 1 |
| [[BPR-2482]] | Fixture agent quirks and the regression courses (AC08) | 1 |
| [[BPR-2483]] | Qt: Edit agent's two tabs from the Settings pages' rows, switches and segmented choices; the Launch Options editor and the argument list (AC02, AC04, AC05, AC17) | 2 |
| [[BPR-2484]] | Test this agent, its kept result and the version line (AC07) | 2 |
| [[BPR-2485]] | Core remedies; Try this fix and Keep this fix on the failure card; Find a command line that works; the launch report (AC09, AC10) | 3 |
| [[BPR-2486]] | Sharing: file version 5, launch profiles on their own, the import preview (AC06, AC11) | 3 |
| [[BPR-2487]] | The owner's look on a frozen fixture build; the amendments named above; closeout (AC13, AC14) | 4 |
| [[BPR-2488]] | Antigravity: the check at each start and the fixture's start log; **Speaks** offers Antigravity (ACP) for a custom agent; the standing on the tab, the scope line and the launch report (AC18, AC19) | 2 |

A custom agent that speaks Antigravity's ACP cannot be made on `main` today
(it can only arrive in an import). [[BPR-2488]] is the card that adds it. It
starts by establishing the first point under
[Open questions](#open-questions-for-the-owner).

Stage 1 ships alone and is worth having by itself: it removes the three-place
assembly, makes Check launch what a run launches, and leaves every historical
launcher rule as a named fixture course.
