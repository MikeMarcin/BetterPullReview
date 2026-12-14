---
id: "RFC-BPR-0104"
title: "A scratch folder for agent scripts, and opt-in builds and tests"
status: "Auto-Verified"
metadata: {"origin":"owner notes, 2026-11-10, note 15","inspected_revision":"b12269ea9ad1ff07afe8ec31812875b89d870e5a","milestone_plan":{"id":"v0-5-0-prerelease-targets-v1","path":"docs/rfcs/plans/v0-5-0-prerelease-targets-v1/milestone-plan.json"},"mandate_revision":"v0-5-0-prerelease-targets-r1","baseline":"dc5453afa3ba0e1620fe30bf97b17211e09ba4bd"}
---

# A scratch folder for agent scripts, and opt-in builds and tests

## Problem and grounded current behavior

An agent said "I can't write files in this session, so a script-based parity
check is out" and then did the check a slower way. The owner asks whether an
agent can write disposable scripts without touching tracked files, and would
like to be able to let it build and run tests
([note 15](assets/v0-5-0-prerelease-targets-v1/SOURCE_NOTES.md)). In the inspected code:

- An ordinary Agent tab run launches Claude with `-p`, stream-JSON input and
  output, and the model and effort; a native session adds `--resume`
  ([agent_launch.cpp](../../src/application/src/agent_launch.cpp)).
  It passes no permission mode, no allowed or disallowed tools and no added
  directory. What the agent may do is whatever the reviewer's own agent
  configuration allows without a prompt, since a headless run cannot ask.
  That is the likely reason for the refusal; it was not reproduced.
- Only the tour's runs are restricted by BPR, to a read-only tool list
  ([agent_launch.hpp](../../src/application/include/bpr/application/agent_launch.hpp)).
- The agent's working directory is its workspace: a disposable checkout of
  the pull request's head with no remote, or a checkout the reviewer chose
  ([agent_workspace.cpp](../../src/application/src/agent_workspace.cpp),
  [agent_invocation_host.cpp](../../src/application/src/agent_invocation_host.cpp)).
- Per-agent settings live on `agent_entry`
  ([agent_entry.hpp](../../src/core/include/bpr/core/agent_entry.hpp)):
  model, effort, arguments and the run-check options.

RFC-BPR-0011 requires BPR to "Preserve each agent's own model, GitHub, AWS,
sandbox, approval, and credential boundaries". RFC-BPR-0060 forbids
claiming a sandbox that same-user checks do not provide, and holds that
untrusted content cannot execute code.

## Proposed behavior and boundaries

### The scratch folder

Each agent session can have a **scratch folder**: a directory BPR creates
for that session in its own application data, outside the repository and
outside the agent's workspace. When it is on:

- The agent is told the folder's path and that it may create, change and run
  files there, and nowhere else.
- BPR asks the agent's own permission system to allow exactly that: writes
  confined to the folder, and execution of files in it. The workspace and
  every other path remain as the reviewer's own agent configuration has
  them. BPR passes no broader allowance.
- A script run from the folder can read the workspace. That is its purpose.
- The folder lives and dies with the session's workspace under
  RFC-BPR-0096, counts toward the same storage bound, and is limited to 256
  MiB; a write past the limit is refused and the agent is told why.
- The reviewer can open the folder from the session, and a turn's folded
  activity line ([RFC-BPR-0103](RFC-BPR-0103-agent-work-is-visible-and-a-turn-ends-when-the-work-does.md))
  lists the files written and the commands run.

### On to begin with, and remembered per pull request

The owner settled this on 2026-11-10: "Should start on, can have that
initial state be a setting in the agent settings. And should remember your
setting as you change it within a PR."

- Each agent's settings hold **Scratch folder starts** with the values On
  and Off, beside its model and effort. It ships On, for a newly added agent
  and for an agent carried over from an earlier version.
- In a pull request, the reviewer turns the scratch folder off or on from
  the grant line in the Agent tab. The change takes effect at the next turn;
  a running turn keeps the grant it was launched with.
- BPR remembers that choice for that pull request and that agent, through
  New session, closing the pull request and restarting the application.
  Another pull request is not affected, and neither is the agent's starting
  state.
