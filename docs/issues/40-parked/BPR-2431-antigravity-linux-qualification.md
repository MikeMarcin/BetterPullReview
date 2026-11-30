---
schema: "implement-rfc.card.v1"
id: "BPR-2431"
title: "Qualify the installed Antigravity CLI on Linux"
status: "Parked"
rfcs: ["RFC-BPR-0131"]
depends_on: ["BPR-2429"]
priority: "P2"
platforms: ["linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2431--BPR-2432--a1dfef646543.json","milestone_plan":{"id":"antigravity-cli-v1","path":"docs/rfcs/plans/antigravity-cli-v1/milestone-plan.json"},"milestone":"antigravity-qualification-and-docs","origin":"split from BPR-2429 on 2026-11-29, when its macOS part closed; Linux was a named later section there","criteria":["AC01","AC02","AC03","AC04","AC05","AC06"]}
parked_on: "human-review"
---

# BPR-2431: Qualify the installed Antigravity CLI on Linux

Part of [RFC-BPR-0131](../../rfcs/RFC-BPR-0131-antigravity-cli-agent.md); milestone `antigravity-qualification-and-docs` of the [plan](../../rfcs/plans/antigravity-cli-v1/MILESTONES.md). Split from [BPR-2429](../60-done/BPR-2429-antigravity-installed-qualification.md), whose macOS course is recorded.

## Scope

The Linux share of BPR-2429, on the course macOS passed: build the lane on Linux (`~/.local/bin/agy`). Then run `scripts/antigravity_qualification.py run --scope review_context --real-home --settings-folder <absolute profile-shaped folder> --launch-arg=--include-default-customizations=false --launch-arg=--sandbox` under the account's own `HOME`. Record each scope that passes.

Linux-specific question first: where Antigravity keeps the sign-in. With a desktop keyring it may be shared between folders, as the macOS Keychain entry is. Without one it is a token file, possibly per folder. `core::antigravity_sign_in_command` names the folder off macOS (`agy acp --login --gemini-dir=FOLDER`). Confirm that, or change it, from what is observed. Sign-in is the owner's step if the folder needs its own. The checkout scope stays unqualified unless a course shows the workspace's `.agents/mcp_config.json` server does not start.

## Acceptance

- **Linux installed-runtime side of AC01 to AC06**, with the exact version and the scope that passed, recorded through `record`, or the observed reason it did not qualify.

## Linux environment and build (2026-11-29)

- **Environment.** The existing Intel Mac Ubuntu guest
  ([intel-ubuntu-qualification-host.md](../../development/intel-ubuntu-qualification-host.md)):
  `ssh intel-mbp`, Lima 2.3.0 VZ guest `ubuntu26`, Ubuntu 26.04 x86_64, GCC
  15.2.0, 6 vCPUs. It was already running. No VM or cloud resource was
  created. The lane was moved over as a Git bundle into a worktree of its own
  (`/home/bpr/src/bpr-2431`, branch `bpr-2431`). The guest's own checkout was
  left alone. The build tree is `/home/bpr/src/BetterPullReview/build/bpr-2431-dev`
  (`cmake --preset dev`, Debug, Qt 6.12.1 from the guest's CPM cache, plain
  Ninja at `-j 4`). It sits under the AppArmor profile's `build/*` pattern, so
  the network-isolation launcher works there.
- **Linux compile: two GCC-only failures, fixed.** `std::max(std::int64_t,
  qint64)` in `diff_workbench_marks_and_navigation.cpp` (BPR-2317's line;
  `long` against `long long` on Linux), and `-Wdangling-pointer` in
  `tests/core/antigravity_agent_tests.cpp` (a conditional between two vector
  temporaries). Commits `621fdd6e4` and `2870d0006`.
- **Whole tree: every first-party object compiled; not every link ran.**
  With `-k 0`, all first-party translation units compiled with no error (the
  only objects left unbuilt are abseil pieces nothing links). Then the
  guest's disk filled (41 GiB free before, a Debug tree with test binaries
  needs about 64 GiB) and 87 links failed with "No space left on device",
  none with a code error. The 151 test executables the focused rows do not
  use were removed from this tree to give the space back (18 GiB free after;
  the tree is 21 GiB). Nobody else's tree was touched. A full Linux link
  needs more guest disk or a Release tree.
