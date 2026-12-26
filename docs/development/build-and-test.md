# Build and Test

This guide takes you from a fresh clone to a built application and a passing
test run. It covers prerequisites, the first build, the presets, running tests
and the coding checks every change must pass.

The long-form material (dependency providers, per-library notes, network
isolation, attended and live courses, fuzzing and evaluation harnesses) lives in
the [build and test reference](build-and-test-reference.md). See
[Reference topics](#reference-topics) at the end of this page for a map.

Builds, tests and releases run on your own machine or on the target platform.
GitHub Actions does not configure, build, test, package, release or verify
BetterPullReview.

## Prerequisites

Install these before configuring:

- CMake 4.4.2
- Ninja; 1.13 or newer to join the optional
  [build jobserver](#build-jobserver)
- A C++23 compiler
- Python 3.13 or newer, for configure and the verification scripts. On
  macOS, `/usr/bin/python3` is too old; make sure `python3` resolves to a
  newer interpreter (for example Homebrew's). Debian 12 ships 3.11 and
  Ubuntu 24.04 ships 3.12, both too old; see
  [Python 3.13 on Debian 12 and Ubuntu 24.04](#python-313-on-debian-12-and-ubuntu-2404)
- Git 2.39 or newer, for the installed-Git contract tests
- clang-format and clang-tidy 22.1.8, for the coding checks. The format gate
  accepts clang-format 22 and no other major release (`brew install llvm@22`
  on macOS, `apt install clang-format-22` on Debian and Ubuntu); see
  [Format with clang-format 22](#format-with-clang-format-22)
- Optional, recommended when you keep several checkouts or worktrees: ccache
  4.8 or newer (`brew install ccache` on macOS, `apt install ccache` on Debian
  12 and Ubuntu 24.04 or newer). Configure finds it on `PATH`; see
  [Shared compiler cache](#shared-compiler-cache)

### Python 3.13 on Debian 12 and Ubuntu 24.04

Leave the system `python3` alone; the distribution's own tools depend on it.
Install 3.13 beside it and put it first on `PATH`, so that both `python3` and
configure's `find_package(Python3)` find it:

- **Either release:** install [uv](https://docs.astral.sh/uv/getting-started/installation/),
  then `uv python install 3.13` and
  `uv venv --python 3.13 ~/.venvs/bpr`, and add
  `export PATH="$HOME/.venvs/bpr/bin:$PATH"` to your shell profile.
- **Ubuntu 24.04 only:** the [deadsnakes PPA](https://launchpad.net/~deadsnakes/+archive/ubuntu/ppa)
  packages it: `sudo add-apt-repository ppa:deadsnakes/ppa`, then
  `sudo apt install python3.13 python3.13-venv`. Configure finds
  `python3.13` by name; run the documentation commands as `python3.13 …`,
  or make a virtual environment from it and put its `bin` first on `PATH`
  as above.

Check with `python3 -V` in a new shell. Ubuntu 26.04 already ships a new
enough Python.

**Qt.** You do not need to install Qt yourself. Configure acquires a pinned
Qt 6.12.1 into the shared dependency cache. To use a Qt you already have, pass
`-DBPR_QT_ROOT=<prefix>` (an official 6.12.1 prefix with QtSvg and the
qtimageformats add-on, which also works offline),
or pass `-DBPR_QT_PROVIDER=OFF` to require a caller-installed Qt 6.8 or newer
including CoreTools (`rcc`). On Windows, Qt acquisition needs Git on `PATH`.

**Visual Studio.** BPR uses its declared dependency providers, not vcpkg.
Generated Visual Studio projects set `VcpkgEnabled=false`, including the
separately configured syntax-highlighting dependencies, so user-wide vcpkg
integration cannot add include paths, libraries or DLL-copy steps. Other
`CMAKE_VS_GLOBALS` settings are preserved. Reconfigure an existing build tree
to apply the opt-out; no machine-wide vcpkg change is needed.

**Linux only:**

- OpenSSL 3 development files and shared libcrypto (`libssl-dev` on Ubuntu),
  for feedback body hashing in the GitHub adapter
- Stable `libsecret-1>=0.20.0` and its development metadata
- libxcb's development metadata (`xcb` in `pkg-config`), for the application's
  X11 activation host
- `dbus-daemon`, `dbus-send` and `gnome-keyring-daemon` in `/usr/bin` or
  `/bin` (on Ubuntu, the `dbus-daemon`, `dbus-bin` and `gnome-keyring`
  packages), for the native Secret Service test rows. Each of those rows starts
  its own private bus and test-only keyring and never uses your desktop
  session. Without the tools, see [Troubleshooting](#troubleshooting)

The validated local environment is CMake 4.4.2, AppleClang 16, Ninja,
Python 3.14 and Qt 6.11.1 on macOS arm64.

## Product allocator

Normal desktop and standalone `bpr` builds select the pinned mimalloc 3.5.3
shared runtime for each selected shipped BPR executable, including helpers.
Configure verifies the archive and MIT licence; offline mode requires
`mimalloc-3.5.3.tar.gz` in `CPM_SOURCE_CACHE`, and rejects modified bytes.
A core-only graph acquires no mimalloc. For matched development comparisons,
configure a separate build tree with `-DBPR_USE_MIMALLOC=OFF`; distribution
refuses that baseline. Sanitizer/fuzzer builds retain their instrumentation
allocator and exclude the override. Do not set `DYLD_INSERT_LIBRARIES` or
`LD_PRELOAD` on a shell or an external child to enable the BPR allocator.

On macOS, native Windows and Linux, `ctest --preset dev -R '^mimalloc_' --output-on-failure` exercises
ownership of C/C++, loaded-module and Qt allocations in each selected product
image, cross-module frees and allocation-failure behavior. The probe exists
only with tests enabled and runs before main; ordinary startup/shutdown courses
remain separate. A development pass does not qualify an Intel host or signed
installed package. The [RFC](../rfcs/RFC-BPR-0093-process-wide-mimalloc.md)
accepts universal arm64/x86_64 static proof plus native arm64 observations under
owner amendment r5, without requiring or claiming native Intel execution.
The [signed Mac course](../verification/RFC-BPR-0093.md#signed-diagnostic-native-result-and-ac03-judgment)
now passes on a separate installed tests-enabled Developer-ID/hardened diagnostic
candidate, with no entitlements or production hook. The distinct tests-disabled
production app has accepted delivered Cocoa behavior and verified trust/closure;
no direct pointer observation of those exact production bytes is claimed.
These local RFC courses do not supply release approval.

Windows requires native MSVC x64 with the dynamic CRT; static CRT flags and
selections are refused. The build copies the source-built allocator DLL and
pinned upstream redirect DLL beside each product executable. Distribution
installs both, and its audit requires a full producer map for the allocator
and the independent byte pin for the redirector. Changing only an import
library cannot prove that Qt or loaded-library calls are intercepted.

Linux uses the ELF dependency and symbol lookup order, with one source-built
`libmimalloc.so.3` retained before the product's other libraries. Runtime
installs put the real SONAME file beside the app and helpers; TourCLI puts it
under `lib/`. These paths require no preload or loader variable at launch.
The native probe checks actual ownership; a DT_NEEDED entry alone is insufficient.

The large-review measurement executable explicitly selects the same allocator;
other test tools retain their configured toolchain allocator. The matched
Release reports and unchanged memory budgets are in the
[RFC ledger](../verification/RFC-BPR-0093.md#distribution-result--mandate-r4).
These candidates retain more process footprint after close with mimalloc;
no speedup, memory saving or BPR-0967 fix is accepted. glibc/UCRT heap counters
and the upstream Mac zone's zero live-byte result do not measure the complete
mimalloc heap; use the recorded native process counters and their limitations.

For allocator-retention attribution, the composed benchmark has an opt-in
`--allocation-profile-purge` mode. After public close, destruction and the
normal owner checks, it records Qt idle samples and one explicit
`mi_collect(true)`. Its JSON and stdout mark it diagnostic-only; normal rows
retain their original limits and do not purge. No product default or lifecycle
hook changes. The [retention follow-up](../verification/RFC-BPR-0093.md#retention-follow-up--benchmark-only-collection)
records the source-backed delay/idle behavior, release measurements and limits.
Run it with absolute source/build/result paths (on Linux also set
`QT_STYLE_OVERRIDE=Windows`):

```sh
QT_QPA_PLATFORM=offscreen python3 -I -S /absolute/source/tests/end_to_end/large_review_course.py \
  /absolute/evidence/retention.json -- \
  /absolute/build/tests/end_to_end/better_pull_review_large_review \
  /absolute/path/to/git /absolute/evidence/retention.json \
  /absolute/evidence/retention.png --allocation-profile-purge
```

A baseline or instrumented graph without mimalloc refuses this diagnostic
with exit 77. Its successful exit measures releasable retention; it does not
accept the ordinary peak/close/prune memory budgets.

## First build

Tests use the project’s locked portable tooling. For a fresh clone, register
that owned checkout through MASK using its existing locks, then run the
[actual cheap prerequisite checks](build-and-test-reference.md#complete-suite-timing-and-focused-work)
before an expensive configure or build.

From the repository root:

```sh
cmake --workflow --preset dev
```

The `dev` workflow configures, builds and tests the complete developer graph:
the core, the application host, the Qt adapter, the application and every test.
The build tree is `build/dev`. The first configure downloads pinned
dependencies into the shared per-user `bpr-cpm-cache` directory
(`~/Library/Caches/bpr-cpm-cache` on macOS, `%LOCALAPPDATA%\bpr-cpm-cache` on
Windows, `${XDG_CACHE_HOME:-~/.cache}/bpr-cpm-cache` on Linux), which later
configures, other presets, and sibling worktrees reuse.

The same steps, run one at a time:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Then run the application:

| Platform | Executable |
|---|---|
| macOS | `build/dev/src/app/better_pull_review.app/Contents/MacOS/better_pull_review` |
| Linux | `build/dev/src/app/better_pull_review` |
| Windows (`windows-dev`) | `build/windows-dev/src/app/Debug/better_pull_review.exe` |

On macOS the tests-enabled build is an application bundle named
**BetterPullReview (tests)**, with its own bundle identifier so it never shares
notification permissions with the shipped application.

For clangd, configure `dev` before opening the tree in an editor: the root
`.clangd` points at `build/dev/compile_commands.json`. If you edit against
another preset, change the local `CompileFlags.CompilationDatabase` path to
that preset's build tree (for example `build/windows-dev`) and restore
`build/dev` before committing. Do not commit a compile database.

## macOS Debug build size

In `dev`, more than a hundred end-to-end test executables use the same
application code. Linking it statically puts a copy of that code and its
symbol tables in each executable. The tests now load one
`build/dev/src/app/libbetter_pull_review_test_composition.dylib` per build
tree. Keep the build tree available when you run a test. The app still
links the composition statically. The test selection stays intact.

This applies to single-configuration macOS Debug builds with Qt and tests
enabled, excluding fuzz builds. To compare with static test executables,
configure with `-DBPR_SHARE_TEST_COMPOSITION=OFF`. Set it back to `ON`
to restore sharing. Reconfigure and rebuild an idle tree to replace the
old executables. A focused build only replaces the targets it relinks.

To check logical sizes on macOS, run `du -Ahd 2 build` and
`du -Ahd 1 build/dev/tests`. Each worktree and preset still has its own
outputs. The compiler cache limit below applies only to the cache.

### Compact debug information

Apple's Clang describes every type a file uses inside that file's object
(`-fstandalone-debug`), so the same window and Qt types were repeated in
hundreds of `dev` objects. A macOS Debug development graph now compiles with
`-fno-standalone-debug`, which leaves out descriptions another object is
expected to hold. Objects, static archives and compiler-cache entries shrink
together, so the same 20 GB cache holds more builds.

Breakpoints, stepping, backtraces, line numbers and local variables keep
working. Some types can show as `<incomplete type>` in `frame variable` or an
editor's variables panel:

- Qt types outside the common ones. Each program that links the Qt adapter
  also links one small object that describes the usual Qt base types.
- Project types defined on the other side of the shared test composition
  library. `p value` or `p value.member` in LLDB still reads them.

For complete descriptions, use a separate tree, which takes the larger size
and a full compile:

```sh
cmake --preset dev -B build/dev-full-debug -DBPR_FULL_DEBUG_INFO=ON
```

The switch exists only in single-configuration macOS Debug graphs outside
fuzz and distribution builds. Every other graph compiles as before and does
not record it. An existing tree changes over at its next configure and then
rebuilds once.

## Shared compiler cache

Every checkout and worktree used to compile the whole graph from nothing.
With [ccache](https://ccache.dev) 4.8 or newer installed, a Debug development
graph (`dev`, `core-only`, or any Debug Ninja or Makefile graph built by Clang
or GCC) compiles through one cache that every checkout, worktree and preset on
the machine shares. Install it once:

```sh
brew install ccache        # macOS
sudo apt install ccache    # Debian 12, Ubuntu 24.04 or newer
```

Then configure as usual. Configure prints which way it went:

```text
-- Compiler cache: ccache 4.14.2 at /Users/you/Library/Caches/bpr-compiler-cache
-- Compiler cache: off (skipped: ccache was not found on PATH)
```

Without ccache the build is exactly what it was. `BPR_COMPILER_CACHE` chooses
the policy:

| Value | Effect |
|---|---|
| `AUTO` (default) | Use ccache when it is installed and the graph is a Debug, non-distribution Ninja or Makefile graph built by Clang or GCC |
| `ON` | Require it for any non-distribution graph, Release ones included (`qualification-release`, `app-release`, `tour-cli`); configure fails if it cannot be used |
| `OFF` | Never use it: `cmake --preset dev -DBPR_COMPILER_CACHE=OFF` |

Distribution graphs (`macos-release`, `windows-app-release`, `linux-package`
and their variants) never compile through the cache, even with `ON`: ccache's
`base_dir` rewrites paths inside the checkout to relative ones, so `__FILE__`
and debug paths differ, and a release's bytes must not depend on what the
building machine has installed. An explicit `CMAKE_CXX_COMPILER_LAUNCHER` is
left alone. Windows is not covered yet: the `windows-dev` Visual Studio
generator ignores compiler launchers, and MSVC's `/Zi` program databases cannot
be cached.

**Where the cache lives.** `~/Library/Caches/bpr-compiler-cache` on macOS,
`${XDG_CACHE_HOME:-~/.cache}/bpr-compiler-cache` on Linux, outside every
checkout. Override it with `-DBPR_COMPILER_CACHE_DIR=<path>`. The settings are
in [`cmake/bpr-ccache.conf`](../../cmake/bpr-ccache.conf) (a 20 GB cap that all
worktrees share); configure passes them to ccache on each compile command and
also writes them to `<cache>/ccache.conf`, so maintenance commands see the same
cap:

```sh
CCACHE_DIR=~/Library/Caches/bpr-compiler-cache ccache -s   # statistics
CCACHE_DIR=~/Library/Caches/bpr-compiler-cache ccache -C   # empty the cache
```

On macOS a hit is an APFS clone of the cached object (`file_clone`, so entries
are stored uncompressed): several worktrees' build trees share one copy of each
object on disk. `du` still counts each clone in full.

**Why hits survive across worktrees.** ccache's `base_dir` is the checkout's
own source directory, so every path inside it, including dependency sources
staged under `build/<preset>/_bpr/`, reaches the compiler relative to the build
directory and hashes the same in every worktree. The shared per-user
`bpr-cpm-cache` sits at one consistent absolute path across every worktree on
the machine, so Qt include paths match across worktrees too. A unit whose command line or generated
source names an absolute checkout path (a `-D…_ROOT="<checkout>/…"` fixture
definition, or a Qt resource file, which records file modification times)
misses across worktrees and compiles normally. Debug information names the
compile directory, so the build directory is mapped to `.` with
`-fdebug-prefix-map`; ccache does not hash that option.

Two consequences of the relative paths:

- `__FILE__` is relative to the build directory (`../../src/…`). Code that
  needs a real path to a source or fixture takes it from a compile definition,
  as `BPR_NATIVE_TEST_SOURCE_FILE` and the `…_FIXTURE_ROOT` definitions do.
- A debugger finds the sources when started from the build directory. From
  elsewhere, map the relative prefix to the checkout, for a `build/<preset>`
  tree: `settings set target.source-map ../.. <checkout>` in LLDB, or
  `set substitute-path ../.. <checkout>` in GDB.

**The dependency cache.** Every preset shares one per-user `bpr-cpm-cache`
directory outside all checkouts (`~/Library/Caches/bpr-cpm-cache` on macOS,
`%LOCALAPPDATA%\bpr-cpm-cache` on Windows,
`${XDG_CACHE_HOME:-~/.cache}/bpr-cpm-cache` on Linux), avoiding duplicating
~1.9 GB (1.7 GB of it pinned Qt) in each worktree. `cmake/AitoCpm.cmake`
resolves `CPM_SOURCE_CACHE` in precedence order:

1. Explicit `-DCPM_SOURCE_CACHE=<path>` CMake cache variable,
2. Non-empty `CPM_SOURCE_CACHE` environment variable,
3. Platform per-user `bpr-cpm-cache` directory,
4. Last-resort fallback `${CMAKE_BINARY_DIR}/_cpm-cache` when no user cache
   environment variable is set.

Every provider locks shared cache writes (`file(LOCK ...)`) and stages
extracted and built files exclusively under each worktree's own
`build/<preset>/`, so concurrent configures across worktrees are safe and
compiled targets and tests stay strictly isolated per worktree. An existing
build tree that previously cached `build/.cpm-cache` in `CMakeCache.txt` keeps
that path until reconfigured cleanly; do not switch `CPM_SOURCE_CACHE` in place
on an already-configured build directory (doing so fails with `Unknown CMake
command "CPMAddPackage"`).

Sandboxed agent runs hitting a cache miss need write access to the shared
`bpr-cpm-cache` directory (matching `bpr-compiler-cache`), or can read a
pre-warmed shared cache with `-DBPR_DEPENDENCY_OFFLINE=ON`, or pass an explicit
`-DCPM_SOURCE_CACHE=<writable path>` override per invocation.

## Build jobserver

When several builds share one machine, full-width Ninja builds side by side can
exhaust its memory. [build-jobserver](https://github.com/MikeMarcin/build-jobserver)
is an optional tool for macOS and Linux that caps them all. Install it once per
machine by its README and put `~/.local/bin` first on `PATH`; it then starts at
login.

This repository neither bundles nor requires it. The `dev` preset (and
`qualification-release`, which inherits it) sets `CMAKE_MAKE_PROGRAM` to plain
`ninja`, which `PATH` resolves at each build:

- With the tool installed, `ninja` is its wrapper. All builds on the machine
  together run at most N jobs, and a build waits when every token is in use.
  Joining needs Ninja 1.13 or newer. A second build of the same tree waits for
  the first.
- Without it, `cmake --build --preset dev` runs at the preset's `-j 8`; give any
  other tree `--parallel 8`. Do not run two builds in one tree at once: two
  Ninjas overwrite each other's outputs.

An older tree names `scripts/jobserver_ninja.py`, which no longer exists. Run
`cmake --preset dev` once to repair it. A program with a short `PATH`, such as an
IDE, can set `CMAKE_MAKE_PROGRAM` to `~/.local/share/build-jobserver/ninja`.

## Presets

All build trees live under the ignored `build/` directory, one per preset.

| Preset | Use it for | Tests |
|---|---|---|
| `dev` | Everyday development: the complete graph with Qt (Debug) | Yes |
| `core-only` | Proving the core and application host build without Qt (Debug) | Yes |
| `windows-dev` | Development on Windows (Visual Studio 18 2026, multi-config; build and test select Debug) | Yes |
| `qualification-release` | The `dev` graph built and tested as Release (`build/qualification-release`) | Yes |
| `windows-qualification-release` | The `windows-dev` tree built and tested in its Release configuration | Yes |
| `tour-cli` | The non-GUI `bpr` terminal tool (Release) | No |
| `app-release` | A tests-disabled Release application for local use | No |
| `macos-release`, `windows-app-release`, `linux-package` | Distribution builds; see the [package guide](release-packages.md) | No |
| `…-agent-free`, `…-agent-free-automation-off` | Distribution builds without agent integrations, or without agent integrations and local automation | No |

Workflow presets (`cmake --workflow --preset <name>`) exist for `dev`,
`core-only`, `app-release`, `macos-release` and `windows-dev`. The `dev`,
`core-only` and `windows-dev` workflows also run the tests.

Ordinary `app-release` builds are not distribution qualification. Distribution
uses `macos-release`, `windows-app-release` or `linux-package`, each Release,
tests disabled and with distribution runtime restrictions; the
[package guide](release-packages.md) covers the required toolchains and the
release procedure.

Three switches shape the graph independently of the preset:

| Switch | Default | What it changes |
|---|---|---|
| `BPR_BUILD_TOUR_CLI` | `OFF`; `ON` in `tour-cli`, `macos-release` and `macos-release-agent-free` | Builds `bpr` (`app_bpr`) and registers the rows that run it: the `tour_cli_*` rows, `skill_pr_tour_package` and, in a graph with Qt, the tour handoff course. Requires `BPR_BUILD_LOCAL_AUTOMATION`. |
| `BPR_BUILD_AGENT_INTEGRATIONS` | `ON` (`OFF` in `tour-cli` and the `-agent-free` presets) | Compiles out the agent launch adapter, protocol decoders, agent hosts, MCP helper and Send to Agent. |
| `BPR_BUILD_LOCAL_AUTOMATION` | `ON` (`OFF` in the `-agent-free-automation-off` presets) | Without it no owner command endpoint is bound and `bpr` cannot be built; the automation-off two-round course is registered instead. |

A `dev` graph that also builds `bpr`:

```sh
cmake --preset dev -B build/dev-tour-cli -DBPR_BUILD_TOUR_CLI=ON
```

The [tour CLI](tour-cli.md) and [local PR drafts CLI](draft-cli.md) guides cover `bpr` itself.

### Build targets

| Target | Responsibility |
|---|---|
| `better_pull_review_core` | Qt/effect-free semantic library |
| `better_pull_review_application` | Host, effect/decision ports, serialized completion, manual executor |
| `better_pull_review_adapter_github` | Normalized provider, native-HTTPS, credential-vault, and recorded-test adapters |
| `better_pull_review_adapter_git` | Concrete Qt Core/`QProcess` installed-Git local pack/object/ref adapter |
| `better_pull_review_sqlite3` | Verified CPM-acquired static SQLite 3.54.1 provider, exposed as `BetterPullReview::SQLite3` |
| `better_pull_review_adapter_sqlite` | Concrete BPEC v1 epoch-catalog storage and operation-state adapter |
| `better_pull_review_adapter_ai` | Capability boundary established for a later RFC |
| `better_pull_review_adapter_agent` | Agent launch adapter and protocol loop; only with `BPR_BUILD_AGENT_INTEGRATIONS` |
| `better_pull_review_adapter_mcp` | Read-only MCP context helper; links only the core and its JSON decoder |
| `better_pull_review_adapter_workspace` | Read-only local workspace source (clone folders, app bundles); follows no links, writes nothing, runs no Git |
| `better_pull_review_adapter_syntax` | KSyntaxHighlighting definitions; graphs with Qt only |
| `better_pull_review_adapter_update` | Release update staging; the macOS installer transaction on Apple only |
| `better_pull_review_process_support` | `QProcess` supervision the `gh` and Git runners share |
| `better_pull_review_platform` | Header-only platform definitions several adapters share |
| `better_pull_review_adapter_qt` | Native Qt presentation adapter |
| `better_pull_review_composition` | Explicit profile, transport, vault, provider, worker, host, and Qt wiring |
| `app_better_pull_review` | Native GitHub review application target; emits `better_pull_review` |
| `app_bpr` | The `bpr` terminal tool; only with `BPR_BUILD_TOUR_CLI` |

## Run tests

### Focused tests

For ordinary work, build what you changed and run the affected rows by name:

```sh
ctest --preset dev --output-on-failure -R '^(affected_test_name)$'
```

Add the relevant contract and public-path rows for the surface you touched.
Run the complete suite at an integration or release boundary, not after every
small edit, and reuse unchanged passing results.

### The complete suite

```sh
python3 scripts/run_test_suite.py --preset dev
```

The runner executes every row the preset selects with four CTest jobs, keeping
network isolation, resource locks and fixture dependencies. Timing, native
desktop, global-resource and unclassified courses run alone. Only the explicit
audited Windows correctness allowlist may overlap under its resource locks;
other platforms retain their schedule.

Before starting the full graph, the runner executes its configured cheap
tooling checks. A failed or incomplete preflight leaves the full graph explicitly
not started. Passing preflight still runs every selected row. See the
[policy, bootstrap commands and timing details](build-and-test-reference.md#complete-suite-timing-and-focused-work).

- Use `--jobs 1` for a sequential diagnostic run.
- Avoid other builds and test runs on the machine while measuring
  responsiveness; CTest cannot serialize unrelated processes.
- Each run writes `manifest.json`, `ctest.log`, `junit.xml` and
  `timings.json` to a new directory under `build/test-results/dev/`.
- A failed CTest run, a missing result or a duplicate result fails the runner.
  A skip stays a skip; it is not a pass.
- Summarize an older log without running tests:
  `python3 scripts/run_test_suite.py --report-log /absolute/path/to/ctest.log`.

Only one complete-suite runner can hold `build/.test-suite.lock` in a checkout
at a time. Direct `ctest` runs do not take that lock, so do not overlap them
with a complete run. The suite also configures and builds a separate
tests-disabled Release application each time, under
`build/dev/tests/end_to_end/composition-contract-build/release`; a cold
checkout pays for that first build.

> [!NOTE]
> A green result can still leave things unchecked. `coding_format_check` is
> *skipped*, not passed, without clang-format 22, and some Python rows pass
> while skipping individual cases. When you report a run, list skipped rows and
> the case lines found by
> `grep -h -e '^SKIPPED: ' -e '^EXPECTED FAILURE: ' build/dev/Testing/Temporary/LastTest.log`.
> Every `ctest` invocation rewrites `LastTest.log`, so search it before running
> `ctest` again. Details: [A passing row can leave cases unchecked](build-and-test-reference.md#a-passing-row-can-leave-cases-unchecked).

### Native test runtime storage

On POSIX hosts, `BPR_TEST_RUNTIME_ROOT` optionally moves writable end-to-end
`BPR_ROOT` data directories out of the build tree. This is useful when a
native filesystem handles the application databases better than a mounted
build image. The default is empty and keeps every existing test path.
Source-audit roots, executables, helpers, committed fixtures and normal output
artifacts keep their paths. Windows supports the empty default; a nonempty
override is refused.

Designate a fresh, dedicated directory for each build graph, owned by the
current user with mode 0700. Use its existing absolute canonical path without
symbolic links, list separators or control characters. It must be separate
from source/build trees and cannot be the home directory or its ancestor;
a dedicated child of home is allowed. Tests replace their named data
subdirectories. Configure checks the root without creating, narrowing or
removing it. Do not share it between graphs or concurrent full-suite runs.

For example, after making a dedicated directory on the native filesystem:

```sh
cmake --preset dev -DBPR_TEST_RUNTIME_ROOT:STRING=/absolute/native/bpr-test-runtime
cmake --build --preset dev
TMPDIR=/absolute/native/bpr-test-runtime TMP=/absolute/native/bpr-test-runtime TEMP=/absolute/native/bpr-test-runtime \
  python3 scripts/run_test_suite.py --preset dev
```

The inherited temporary-directory variables also move random scratch fixtures;
the configured option moves persistent CMake contract roots. Keep both choices
in the run's source/configuration receipt, inspect `ctest --preset dev
--show-only=json-v1`, and retain the normal suite preflight, sandbox, assertions
and budgets. A native operator must still guard the directory's exact identity,
capacity forecast and host/filesystem free-space reserves. This option neither
establishes a capacity bound nor supplies release acceptance. Remove only the
operator-owned directory after all its test processes have been reaped.

### The Qt-free core

```sh
cmake --preset core-only
cmake --build --preset core-only
ctest --preset core-only --output-on-failure
```

Or in one step: `cmake --workflow --preset core-only`. This graph excludes Qt
entirely and proves the core and application host build and pass without it.

### Other quick checks

```sh
cmake --build build/dev --target check_boundaries
python3 scripts/verify_documentation.py --root .
python3 tests/scripts/verify_documentation_tests.py
python3 scripts/verify_binary_dependencies.py \
  build/dev/src/app/better_pull_review.app/Contents/MacOS/better_pull_review
python3 scripts/verify_runtime_surface.py \
  build/dev/src/app/better_pull_review.app/Contents/MacOS/better_pull_review
build/dev/src/app/better_pull_review.app/Contents/MacOS/better_pull_review --self-test
build/dev/src/app/better_pull_review.app/Contents/MacOS/better_pull_review \
  --render-evidence build/dev/foundation-window.png
```

`check_boundaries` enforces the architecture's dependency and ownership rules
with `scripts/verify_architecture_boundaries.py --gate core` and `--gate
architecture`, the same checker as the `core_dependency_boundary` and
`architecture_boundaries` rows. Its engine is the MASK-pinned
`cpp-architecture-rules` skill under `.agents/skills`; when it is missing or
not the version `.mask.lock.json` pins, the gate exits 2 and says to run
`mask repair`. The Windows test container cannot read the MASK store that
deployment links into, so a Windows configure copies the verified deployment
to `architecture-engine/` in the build tree and the boundary rows read that
copy; it stands in only while the link still names what was copied, and a
new pin or `mask repair` needs a fresh configure. A rule's table lives in `scripts/architecture_boundaries/`;
[`tests/AGENTS.md`](../../tests/AGENTS.md) says what a new rule needs.
The documentation gate checks required files and that every relative link
resolves; run it without a pipe, because `| tail` reports the pipe's exit
status, not the gate's. On Linux, substitute the flat application path
`build/dev/src/app/better_pull_review`.

## Coding checks

`_coding-standard/STANDARD.md` is the first-party C++ standard. The root
`.clang-format`, `.clang-tidy` and `.editorconfig` enforce it. The scripts scan
`src/` and `tests/`, excluding build output, generated sources, CMake
dependency trees and vendored code.

After configuring `dev`:

```sh
cmake --build --preset dev --target coding-format-check
cmake --build --preset dev --target coding-tidy
```

`coding-format` rewrites the whole first-party tree. To pass explicit tool
paths or a narrower set of paths, run the scripts directly:

```sh
python3 _coding-standard/scripts/format_check.py --root .
python3 _coding-standard/scripts/format.py --root .
python3 _coding-standard/scripts/tidy.py \
  --root . --build-dir build/dev --warnings-as-errors
```

Coding targets default to the value of `BUILD_TESTING`, so a tests-disabled
graph has no Python or coding-tool dependency; add
`-DBPR_ENABLE_CODING_TARGETS=ON` to include them anyway. The tidy profile's
exclusions are documented in `_coding-standard/README.md`.

### Format with clang-format 22

The tree is formatted by **clang-format 22, exactly**. Both format scripts and
the `coding_format_check` CTest row refuse any other major release: 18 to 21
render `{ }` as `{}`, 17 and earlier cannot read the style file, and 23 orders
includes and aligns assignments differently. A file formatted by 23 fails the
check on a machine running 22.

| Platform | Install | Where the gate finds it |
|---|---|---|
| macOS | `brew install llvm@22` | `/opt/homebrew/opt/llvm@22/bin/clang-format` (keg-only, so it does not displace Homebrew's default `llvm`) |
| Debian, Ubuntu | `sudo apt install clang-format-22` | `/usr/bin/clang-format-22` |
| Windows | LLVM 22.x, or a Visual Studio whose bundled LLVM is 22.x | `clang-format-22.exe` or `clang-format.exe` on `PATH` only |

Without `--clang-format`, the scripts take the first clang-format that reports
version 22 from `clang-format-22` on `PATH`, then
`/opt/homebrew/opt/llvm@22/bin`, `/usr/local/opt/llvm@22/bin` or
`/usr/lib/llvm-22/bin`, then `clang-format` on `PATH`. Configure runs the same
search and prints its choice:

```
-- Coding standard clang-format: /opt/homebrew/opt/llvm@22/bin/clang-format
```

To choose the tool yourself, pass `--clang-format` to the scripts or
`-DBPR_CLANG_FORMAT_EXECUTABLE=<path>` to configure.

Reformat with `coding-format` or `_coding-standard/scripts/format.py`, never a
bare `clang-format -i` from `PATH`. `--allow-unsupported-clang-format` runs
anyway but labels the result advisory; it is not a gate verdict.

### Warnings are errors

`cmake/Warnings.cmake` gives every first-party target `/W4 /permissive- /WX /utf-8`
on MSVC and `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`
elsewhere, plus shadowing checks on Clang and GCC. Code that compiles cleanly
on macOS can still fail on Windows; fix the code, never narrow a flag. See
[Warning classes every compiler treats as errors](build-and-test-reference.md#warning-classes-every-compiler-treats-as-errors)
and the GCC 15 miscompilation in
[GCC 15 can destroy a braced aggregate member twice](build-and-test-reference.md#gcc-15-can-destroy-a-braced-aggregate-member-twice).

## Troubleshooting

**`error: unsupported clang-format: … reports version 23.1.1`** (or 21, or
another release). Install clang-format 22 as shown in
[Format with clang-format 22](#format-with-clang-format-22). A build tree
configured before the pin can have the wrong tool cached; the next configure
warns that `BPR_CLANG_FORMAT_EXECUTABLE` is not 22 and searches again.

**`no clang-format found; this project needs clang-format 22` on Windows.**
Visual Studio does not put its LLVM on `PATH`. Add it before configuring,
adjusting the edition and version segments to your installation, and check
that the bundled LLVM is 22.x:

```powershell
$env:PATH = "$env:PATH;${env:ProgramFiles}\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin"
```

**`coding_format_check` shows as skipped.** Configure found no clang-format 22,
so there is no verdict. Install it and reconfigure.

**A documentation script refuses to run.** It needs Python 3.13 or newer and
names the version and interpreter it found (exit 2). Point `python3` at a
newer interpreter; see
[Python 3.13 on Debian 12 and Ubuntu 24.04](#python-313-on-debian-12-and-ubuntu-2404).

**Linux Secret Service rows fail with
`linux-secret-service-private-session:unavailable:<tool>-missing`.**
`linux_secret_service_native_setup`, `linux_secret_service_native` and
`linux_secret_service_native_cleanup` need `dbus-daemon`, `dbus-send` and
`gnome-keyring-daemon`; `linux_secret_service_refusal_control` needs
`dbus-daemon`. Install the packages listed under
[Prerequisites](#prerequisites). The fake-backed
`linux_secret_service_contract` needs none of them.

**Configuring without network access.** Reuse an existing build tree and
dependency cache in fail-closed offline mode:

```sh
cmake --preset dev -DBPR_DEPENDENCY_OFFLINE=ON
```

A missing CPM script, archive or changed source is then fatal before any
download is attempted. For Qt offline, supply an official 6.12.1 prefix through
`BPR_QT_ROOT`. Details: [Dependency boundary](build-and-test-reference.md#dependency-boundary).

**A course prints `AGENT_WORKSPACE_RECOVERY_REFUSED:…:repair-required`.** The
course rooted its data directly in a shared temporary directory. Use the
owner-private data-root helpers described in
[A course's data root sits one owned level down](build-and-test-reference.md#a-courses-data-root-sits-one-owned-level-down).

**A row fails with `RUN_BUDGET_EXPIRED`, `PROCESS_TIMEOUT` or `***Timeout`.**
That is clock evidence, not necessarily a product regression. Record the host
load, then diagnose or repeat under declared conditions rather than retrying
until green. See [Run budgets and row timeouts](build-and-test-reference.md#run-budgets-and-row-timeouts).

**The complete-suite runner refuses to start.** Another runner in this checkout
holds `build/.test-suite.lock`. Wait for it to finish.

**Git admission fails at runtime.** BetterPullReview admits Git 2.39 or newer
only after its own capability probes pass. Repair or replace the Git
installation; do not add Git configuration, credential helpers or environment
variables to get past the probe. See
[Retained Git history and epoch storage](build-and-test-reference.md#retained-git-history-and-epoch-storage).

## Reference topics

The [build and test reference](build-and-test-reference.md) holds the detailed
material. Its main sections:

| Topic | Sections |
|---|---|
| Dependencies and providers | [Core dependency boundary](build-and-test-reference.md#core-dependency-boundary), [Dependency boundary](build-and-test-reference.md#dependency-boundary) (Qt, CPM, SQLite, KSyntaxHighlighting, offline mode) |
| Per-library notes | [Core SHA-256 selection](build-and-test-reference.md#core-sha-256-selection), [Basic local diagnostics](build-and-test-reference.md#basic-local-diagnostics) (Quill), [Whole-review JSON dependency](build-and-test-reference.md#whole-review-json-dependency), [JSON decoding](build-and-test-reference.md#json-decoding), [Core zlib](build-and-test-reference.md#core-zlib), [Core utf8proc](build-and-test-reference.md#core-utf8proc), [Core fmt and shared byte helpers](build-and-test-reference.md#core-fmt-and-shared-byte-helpers), [Core sha1collisiondetection](build-and-test-reference.md#core-sha1collisiondetection), [Core HACL\* SHA-2](build-and-test-reference.md#core-hacl-sha-2), [Core rapidfuzz-cpp line-pair similarity](build-and-test-reference.md#core-rapidfuzz-cpp-line-pair-similarity), [Linked xdiff primary line matcher](build-and-test-reference.md#linked-xdiff-primary-line-matcher), [Core dtl intraline ranges](build-and-test-reference.md#core-dtl-intraline-ranges), [Source search regex engine](build-and-test-reference.md#source-search-regex-engine), [Bundled code font](build-and-test-reference.md#bundled-code-font) |
| Test harness rules | [Run budgets and row timeouts](build-and-test-reference.md#run-budgets-and-row-timeouts), [Presets and the complete suite](build-and-test-reference.md#presets-and-the-complete-suite), [Automated-test network boundary](build-and-test-reference.md#automated-test-network-boundary), [Coding standard details](build-and-test-reference.md#coding-standard-details) |
| Attended and live courses | [Attended native notification course](build-and-test-reference.md#attended-native-notification-course), [Live publication course (RC59-10)](build-and-test-reference.md#live-publication-course-rc59-10), [The RFC-BPR-0016 device-flow guards](build-and-test-reference.md#the-rfc-bpr-0016-device-flow-guards), [RFC-BPR-0017 credential-free demonstration](build-and-test-reference.md#rfc-bpr-0017-credential-free-demonstration), [Public-preview operation and evidence](build-and-test-reference.md#public-preview-operation-and-evidence) |
| Assets and appearance | [Dif asset maintenance](build-and-test-reference.md#dif-asset-maintenance), [Native appearance verification](build-and-test-reference.md#native-appearance-verification) |
| Fuzzing and evaluation | [Parser fuzzing](build-and-test-reference.md#parser-fuzzing), [Hash evaluation](build-and-test-reference.md#hash-evaluation), [C++ parser evaluation](build-and-test-reference.md#c-parser-evaluation) |
| Per-RFC checks and history | [RFC-BPR-0023 private review checks](build-and-test-reference.md#rfc-bpr-0023-private-review-checks), [Current CLI milestone and historical checks](build-and-test-reference.md#current-cli-milestone-and-historical-checks), [Command lines](build-and-test-reference.md#command-lines), [RFC-BPR-0015 guarded CLI publication fixture](build-and-test-reference.md#rfc-bpr-0015-guarded-cli-publication-fixture), [Local Mac private alpha](build-and-test-reference.md#local-mac-private-alpha) |
| Runtime safety notes | [Troubleshooting and safe verification](build-and-test-reference.md#troubleshooting-and-safe-verification) (agent invocation, credentials, device-code sign-in, retained Git history) |

Related guides: [release packages](release-packages.md),
[remote stations](remote-stations.md), [local PR drafts CLI](draft-cli.md) and
[optional secret scanning](betterleaks.md).