- A pull request where the reviewer has not changed it follows the agent's
  starting state, including a later change to that state.

### Builds and tests

**Build and run tests** is a second, separate setting, off until the
reviewer turns it on in the agent's settings. When it is on for the
agent, and the agent's workspace is the disposable checkout, the agent may
run build and test commands in that workspace and write build output there.
It is never available for a checkout the reviewer chose: BPR does not let an
agent write into the reviewer's own working tree. The setting shows as
unavailable there, with that reason.

Building runs the pull request's own code. The first time in each pull
request, BPR asks: "Building runs this pull request's code on this computer
with your account's rights. Allow for this pull request?" Declining leaves
the agent reading and scripting only.

### Saying what is granted, and what is not

- The Agent tab states the current grant in one line beside the agent pill:
  "Reads only", "Writes only in its scratch folder", "Builds and tests in
  its disposable checkout". The line is always shown, and it is the control
  that turns the scratch folder off or on for this pull request.
- Because the scratch folder is on to begin with, the line and the agent's
  run details are where the reviewer learns that a script the agent writes
  runs with the reviewer's rights.
- BPR's wording never calls this a sandbox. Where the agent's own runtime
  enforces a real boundary (Codex's workspace-write sandbox confined to the
  folder, with network off), the agent's run details say so. Where it does
  not, they say the grant is a permission rule the agent follows, and that a
  script runs with the reviewer's rights.
- Network access is never granted by BPR. It stays as the agent's own
  configuration has it.

### Amendment: the grant line is in the picker's menu (2026-11-11, [[BPR-2051]])

The owner chose, on 2026-11-11, one agent picker for the pull request in an
always-present footer of the pull request window ("A + footer 1", design
[record](../design/BPR-2051-agents-roster-and-footer/README.md)), in place
of the per-drawer pickers. The Agent tab no longer has an agent pill for a
grant line to sit beside, so the grant moves with the picker:

- The footer picker's menu states the current grant for the chosen agent in
  this pull request, under the agent's model and effort: "Scratch folder in
  this pull request" (checked while on), then "Builds and tests are off for
  Claude Code" or "Builds and tests in its disposable checkout". Checking
  or unchecking the scratch folder item is the control that turns it off or
  on for this pull request and agent; it takes effect at the next turn, as
  above.
- Everything else in this RFC stands: what is remembered, for which pull
  request and agent, the starting state in the agent's settings, and the
  wording rules. Where this RFC says "the grant line in the Agent tab", read
  "the grant item in the footer picker's menu". AC05 and AC09 are amended
  to match: AC05's "Agent tab's grant line" is the footer picker's grant
  item, and AC09 turns the scratch folder off from that item.

### Amendment: two toggles, a set limit, and folders that go (2026-11-11, owner look `e97c6a3d`)