- **Focused tests on Linux: 27 of 27 passed** (the macOS set:
  `antigravity|profile_data_reset|agent_setup_host|agent_invocation_host|agent_setup_view|architecture_boundar|agent_launch|fixture_agent_guard|sqlite_agent_setup_storage|agent_session_menu|agent_session_manage`).
  These include `antigravity_qualification_course`, whose Stop and quit
  teardown gates read the process tree from `/proc` on Linux, and
  `qt_agent_antigravity_fixture`.

## Installed agy and sign-in on Linux (2026-11-29)

- **Installed** with Google's documented installer
  (`curl -fsSL https://antigravity.google/cli/install.sh | bash`; script
  sha256 `62966c07…5042`, the same bytes as fetched from the Mac):
  `~/.local/bin/agy` **1.5.20**, `linux_amd64`, its download checked against
  the manifest's SHA-512. `--version` prints a bare `1.5.20`. The installer's
  `agy install` added `~/.local/bin` to `PATH` in `.bashrc`, `.profile` and
  `.zshrc`.
- **Keyring.** `agy` uses go-keyring's Secret Service provider with a file
  fallback. The guest's session bus has `org.freedesktop.secrets`
  (gnome-keyring 50, started on demand by D-Bus), but no unlocked default
  collection, and there is no `~/.local/share/keyrings`. Signed out, in BPR's
  absolute folder under the real `HOME`, `session/new` answers
  "Authentication required", and the folder's `acp-server` log says `Failed
  to load stored token from keyring, falling back to file: failed to unlock
  correct collection '/org/freedesktop/secrets/aliases/default'`. So here the
  sign-in belongs to the folder: BPR's folder needs its own. The file name on
  macOS was `<folder>/antigravity-cli/antigravity-oauth-token`; on Linux this
  is to be confirmed after sign-in. Plugin secrets go to
  `~/.config/antigravity/plugin-secrets.json` whatever the folder.
- **Product: kept.** `core::antigravity_sign_in_command` already names the
  folder off macOS. `agy acp --login --gemini-dir=FOLDER` prints a Google
  link (redirect `https://antigravity.google/oauth-callback`) and then asks
  for the code or the landing page's URL. It needs no browser on the machine.
  Sharing through an unlocked desktop keyring has not been observed on Linux.
  `docs/development/settings.md` and the RFC now say this.
- **Course root (prepared):** `/home/bpr/bpr-antigravity-qualification-linux-v1`
  (owner-only; checkout, course home and root canaries, including
  `.claude/.cursor/.gemini` skills). BPR's folder:
  `/home/bpr/bpr-antigravity-qualification-linux-v1/BetterPullReview Data/antigravity-v1`,
  holding BPR's strict `settings.json` after one signed-out Check-equivalent
  probe (`check-signed-out.json`, no session). `sign-in.sh` in the root runs
  the exact command Check names. A probe root
  `/home/bpr/bpr-antigravity-keyring-probe-v1` is kept.
- **Real model turns: 0.** No Google sign-in was attempted; the login flow
  was started twice with no code given, to read its prompt.

## Parked on the owner: sign in BPR's Linux folder (2026-11-29)

Only the Google sign-in is left for the owner. Everything before it is done.
In Terminal on the Mac, run:

```sh
ssh -t intel-mbp 'env LIMA_HOME=/Users/jaeger/.bpr-q/lima-20261115 /Users/jaeger/.local/share/bpr-qualification/v0.5.0-20261115/tools/lima-2.3.0/bin/limactl shell --workdir=/home/bpr/bpr-antigravity-qualification-linux-v1/review-context ubuntu26 bash /home/bpr/bpr-antigravity-qualification-linux-v1/sign-in.sh'
```

`sign-in.sh` runs the command Check names for this folder:
`/home/bpr/.local/bin/agy acp --login '--gemini-dir=/home/bpr/bpr-antigravity-qualification-linux-v1/BetterPullReview Data/antigravity-v1'`.
It prints "Open this link in a browser to log in with Google:" and a link.
Open the link in a browser on the Mac and choose the account. Then paste
the code, or the whole address of the page you land on, at "Then paste the
authorization code, or the full URL of the page you land on, and press
Enter:". It may wait about 5 s while it tries the keyring, then it exits.

Next, after the coordinator relays the sign-in: confirm that the token is
in the folder and that no `~/.gemini` appeared. Then run the course on the
prepared root, as on macOS (real `HOME`, BPR's folder, strict settings,
`--include-default-customizations=false --sandbox`, the split course and
every canary), and `record` it if every gate passes.
