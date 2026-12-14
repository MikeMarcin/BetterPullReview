# Settings

Open Settings with `Command+,` on macOS (`Ctrl+,` on Windows and Linux), and
find any setting with `Command+F` (`Ctrl+F`). Each profile has its own
settings, and changes apply at once.

## Profiles

**Profiles** comes right after General. It lists every profile, with the one
this Settings window belongs to selected and named in bold, and each one's
state at the right (Open in 2 windows, Closed). **Profiles › Manage
Profiles…** opens this page.

- **Open** opens the selected profile; for a profile that is already open the
  button says **New window**. Return or a double-click opens or focuses it.
- **Rename** and **New profile** edit the name in the row; **Save** keeps it
  and **Cancel** or Escape leaves the name as it was.
- When a profile change fails, one notice says why with **Try again**.
- Each row has a grip at its left. Drag a row by it, or select a row and
  press Alt+Up or Alt+Down, to change the order profiles are listed in here
  and in the Profiles menus ([[BPR-2318]]). The order is saved with the
  profiles; a profile created later goes last.

With no window open (macOS keeps BetterPullReview running), **Manage
Profiles…** and a failure that no window can show open a Settings window
with Profiles alone: the same list and actions, without the sharing below,
because no profile is open to import into.

**Share profile settings** holds **Import Profile Settings…** and **Export
Profile Settings…**: a `.bprsettings` file with this profile's agents,
prompts, workflows and theme, to move to another computer or share. The file
has eight sections, each ticked or unticked as a whole or item by item:

- **Agents**, **Prompts** and **Workflows**: what each is set to. A
  program's location on this computer is never written; an imported custom
  agent asks for its program.
- **Identity** (unticked to begin with): the profile's name and the accounts
  it uses, each by host and login.
- **Repositories** (ticked): saved and followed repositories, by host and
  owner/name. No local folder or clone location is written.
- **Theme** (ticked): the colours of the theme on screen and the built-in
  theme they were made on ([[BPR-2283]]). Importing it replaces that
  theme's colours on the theme on screen here. **Settings › Appearance**'s
  Export… writes a file holding only this section, and its Import… is this
  import.
- **Review** (ticked): Settings › Review's preferences ([[BPR-2301]]).
- **Launch profiles** (unticked to begin with): how an agent's command line
  is written, on its own, for a teammate to apply to an agent of theirs of
  the same kind ([[BPR-2486]]). An exported agent already carries its own
  launch profile. The import preview lists each change in words, the
  reviewer's own arguments in full, and asks for a tick before
  BetterPullReview's writing settings are left unsent. A profile this
  version cannot read, or one that breaks a launch check for any kind of
  run, is listed under Cannot be imported with the reason.

Every export is a version 6 `.bprsettings` file. Versions 3 to 6 are read. An
older Profile Settings `.json` export or a `.bprtheme` theme is not Profile
Settings ([[BPR-2283]], owner, 2026-11-19: "don't keep legacy support").

The file never holds a sign-in: no token, keychain item, `gh` sign-in, cookie
or other secret. **Import Profile Settings…** imports into the profile whose
Settings you opened it from, and its preview names that profile. Each item
says whether it is new, updated or the same as yours, and you choose what to
save. Importing Identity renames the profile and remembers its enterprise
servers; it signs in to nothing, so each account says **Sign in to use** until
you sign in on Accounts & hosts. A saved repository whose host has no account
signed in here also says **Sign in to use**; a followed one needs no account.
Nothing runs, and an imported agent keeps strict run checks on and Build and
run tests off unless you tick them.

Dropping a `.bprsettings` file (a prompt pack or a theme is one too) onto a window
opens the same import preview over that window, read the same way; nothing
is imported until you confirm it. The window shows a quiet highlight while
one file hovers; two or more files are refused ("Drop one file at a time."),
and a file that is not Profile Settings says why in the status bar. What a
file is comes from its content, not its name ([[BPR-2282]]).

### Checking prompts before import

Run `bpr prompts check team.bprsettings` to validate each prompt against
the built-in catalog. Each line names the prompt and reports **Valid** or
**Refused**. Refusals include the same reason as the import preview.