The owner rejected the picker's grant item ("All this grey explainer text I
think should be in tooltips instead of taking space in here … \"Scratch folder
in this pull request\" should be something more like \"Use scratch folder\" …
\"Builds and tests are off\" Seems to be this should be \"Allow build and run
tests\" and a toggle just like use scratch") and the turn-start bound ("This
needs to be a configurable setting. We also need to make sure that we clean up
scratch folders somehow … our app doesn't just consume disk space without
bounds"). An independent critical review of the launch allowances
(pass-with-findings) asked, among other things, that the picker state only what
the launch carries. So:

- **Two toggles.** The footer picker's menu has, under the model and effort,
  **Use scratch folder** and **Allow build and run tests**, both checkable and
  both for this pull request and agent. Every explanation (what it allows,
  what enforces it, why it is unavailable) is the toggle's tooltip; the menu
  has no explanatory lines, no "runs the program setup found" line and no
  /model line. A toggle is checked only while the next turn's launch carries
  what it names, and is unavailable, with its reason, when the launch cannot
  (no place for a folder on this computer, the reviewer's own checkout for
  builds, or a refused grant). A full folder reads "Use scratch folder
  (full)". This replaces the grant line and its three states: AC05 is the
  toggles matching the launch.
- **Builds per pull request.** Checking Allow build and run tests is this pull
  request's answer to the build question; unchecking declines. The agent's
  Build and run tests setting decides only whether a pull request with no
  answer asks before its first turn; with it off, the toggle still turns
  builds on for one pull request.
- **/model and /effort** are named, as the Model and Effort menus' tooltips,
  only for an agent that runs the claude or codex it names (no program of its
  own, or one with that name) and whose own arguments do not already set the
  model or effort.
- **The limit is a setting**: Settings › Agents & context, Scratch folder
  limit, 256 MiB to begin with (16 MiB to 64 GiB). A turn that starts with
  the folder at or past it gets no write allowance there and is told why; a
  turn that reaches it is stopped after the step that did, and the reviewer is
  told why. A step that writes past the limit finishes first, so a folder can
  end above it by what that one step wrote. This replaces AC03's "refuses a
  write past 256 MiB": the bound is the set limit, enforced by stopping.
- **Folders go.** A scratch folder unused for the kept days (30 to begin with;
  a setting, or kept until cleared) is removed when the application starts;
  Settings shows what the folders hold and has Clear scratch folders (not
  while a question runs; the folders of the open pull request's agents stay).
  Removing folders and retained workspaces when a pull request is merged,
  closed or left, and Insights' disk use, are [[BPR-2101]].

### Amendment: what the grant composes with (2026-11-11, critical review)

- **Codex.** BPR's permissions profile replaces the configured one and asks
  for no approval, so it is passed only where it cannot widen the reviewer's
  configuration: none is passed when the reviewer's Codex configuration (the
  user's `config.toml` or a managed one) has a permissions profile of its own,
  an approval policy other than on-request, on-failure or never, or cannot be
  read, or when the agent's own arguments choose a profile, sandbox or
  approval. Both toggles then read unavailable with the reason. Where the
  configuration has only a sandbox mode, every legacy mode already reads the
  whole disk, so `":root"="read"` reads nothing the reviewer's did not.
- **Claude.** The rules are `Write` and `Edit` under the folder and
  `Bash(RUNNER FOLDER/*)` for python3, python, node, ruby and perl; nothing
  runs a file directly and nothing changes a mode. A granted run is denied
  `Bash(*/..*)`, so no runner reaches a file outside the folder by a parent
  step. The build programs keep `Bash(NAME:*)`; the build toggle's tooltip
  says they run with any arguments, in any folder, including commands that
  install or publish.

### Amendment: the re-review's findings (2026-11-11, second round)

- **Codex.** The configuration read is the one the launched Codex reads:
  `.codex/config.toml` under the home BPR passes it (BPR passes no
  `CODEX_HOME`, so one set for BPR itself is not Codex's),
  `/etc/codex/config.toml` and `/etc/codex/managed_config.toml`. In the
  reviewer's own checkout Codex is given no grant: it reads that checkout's
  `.codex/config.toml` once the reviewer trusted it, and BPR's profile would
  replace it. The agent's own arguments compose only when every flag is one
  known to leave permissions alone; an attached value counts as its flag's
  (`-pwork` is `--profile work`). A byte-order mark is not part of a key; an
  inline table under `profiles` cannot be judged and refuses.
- **Claude.** The parent-step denial names each runner
  (`Bash(python3 */..*)` and the others) and rides only a writable scratch
  folder, so a build program's `cmake ../..` is not denied. A turn that
  starts with its folder full gets the folder to read and no run rule: such a
  turn is not watched, and a script Claude runs is not confined.
- **The picker.** "Full" and a folder that could not be made are kept per
  pull request and agent; a kept folder is remembered with its pull request,
  so after a restart the picker measures it and Clear scratch folders keeps
  the open pull request's folders.

### Amendment: the pull request's own agent settings never load (2026-11-11, third round)

The checkout BPR makes holds the pull request's files, and those can include
the agents' own project settings. Established live against Codex 0.167.0 and
Claude Code 2.1.319 (ledger, [third round](../verification/RFC-BPR-0104.md#third-review-round-2026-11-11)):
Codex, when the turn's working folder was writable (a build grant, or the
reviewer's own `workspace-write` mode under `exec` with no grant at all),
wrote `trust_level = "trusted"` for the checkout into the reviewer's
`~/.codex/config.toml` and loaded the checkout's `.codex/config.toml`, whose
`mcp_servers` ran outside the sandbox with the reviewer's rights and the
network; Claude Code, which skips its workspace trust dialog under `-p`, ran
the checkout's `.claude/settings.json` and `.claude/settings.local.json`
hooks, `apiKeyHelper` and `.mcp.json` servers, with no grant at all.

- **Every launch in a checkout BPR made** names it, by the path the turn runs
  in, its canonical path and the path the system reports for the opened
  folder (the spelling Codex keys a project by; under a macOS firmlink it is
  not the canonical one), and a checkout that cannot be resolved is not
  launched in. Codex gets `-c projects={"PATH"={trust_level=
  "untrusted"},…}`, which is merged into the reviewer's `projects` table for
  the run and overrides any entry for those paths (fourth review: it merges,
  it does not replace the table): the checkout's configuration, hooks and
  rules are not loaded and Codex writes nothing to the reviewer's
  configuration. Claude Code gets
  `--setting-sources user`: no project or local settings, project MCP
  servers, skills, agents or commands. The reviewer's own checkout keeps
  their settings (and Codex is given no grant there, as before).
- **A grant needs it.** A Codex grant, and any build grant, launches only
  with the checkout so named, and a build only in that checkout.
- What still reaches the agent from the pull request is text: its
  `AGENTS.md` or `CLAUDE.md`, and for Codex its skills, which Codex loads
  untrusted. Whatever they ask is held by the same rules and sandbox as any
  other request.
- The agent's own `-c` arguments are read as Codex reads them, including
  `-c=KEY=VALUE` (one `=` is the flag's); a `-c` with no key refuses.

### Amendment: MCP servers are a per-agent setting, off by default; options that take several values come first (owner, 2026-11-12, [[BPR-2139]], [[BPR-2142]])

The owner, 2026-11-12: "The MCP thing seems like it's an agent config we can
add to settings and default MCPs to off". The corporate wrapper tests showed
an empty `--mcp-config` with `--strict-mcp-config` is honoured and removes
every MCP server (about 2.4k tokens a call; kept for safety more than cost).

- **MCP servers** is a setting of each agent with two values: **Off** (the
  default, for a new agent and one carried over) and **Use the agent's own
  configuration**. Off gives Claude `--strict-mcp-config --mcp-config
  {"mcpServers":{}}` and Codex `-c mcp_servers={}`. Own passes nothing for
  MCP. Either way the pull request's checkout's own servers never load
  (the third-round amendment above), and a fresh one-off run (RFC-BPR-0101's
  amendment of 2026-11-12) keeps MCP off whatever the setting says.
  Amended by [RFC-BPR-0143](RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md)
  (amendment A7 of the babysit-pr-v1 pack): unchanged, except the check
  question's first answer on an agent whose **Check tools** names servers or
  tools of its own configuration. That run, still fresh with nothing saved,
  is given exactly those names and nothing else, under either value of MCP
  servers. Every other fresh run keeps MCP off, a conversation's servers
  follow MCP servers alone, and the checkout's own servers never load.
  That amendment is withdrawn (2026-12-10, [[BPR-2606]]): Check tools are
  removed, the check question's first answer keeps MCP off like every
  other fresh run, and Ask more on its answer is a conversation whose
  servers follow MCP servers alone.
- The footer picker's tooltip says when MCP servers are on for the agent.
- The setting is exported with the agent (RFC-BPR-0107).
- **Argument order.** Claude's options that take several values
  (`--add-dir`, `--allowedTools`, `--disallowedTools`, `--tools`,
  `--mcp-config`) come before `-p`, and each is followed by another option,
  so none can take a prompt or anything after it as one of its values (the
  wrapper tests: `--add-dir` or `--allowedTools` placed before the prompt
  swallowed it). Amended 2026-11-19 below: where these options stand no
  longer matters, only that each is followed by another option.

### Amendment: `-p` first, each option with several values closed wherever it stands (owner, 2026-11-19, [[BPR-2306]])

The owner, 2026-11-19: "Amend AC11". The owner's second harness audit of a
sandboxing Claude launcher (Claude Code 2.1.322, recorded on [[BPR-2304]])
found that argument order makes no difference to Claude, and suggested the
shape `<fixed arguments> -p --append-system-prompt … --setting-sources user
--mcp-config <empty> --strict-mcp-config --output-format stream-json
--verbose <prompt>`. The earlier audit ([[BPR-2178]]) had found a launcher
that needed `-p` first.

- **Before:** each option that takes several values comes before `-p` and is
  followed by another option.
- **After:** each option that takes several values is followed by another
  option, wherever it stands. One left open, directly followed by the prompt
  or ending the arguments, is still refused before the launch starts.
- Every Claude launch now gives `-p` first, right after an added agent's
  fixed arguments, then the rest in the order it had. The prompt still rides
  stdin.
- Unchanged: the list of options that take several values
  (`core::claude_variadic_options`), and every other rule [[BPR-2304]]
  checks.

### Amendment: a local draft's worktree may be edited (2026-12-08, [[BPR-2068]])

[RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)
adds a third allowance, defined there with its question, under amendment A2
of the [local-draft authoring pack](assets/local-draft-authoring-v1/AMENDMENTS.md).

- **Before:** Build and run tests "is never available for a checkout the
  reviewer chose: BPR does not let an agent write into the reviewer's own
  working tree".
- **After:** unchanged for every pull request review. The one exception is a
  change run on a local PR draft under **Edits this worktree**, asked once per
  local draft and agent: Claude gets `Write` and `Edit` rules under the
  worktree's root, Codex a profile that writes only there, and the worktree
  is named as the checkout so its own agent settings never load. When Build
  and run tests is on for the agent, the change run may also build and test
  in that worktree.
- **Before:** the grant states "Reads only", "Writes only in its scratch
  folder", "Builds and tests in its disposable checkout".
- **After:** a local draft's whole-change conversation also shows "Edits this
  worktree", as a toggle beside Ask for a change…, checked only while the
  draft and agent hold it; unchecking withdraws it.
- **Before:** "Nothing here writes to GitHub or to a tracked file of the
  reviewer's repository."
- **After:** unchanged for the two allowances above. The third writes tracked
  files of a local draft's own worktree, and only there; BPR records the
  worktree before the run and offers Keep or Revert for each file after it.
- Unchanged: the scratch folder and its bounds, builds only in the disposable
  checkout for a pull request, the once-per-pull-request build question, no
  network grant, no use of the word sandbox, tour runs read-only and the
  one-shot hooks tool-free. Every acceptance criterion here is unchanged.

### Boundaries

- Tour runs stay read-only. The one-shot hooks stay tool-free.
- Nothing here writes to GitHub or to a tracked file of the reviewer's
  repository.
- This amends RFC-BPR-0011 in one respect: BPR may pass the two narrow
  allowances above when they are on for that agent and pull request. Every
  other boundary is preserved.

### Settled choices

**Builds belong in 0.5.0.** Asked on 2026-11-10 whether opt-in builds and
tests should be part of this release, as proposed above (off until turned on
for an agent, in the disposable checkout only, with the question once per
pull request), the owner answered "Include builds". The alternative was to
ship the scratch folder alone.

**The scratch folder starts on.** This draft had proposed off until turned
on, because a script runs with the reviewer's rights; the owner chose on,
with the starting state as an agent setting and the per-pull-request memory
above.

## Implementation record (2026-11-11, [[BPR-2007]], [[BPR-2008]])

Observations, not amendments. The facts were established against the
installed agents and their own help and protocol schema
([ledger](../verification/RFC-BPR-0104.md)).

- **Claude Code 2.1.319.** A turn with the scratch folder on gets
  `--add-dir FOLDER` and `--allowedTools` with `Write(/FOLDER/**)`,
  `Edit(/FOLDER/**)`, `Bash(FOLDER/*)` and `Bash(RUNNER FOLDER/*)` for
  `python3`, `python`, `node`, `ruby`, `perl` and `chmod +x`; a shell script
  runs directly once it is executable. The `:*` prefix form does not match a file inside the folder,
  and no form matches a quoted path, so a folder is granted only on a path
  with no space. These are permission rules Claude follows; a script it runs
  has the reviewer's rights. (Superseded on 2026-11-11 after the critical
  review: no direct-run or `chmod` rule, and `Bash(*/..*)` denied; see "what
  the grant composes with" above.)
- **Codex 0.167.0.** A turn gets `-c permissions.betterpullreview_grant.filesystem=
  {":root"="read","FOLDER"="write"}`, `-c default_permissions="betterpullreview_grant"`
  and `-c approval_policy="never"`, on the App Server and on `exec`. The
  profile replaces the configured sandbox mode for the run, and Codex's
  sandbox (Seatbelt on macOS) holds every command to it, with network off.
  (Incomplete until the third round: the launch must also name the checkout
  an untrusted project, or Codex may trust it and load its settings outside
  the sandbox; see "the pull request's own agent settings never load".)
- **Builds.** Claude gets `Bash(NAME:*)` for a fixed list of build and test
  programs; Codex's profile adds the disposable checkout and `:tmpdir` as
  writable.
- **Where the folder is.** Beside the profile's data
  (`<data>-agent-scratch-v1`), or, when that path has a space as macOS's
  "Application Support" does, under the user's cache folder
  (`betterpullreview-agent-scratch-v1/<profile hash>`). One folder per native
  conversation, kept with it as its retained workspace is (RFC-BPR-0096 adds
  no automatic deletion); a turn without a native conversation gets its own
  folder, removed when the turn ends. New session starts a new conversation
  and so a new folder.
- **The 256 MiB bound** is measured when a turn starts: a turn that starts
  with the folder at or past it is told so and gets no write allowance there.
  A write that crosses the bound during a turn is not refused (AC03 partly
  met; see the ledger). (Superseded on 2026-11-11: the limit is a setting and
  a turn that reaches it is stopped; see the amendment above.)
- **Windows** paths are not granted (a grant path must be absolute POSIX); a
  Windows turn reads only.

## Acceptance criteria

- **AC01:** With the scratch folder on, an installed Claude and an installed
  Codex each write a script into the folder, run it against the workspace
  and report its output in one turn; with it off, the launch carries no such
  allowance.
- **AC02:** With the scratch folder on, an attempt by the agent to create or
  change a file in the workspace or elsewhere outside the folder is not
  allowed by anything BPR passed, and `git status` in the workspace is clean
  after the turn.
- **AC03:** The folder is outside the repository and the workspace, is
  removed with its session, and refuses a write past 256 MiB with a reason
  the agent receives. Amended 2026-11-11: past its set limit (256 MiB to
  begin with), a turn starting gets no write allowance and is told why, and a
  turn reaching it is stopped with the reason shown; an unused folder is
  removed after the kept days, and Settings clears folders.
- **AC04:** Build and run tests is unavailable, with its reason, for a
  checkout the reviewer chose. In a disposable checkout it asks once per
  pull request, and declining leaves the launch without the build allowance.
- **AC05:** The footer picker's grant item (amended 2026-11-11, [[BPR-2051]]; its two toggles, amended the same day after owner look `e97c6a3d`) matches the launch for each of the
  three states, and no text calls the grant a sandbox for a runtime that
  does not enforce one.
- **AC06:** Tour runs and one-shot hooks launch exactly as before.
- **AC07:** An independent critical review has read the launch allowances
  for both agents and recorded what each runtime enforces and what it only
  permits.
- **AC08:** A newly added agent and an agent carried over from 0.4.2 both
  launch with the scratch allowance; after the agent's starting state is set
  to Off, a pull request the reviewer has not changed launches without it.
- **AC09:** Turning the scratch folder off from the footer picker's grant item in one pull
  request holds for that pull request and agent through New session and a
  restart, takes effect at the next turn, leaves another pull request on,
  and leaves the agent's starting state unchanged.
- **AC10:** (amended 2026-11-12) A new agent and one carried over launch
  with MCP servers off on Claude and Codex; set to the agent's own
  configuration the launch carries no MCP argument; a fresh one-off run
  carries MCP off either way; the footer picker's tooltip names MCP when on.
- **AC11:** (amended 2026-11-12; amended 2026-11-19, owner, [[BPR-2306]])
  In every Claude launch, each option that takes several values is followed
  by another option.