To compare with an existing profile, run
`bpr prompts check team.bprsettings --profile "Work"`. The profile name
or numeric ID must match exactly. The command reports **Add**, **Change**
or **Unchanged** for each accepted prompt. It reads a temporary private
copy of the relevant settings and leaves the profile and export unchanged.
If the profile changes during the check, run the command again.

Exit code 0 means all prompts passed. Code 1 means that at least one
prompt was refused. Code 2 means the command could not complete the check.
Import the file from Settings when you are ready to choose what to apply.

## Signing in

- **Device sign-in** (GitHub.com) is remembered across restarts.
- **Manual token entry** works with any server, including GitHub Enterprise
  Server, but lasts only until you quit.
- **GitHub CLI access** (macOS, Windows and Linux) borrows your existing `gh`
  sign-in and saves no token of its own.

Adding an enterprise server only remembers its hostname; you still sign in.
You can read a public GitHub.com pull request without signing in, read-only.

## Repositories and the queue

Home finds your authored and requested pull requests only in **saved
repositories**. **Observer rules** (in **Home & queue**) add other pull
requests to your queue by repository, author or path. Both are local: nothing
changes on GitHub.

**Repositories > Clone folders** lists the folders your clones live in, such
as `~/Documents/GitHub`. The list works as Visual Studio's folder lists do:
**New folder** adds a row to type a path into, with **…** at its end to
browse; **Remove**, **Move down** and **Move up** act on the selected row,
and the order is the order clones are looked for in. Double-click a row to
edit it. When the Agent tab sets up an agent, it looks in each
folder, two levels down, for a clone of the pull request's repository. It reads
only each clone's `.git/config` and `.git/HEAD`, follows no link, runs nothing
and writes nothing. **Linked clones** lists the clone, or the private copy,
each repository's agent works with; **Forget** one to choose again.

## Appearance

**Appearance > Syntax > C++ namespaces** lists the names that read as
namespaces before `::` in C++, even where a file does not declare them. It
starts as `std`, which brings the namespaces the standard puts in it
(`std::chrono`, `std::ranges` and the rest). Add your own, such as `Qt` or
`boost`, separated by commas or spaces, and write a nested one as
`boost::asio`. A class or enum a file declares with the same name still reads
as a class there. Open files recolour when you press Return or leave the field.

**Appearance > People > Avatars** chooses what a person's avatar shows in a
pull request's window. **GitHub pictures**, the default, shows each person's
own picture from the pull request's server (GitHub.com or your GitHub
Enterprise Server), and their coloured initials while it loads or when it
cannot be fetched. **Coloured initials** shows only the initials and fetches
no picture. Pictures are kept with the profile's other images, in memory and
on disk.

## Notifications

A notification carries only the repository, pull-request number, attention
category and unread count, never titles, code or comment text.

> [!NOTE]
> At most one notification is shown each time the app runs.

## Agents

Agent choices and private context are picked per review, for the next request
only. Private context is sent only when you select it.

The first time you open the Agent tab, it sets up an agent in place of the
conversation: the agent, the repository's clone and one check, then the
question field. Agent and Repository have their own **Find agents again** and
**Find matching clones** actions; these read metadata and do not retry a check.
Check it works shows progress until both the agent and workspace finish, and
**Stop** cancels outstanding workspace work too. A failed agent has **Show
details**; a failed workspace has **Show the log**, each a local plain-text
disclosure. A custom agent's passed check says **Program check passed**
rather than signed in. **Use BetterPullReview's files for now** (or **This
pull request only, for now**, when the review holds only the pull request's
files) retries immediately without a clone; it may still need the same head
download. **Reset agents…** (here, and in the Agent tab's History menu)
opens Storage & privacy › Clear local data with **Agent setup** checked
(owner, 2026-11-24); confirming there removes every agent and its settings,
the clone folders and linked clones, and an edited review skill (saved to
Downloads first), forgets which agent each pull request was last asked with,
clears the legacy wrapper/model migration fields, and the setup starts again
when the profile reopens; notes, drafts and agent conversations stay (owner
look v006). The retained workspaces' **Remove…** likewise opens it with
**Agent workspaces** checked. See the [workbench specification](../ux/workbench-specification.md).

Under **Agents**:

- **Agents** is the list the agent picker in a pull request's footer offers,
  in its order; an agent you
  have not added is never offered (owner amendment, 2026-10-23). **Add
  agent…** offers Claude Code, Codex and Antigravity CLI when they are found
  on this computer and not yet added, and **Custom agent…**: a name, what the program speaks
  (Claude Code's stream JSON, Codex App Server or JSONL, Antigravity's ACP,
  or plain text), the
  program's full path, fixed arguments one per row (such as `--codex`), and
  a default model and effort. Two agents may run the same program: a work
  wrapper given nothing for Claude models is "Work Claude", and given
  `--codex` is "Work Codex". The arguments are given exactly as written,
  before the request's own, every time; nothing is put into them and no
  shell runs them. A click selects an agent; a double-click, Return or Enter
  opens it to edit. Each row has a grip at its left to drag it to another
  place (Alt+Up and Alt+Down move the selected one) and a trash at its right
  that removes it after asking (Delete asks too). Every agent can be removed;
  Add agent… offers Claude Code, Codex or Antigravity CLI again while it is found
  ([[BPR-2318]]). The row's menu also has Edit…, Move up, Move down and
  Remove. The first time, a profile's earlier Claude process wrapper and
  Codex program settings move into the list (the chosen agent first) and are not
  moved again.

The Claude process wrapper and Claude model rows are gone (owner decision,
2026-10-23): a profile's saved wrapper and model moved into its Claude Code
agent, whose program and model the list's **Edit…** changes. Tour writing
asks the agent chosen in the agent picker in the window's footer, and only
when that agent speaks Claude Code's stream JSON; otherwise it says so and asks
nothing. The footer's picker shows and sets each agent's model
and effort; `/model` and `/effort` in the Agent tab's question field set them
too. BetterPullReview never handles an agent's sign-in.

Add agent… and Edit… have two tabs ([RFC-BPR-0134](../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md)).
**Agent** holds the name, what the program speaks, the program, the model,
the effort, **Scratch folder starts** and **Build and run tests**; a line
under Program says the agent's own arguments, the Standard its command line
starts from and how many changes it has. **Launch Options** holds the rest
of the settings below and the agent's command line ([[BPR-2483]]):

- **Then, in this order**: the parts BetterPullReview writes, dragged into
  another order. Subcommands stay first and the stdin marker last ("always
  here"). **Add arguments between…** puts arguments of your own after a part.
- **How options are written**: for Claude Code, folders as `--add-dir=PATH`
  or `--add-dir PATH`, lists of rules one per argument or joined by commas,
  and print mode as `-p` or `--print`; for Codex JSONL, the work folder as
  `--cd PATH` or `--cd=PATH`.
- **What is sent**: Instructions, Skills and, for a custom Claude agent on
  the launcher Standard only, whether BetterPullReview's writing settings are
  sent on a writing or drafting run.
- **The agent's own tools** (MCP servers, Web search) and, for a custom
  agent, **The launcher itself** (Check, Strict run checks, Rely on the
  launcher's sandbox), under a rule saying they are never in a shared launch
  file.
- The command line itself, one argument per line, **Shown for** each kind of
  run the agent makes (a review, an Agent tab question, a writing run, a
  draft), with the folders and instructions the host makes at launch shown
  as `‹scratch folder›` and the like. A line that differs from the Standard
  is marked. Every kind of run under every Web search value is checked as
  the run checks it; a command line one of them refuses names the rule beside
  the argument and cannot be saved. **Reset to Standard** drops every change.
  An Antigravity agent shows whether its launch is the qualified one.
- **Test this agent** ([[BPR-2484]]) runs the agent once, as a review runs
  it, in an empty folder with a scratch folder, a small skill, instructions
  asking for a marker word and a one-line question carrying another word, on
  the agent's own model. It sends nothing from a pull request, uses at most
  one short request, and runs only when pressed. It reports **Starts**,
  **Signed in**, **Folder**, **Skills**, **Instructions** and **Question**
  separately and names the setting that fixes the first that failed.
  **Find a command line that works** ([[BPR-2485]]) then tries the changes
  that could fix it, one launch each and at most four, and stops at the first
  that passes; **Use this** keeps it. The
  result is kept with the agent (the command line tested, the version the
  agent reported and when); when a later run fails and the agent reports
  another version, the failure says its version changed since it was last
  tested. An Antigravity agent ([[BPR-2495]]) is tested as an Agent tab
  question in BetterPullReview's own settings folder, and its table has a
  seventh column, **Restrictions**: the check at each start, listed fact by
  fact under the table. **Folder** and **Skills** are dashes for it: its
  protocol is told the folder and reports none, and skills are copied into
  the request.

When a run on the Agent tab fails because of how the agent's command line is
written ([[BPR-2485]]), its failure card names the setting as **Fix**.
**Try this fix** asks again with that one change, for that run only; when it
answers, **Keep this fix** saves the change and the conversation goes on. A
failure no setting can fix offers no Fix and says so. **Copy launch report**
copies what was launched with the folders and instructions as placeholders,
and your own arguments only if you include them.

The settings, for each agent:

- **Arguments**: one per row, five rows shown and the rest scrolled. **Add
  argument** adds a row to type into; a double-click edits one; a row's grip
  or Alt+Up and Alt+Down reorder; its trash or Delete removes it. A row left
  empty is dropped ([[BPR-2318]]).

- **Check** (a custom agent only): optional fixed arguments setup runs the
  program with, which must exit 0. Empty, setup checks only that the program
  can be launched. Claude Code, Codex and Antigravity CLI keep their own
  checks (Antigravity CLI's is below).
- **Scratch folder starts** (on by default): whether a pull request starts
  with the agent's scratch folder, a folder of its own outside your repository
  where it may write and run scripts. A pull request remembers a change made
  in the agent picker. Only agents that speak Claude Code's or Codex's
  protocols get one, and no scratch folder is made on Windows.
- **Build and run tests** (off by default): lets the agent build and run tests
  in a disposable checkout of the pull request, never in your own checkout.
  Each pull request asks before the first build, because building runs its
  code with your account's rights.
- **MCP servers** (off by default): off, the agent starts with no MCP servers;
  **Use the agent's own configuration** loads the servers its own
  configuration names in conversations. A pull request's own servers never
  load, and one-off runs such as Enhance keep them off.
- **Web search** ([RFC-BPR-0132](../rfcs/RFC-BPR-0132-agent-web-search-setting.md)):
  controls whether the agent may search the web in conversations (the Agent tab
  and side chats). A newly added agent starts with **Off**; a Claude Code or
  Codex entry carried over from an older version starts with **Use the agent's
  own configuration** so existing behaviour stays unchanged, and a carried-over
  Antigravity CLI entry starts with **Off**.
  - **Off:** no web search and no page fetch. Claude Code receives
    `--disallowedTools WebSearch,WebFetch`; Codex disables `tools.web_search`,
    `web_search`, and `features.apps`; Antigravity CLI launches with
    `--agent=bpr-review`.
  - **Search only:** web search is allowed while fetching arbitrary pages stays
    off. Offered for Claude Code (`WebSearch` allowed, `WebFetch` disallowed)
    and Antigravity CLI (`--agent=bpr-review-search`, which runs only where a
    qualification record covers it). Not offered for Codex because Codex's
    `web_search` tool bundles page fetching with search.
  - **Use the agent's own configuration:** BetterPullReview passes no web-tool
    override, so the agent's own settings decide. Offered for Claude Code and
    Codex, never Antigravity CLI.
  - Read-only runs (tour drafting), Enhance, and fresh one-off runs keep web
    search off under every setting, and a pull request's checkout can never
    turn it on. The Agent tab's scope line and the footer picker tooltip name
    the active value before the first send, each search appears in turn
    activity with its query, and Profile Settings exports and imports the
    setting (an older importer skips only the unknown field).
- **Instructions**: whether a built-in prompt's instructions go in the system
  prompt (the default) or **In the message**, for a wrapper that ignores the
  system prompt.
- **Skills**: how a skill a prompt names (`/name`) reaches the agent. **Load
  natively** (the default): Claude Code loads it itself in runs that have
  tools, with its supporting files; runs without tools, such as Enhance, get
  a copy of its `SKILL.md` and the files it names. **Copy into the request
  (deprecated)** copies for every run; choose it only if the agent's launcher
  doesn't pass a skills folder on, which a run reports as "didn't load the
  skills this request names". Codex and plain-text agents always copy, and
  the line under the choice says so. Only skills a prompt names reach a run.
- **Strict run checks** (on; only a custom agent may turn it off): stops a
  tour run when the agent loads or uses a tool it was not given. Off, the app
  reports what the agent did instead of stopping it.

### Antigravity CLI

Antigravity CLI ([RFC-BPR-0131](../rfcs/RFC-BPR-0131-antigravity-cli-agent.md))
reviews with the Gemini models your Antigravity account offers. What this
release ships:

- **Finding it.** A saved program path, then `PATH`, then `~/.local/bin/agy`
  (`%LOCALAPPDATA%\agy\bin\agy.exe` on Windows). **Install Antigravity
  CLI** opens Google's installation instructions.
- **A custom agent that speaks Antigravity's ACP** ([[BPR-2488]]): **Custom
  agent…** offers **Antigravity (ACP)** under Speaks, for a launcher that
  starts `agy`. It starts on **Standard (Antigravity ACP)**, has the same
  Launch Options, and is shown as **not qualified as written**: a launcher is
  not the program a course ran. It is held to everything Antigravity CLI
  added as itself is held to: the same qualified versions, a command line
  that says what the qualification says, and the check at each start.
- **Qualified, or not qualified as written.** Launch Options, the Agent tab's
  scope line before your first message and the launch report say whether a
  launch is **the qualified launch** for its version (Antigravity CLI added
  as itself, on Standard) or **not qualified as written** (its parts moved,
  your own arguments between them, or a custom agent's launcher). The second
  is not a warning to click through: such a launch says the same things and
  is checked each time it starts.
- **The check at each start** ([RFC-BPR-0134](../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) AC18).
  After Antigravity opens its session and before anything of the review is
  sent, BetterPullReview reads the start log Antigravity wrote in
  BetterPullReview's own folder since the launch began, and the mode the
  session reports. A start is stopped, with the fact named and nothing sent,
  when Antigravity **did not use BetterPullReview's settings folder** (no
  start log there, or one saying it fell back to the default folder), **did
  not load BetterPullReview's settings**, **did not load BetterPullReview's
  review agent** (or runs the default agent instead), or **started in a mode
  that approves on its own** (`auto`). It costs no request. Only yes-or-no
  facts leave the reader: a start log line can name the signed-in account,
  and none is stored, shown or logged.
  When the command line's shape could be the cause ([[BPR-2495]]), the
  failure offers the change as **Fix** with **Try this fix** and **Keep this
  fix**, and **Find a command line that works** tries it: the settings
  folder first, right after `acp`, when the folder was not used; the review
  agent last when it did not load. A command line that already has them (on
  Standard it does) is offered nothing, and the card says its launcher does
  not pass the folder or the agent on. Settings that did not load and `auto`
  mode are never an edit: the folder was used and its contents were not.
- **Signing in** happens in a terminal. On a Mac, run `agy acp --login`.
  Antigravity CLI shares the sign-in in your Keychain between folders.
  On Linux, Antigravity tries the desktop keyring first. Without an unlocked
  keyring, each folder needs its own sign-in. If Add agent, Check or a review
  asks you to **Sign in for BetterPullReview**, copy the command shown and
  run it in a terminal. It includes the program and the folder for this
  profile, for example `agy acp --login '--gemini-dir=FOLDER'`. Complete
  Antigravity's sign-in there once, then check the agent again. From a failed
  review, **Check again** opens Settings and checks that agent. You can send
  your question again after the check passes. BetterPullReview never retries
  the question automatically. Keep sign-in links and codes in the terminal.
  BetterPullReview passes no API key or credential file and never reads the
  sign-in. The agent gets only the usual environment names (`HOME`, `PATH`,
  the language and temporary-folder names).
- **BetterPullReview's own Antigravity folder.** Antigravity applies its own
  settings before it asks BetterPullReview, so a review runs with a settings
  folder of BetterPullReview's own: `antigravity-v1` in the profile folder,
  named to `agy acp` as `--gemini-dir`. Before every start BetterPullReview
  writes its `antigravity-cli/settings.json` (every tool asks first,
  nothing outside the review's folder, Default mode, and no default
  customizations) and its review agents (`config/agents/bpr-review/agent.md`,
  loaded with `--agent=bpr-review` for **Web search: Off**, removing built-in
  web search, URL fetch, shell and file-write tools; and
  `config/agents/bpr-review-search/agent.md`, loaded with
  `--agent=bpr-review-search` for **Web search: Search only**, adding only
  `search_web`, both with customization inheritance off).
  Your own `~/.gemini` settings, rules, MCP servers and trust
  decisions are not read for a review and are never changed. `--gemini-dir`
  appears in `agy acp --help` but not in Antigravity's published
  documentation.
- **Qualified versions only.** BetterPullReview starts `agy acp` for a
  review, or for Check, only for an Antigravity CLI version that a recorded
  qualification on this kind of computer covers, and only in the scope that
  qualification passed: a read-only checkout of the pull request, or
  **Review context only** (an empty folder; the agent answers from the
  description, the changed files' diffs, the review threads and the lines you
  select, and cannot open files or run anything). The Agent tab names the
  scope before your first message. **In this release, Antigravity CLI 1.5.20
  on macOS (Apple silicon) and Linux (x86_64) is qualified for Review
  context only.** No version is qualified for a checkout, and none on
  Windows, Intel Mac or Linux arm64 yet. Where nothing is qualified,
  Antigravity CLI is still found, offered and listed. **Check** runs
  `agy --version` and then says that version hasn't
  been qualified for review on this computer. The Agent tab says it isn't
  qualified, and a question sent to it is refused before anything of the
  review is sent.
- **When Antigravity tries an action a review doesn't allow,** it ends its
  turn there. The Agent tab then says "Stopped: Antigravity tried an action
  this review doesn't allow…" instead of showing an empty answer, and nothing
  it asked for runs.
- **Check**, where a version is qualified, runs `agy --version`, then opens
  one Antigravity session in an empty folder, under BetterPullReview's own
  Antigravity folder, and closes it. It sends no question
  and no code; it tells a ready session from a sign-in Antigravity asks for
  and from a version BetterPullReview can't use.
- **Model and thinking level** come from the options the signed-in account
  reports for a session, and change between turns without restarting the
  agent; a level the new model doesn't offer is not applied silently.
- **MCP servers must be Off, and Web search cannot use own configuration.** An
  Antigravity agent set to **Use the agent's own configuration** for MCP
  servers or Web search is refused until changed (**Off** for MCP; **Off** or
  **Search only** for Web search). **Search only** requires its own
  qualification record naming `--agent=bpr-review-search` (none ships yet);
  until one exists, the Agent tab says it isn't qualified for web search and
  refuses before sending anything. **Scratch folder starts**, **Build and run
  tests**, local PR draft checks and writing assistance do not apply to it.
- **What Antigravity keeps.** The sessions of reviews BetterPullReview
  started, and their logs, are in BetterPullReview's own Antigravity folder.
  **Clear local data** > **Agent sessions** removes that folder with
  BetterPullReview's records and workspaces. Deleting one conversation keeps
  Antigravity's copy there until then. Your own Antigravity sessions,
  history, logs and sign-in stay where Antigravity keeps them.

The rest of the page applies to every agent:

- **Stop a run after N min** is off by default: a run goes on until the agent
  finishes or you press Stop. On, it is one limit for every agent; a run it
  ends says so.
- **Follow-up behaviour** is **Queue** (the default) or **Steer**: what a
  message typed while the agent is answering does. `Command+Return` on macOS
  (`Ctrl+Return` on Windows and Linux) does the other for one message.
- **Scratch folder limit** is 256 MiB by default (16 to 65,536 MiB). A
  question that starts with the folder full may run what is there but not
  write; one that fills it is stopped. **Remove scratch folders unused for**
  30 days is on by default and is checked when BetterPullReview starts; off,
  a folder stays until you clear it. **Clear scratch folders** removes every
  agent's scratch folder now, except those of the open pull request's agents,
  and keeps the agents' conversations.
- Agents are shared with the rest of the profile from **Profiles › Share
  profile settings** ([Profiles](#profiles)).

## Prompts

**Prompts** has two parts. **Surfaces** lists where prompts appear, in order:
the pull request, file and thread **Ask** menus and their suggested chips (up
to 5 show), the tour's stop, part and whole-tour chats, and the Commits tab's
**Selection menu**, which asks about the selected commits (**Explain these
commits** and **Review these commits** ship there; a prompt there may use
`{commits}`, their short IDs), and the **Check** chips, shown while a failed
check is attached to the Agent tab (**Why did this fail?** and **Did this
change cause it?** ship there). Drag a prompt up
from the **Prompt library**, or right-click it and choose **Add to**. The
library holds every prompt and filters by **All**, **Built-in**, **Yours**,
**Not on a surface** or **Flows and Features**. **New prompt** adds one of your own (the
library holds at most 64), and a prompt may carry conditions that decide
where it is offered. **Restore built-ins…** gives every built-in prompt its
shipped text, turns it on and puts the surfaces back as they shipped; your own
prompts are kept. The review prompts (**Review this pull request**, **Review
{file}** and **Review these commits**) send the review's instructions: what to
review, the focus, how feature flags are read (an unchanged flag-off path is
not a finding, nor is a test that leaves a flag unpinned and works either way),
the sections, praise only for uncommonly good work, the labels, the verdict
and the tone. **Prompts for** switches between all repositories and one
repository, whose changes apply only to its pull requests. **Ask > Edit Quick
Asks…** opens this page. Every change saves as it is made.

**Flows and Features** lists the prompts the app sends for particular
actions. Each flow has a fixed Result. Select it to see its ID, edit the
instructions or preview what the agent receives. A saved edit applies the
next time you use that action. Reset restores the built-in text. An action
such as **Was this addressed?** opens the corresponding flow from the
prompt library.

**Why a check failed** briefs a question asked with a failed
check attached (Overview's **Ask why it failed**) or the pull request's **Why
did a check fail?**: the request carries the check's name, producer,
conclusion, the provider's summary as quoted text, its details address and
commit. BetterPullReview downloads no log and passes no credential; an agent
that cannot read the log answers from the summary and says so.

**Update from target** controls what the agent does when you press **Update
with Agent** on Author's **Update from <target>** row, on a pull request you
authored and opened into its worktree ([[BPR-2602]]). Overview's Status
offers a shortcut to it when GitHub reports a merge conflict: it opens Author
and starts the same run. The update is an author change run (RFC-BPR-0115)
in your own worktree, with your clone's remotes and your Git: the default
asks the agent to fetch the target branch, merge it, resolve conflicts,
commit the merge and run focused checks. The agent never pushes; you send
the result with Author's **Push**, which never forces and is refused when
GitHub's branch moved. While the update runs, its row's **Push when the merge
finishes** pushes a clean result for that run only; it is not a setting. Add project guidance to the built-in text
or replace it in **Flows and Features**. Each request carries the pull request, target
branch and expected head independently of the saved text. Where the author's
Git is not qualified (Windows) the row and the shortcut are absent.

**Reconcile after an update** controls what the agent is told when the pull
request moved under an Agent tab conversation with your or the agent's work in
its checkout, and you choose **Ask <agent> to reconcile**. The work is kept on
a `bpr/saved/…` branch and the checkout moves to the new head first; the
request then carries the note about the update (both heads, the saved branch,
the pre-move ref and any conflicting files) followed by this text. The
built-in text asks the agent to bring the work onto the new head without
deleting the saved branch or pushing, and to report what it did. Add your own
instructions or replace it; a reset returns the built-in text.

### Shipped prompts and editable Features

When the app ships a newer version of instructions you edited, the
library marks the prompt **New version**. Open it and choose **Compare**
to read your saved text alongside the current built-in text. Your
instructions still apply, even if you left Comment labels blank to turn
them off. Choose **Use built-in** to replace your edit. You can undo
the reset. Unedited prompts follow updates automatically.


**Typed question** guides the Agent tab when you type a question yourself.
The review prompts have their own guidance. The app supplies the rules for
reading the answer even if you replace the whole prompt. For example,
**Suggest the change** still requires a replacement for the exact lines.

**Tour outline**, **Stop comment**, **Draft tour** and the three tour chats
have separate prompts. A stop with text uses **Enhance a tour stop**.
Comments, replies and notes use **Enhance writing**. **Make it shorter**
has its own text. An edit to one leaves the others unchanged.

The comment workshop chooses **Workshop a comment with labels** when
the label helper is on and **Workshop a comment** when it is off.
**Guidance text** opens the prompt for the current setting. The editable
**Comment labels** Feature sets the convention for comments the reviewer
can post. Leave it blank for plain comments. **Writing style** guides
writing for a person.

### Edits from older builds

On the first start with old writing prompts or a custom review skill,
BetterPullReview saves each edit as a separate file in Downloads. **Saved
prompt edits** lists each prompt and file. If a save fails, the app keeps
your old edits and retries on the next start. A profile with no edits shows
no notice. The same recovery applies to retired edits selected when you
confirm an import from Profile Settings 3–5. Cancelling saves nothing.

The CLI lists **Writing style** and **Comment labels** under
`bpr tour hooks show`. Edit shipped flow prompts in Settings.

#### Local drafts

The local draft prompts are the ones a local PR draft's agent
questions carry (RFC-BPR-0110): **Description writing**, sent when you ask
about the draft's title or description and by **Draft with agent** beside a
pull request's description in Author ([[BPR-2281]]), and **Change discussion**, sent with
every other question in its Tour and Description areas. Both cite code as
`path:first-last` in the candidate and keep moved behaviour described as kept.
A third, **Commit message**, is sent when you ask the agent to fill in a
commit; its answer fills the fields for you to edit and commits nothing.
**Self-review** (`flow.local-draft.self-review`, RFC-BPR-0115) is sent only with
**Review my change** in a local draft's whole-change conversation: the agent
reviews the candidate read-only, verifies each finding against its lines,
says what it could not verify and ends with findings you can keep as Local
comments or Fix. The run's details name the prompt as built-in with its
version or as your own. Editing it changes no other prompt.
**Draft replies** (`flow.local-draft.feedback-reply`, RFC-BPR-0123) is sent only
with **Draft replies** on a local draft's Feedback: the reviewers' words and
what was done for each item reach the agent as quoted data, and it writes one
draft reply per item that has a disposition, naming no commit. The drafts
wait in the pull request's replies for you to edit; nothing is posted.
Editing it changes no other prompt. Each
has **Reset to built-in**, and all of them are in Export Profile Settings… and
Import Profile Settings… ([Profiles](#profiles)), each as its own item.

See the [AI agent boundary](../architecture/ai-agent-boundary.md) for exactly
what an agent receives and may do.

## Storage & privacy

> [!WARNING]
> **Clear local data** clears every checked kind of data at once, after one
> confirmation. Review data, Agent sessions, Agent workspaces, Saved
> repositories and servers and Insights statistics delete data that exists
> only here; a copy of removed store files
> goes to Downloads unless you untick it. Uninstalling the app keeps your data
> and stored sign-ins, so sign out first.

See [Storage, diagnostics and removal](storage-and-diagnostics.md) for what
each checkbox and purge removes.
